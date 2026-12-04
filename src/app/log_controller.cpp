#include "log_controller.h"

#include <QAbstractItemModel>
#include <QDateTime>
#include <QFileInfo>
#include <QSaveFile>

#include <cstring>
#include <optional>
#include <string>

#include "app_state.h"
#include "audio_controller.h"
#include "dictionary_translator.h"
#include "file_pick.h"
#include "meeting_controller.h"
#include "participant_model.h"
#include "slot_model.h"

using backhaul::LogKind;

namespace {

QString wordOf(LogKind kind) {
  switch (kind) {
    case LogKind::MeetingJoined: return T("会議に入りました");
    case LogKind::MeetingLeft: return T("会議から出ました");
    case LogKind::MeetingDropped: return T("会議から切れました（自動で入り直します）");
    case LogKind::PersonHere: return T("すでに参加していました");
    case LogKind::PersonCame: return T("参加しました");
    case LogKind::PersonLeft: return T("退出しました");
    case LogKind::AudioLost: return T("音声の機器が止まりました");
    case LogKind::AudioBack: return T("音声の機器が戻りました");
    case LogKind::AudioOnSpare: return T("予備の音声機器に切り替わりました");
    case LogKind::Restarted: return T("異常終了のあと、起動し直しました");
    case LogKind::SlotLost: return T("枠の人に届かなくなりました");
    case LogKind::SlotBack: return T("枠の人に届くようになりました");
    case LogKind::SlotFree: return T("届かないまま、枠が空になりました");
  }
  return {};
}

// A word of the report in both languages side by side ("日本語 / English"): the file goes to
// whoever helps, in whichever language they read. The English is the dictionary's.
// (Named ending in T( so that tools/check_texts.py checks each text has its English.)
std::string reportT(const char* japanese) {
  for (std::size_t i = 0; i < kEnglishCount; ++i) {
    if (std::strcmp(kEnglish[i].japanese, japanese) == 0) return std::string(japanese) + " / " + kEnglish[i].english;
  }
  return japanese;
}

std::string reportWord(backhaul::ReportWord word) {
  using backhaul::ReportWord;
  switch (word) {
    case ReportWord::Title: return reportT("backhaul 本番後のレポート");
    case ReportWord::Records: return reportT("記録");
    case ReportWord::NotRecorded: return reportT("記録なし");
    case ReportWord::Item: return reportT("項目");
    case ReportWord::Value: return reportT("値");
    case ReportWord::Start: return reportT("本番の開始");
    case ReportWord::End: return reportT("本番の終了");
    case ReportWord::EndStillIn: return reportT("（まだ会議の中。レポートを作った時刻）");
    case ReportWord::Length: return reportT("本番の長さ");
    case ReportWord::DropCount: return reportT("このPCが会議から切れた回数");
    case ReportWord::DropTime: return reportT("このPCが会議から切れていた時間");
    case ReportWord::DropEnded: return reportT("（切れたまま終了）");
    case ReportWord::Warnings: return reportT("警告の回数");
    case ReportWord::WarnDrop: return std::string("　") + reportT("会議から切れた");
    case ReportWord::WarnAudio: return std::string("　") + reportT("音声の機器が止まった");
    case ReportWord::WarnSpare: return std::string("　") + reportT("予備の音声機器に切り替わった");
    case ReportWord::WarnRestart: return std::string("　") + reportT("異常終了のあとの起動");
    case ReportWord::PerSlot: return reportT("枠ごと");
    case ReportWord::ColSlot: return reportT("枠");
    case ReportWord::ColName: return reportT("名前");
    case ReportWord::ColLostCount: return reportT("切断回数");
    case ReportWord::ColLostTime: return reportT("切れた時間");
    case ReportWord::ColPeak: return reportT("音量のピーク（dBFS）");
    case ReportWord::ColAverage: return reportT("音量の平均（dBFS）");
    case ReportWord::ColLongest: return reportT("最長の無音");
    case ReportWord::ColLongTotal: return reportT("長い無音の合計");
    case ReportWord::ColNote: return reportT("備考");
    case ReportWord::Silent: return reportT("無音");
    case ReportWord::NoSound: return reportT("音なし");
    case ReportWord::NoteEndedLost: return reportT("切れたまま終了");
    case ReportWord::NotesHeading: return reportT("注記");
    case ReportWord::NoteLost: return reportT("切断＝会議の中にいる間に、枠の人に届かなくなったこと。このPCが会議から出たり切れたりした間は数えません。");
    case ReportWord::NoteLevel: return reportT("音量＝0.1秒ごとの最大値。人がいて、ミュートでない間だけ測ります。平均は、音のあった測定の値のdB平均です。");
    case ReportWord::NoteSilence: return reportT("無音＝-60 dBFS未満が続いたこと（話していない間も含む）。10秒以上のものを「長い無音」として合計します。誤差は0.1秒ほどです。");
    case ReportWord::IgnoredLines: return reportT("読み取れず除いた記録");
  }
  return {};
}

}  // namespace

LogController::LogController(AppState& app, MeetingController& meeting, AudioController* audio, Clock clock, QObject* parent)
    : QObject(parent), app_(app), meeting_(meeting), audio_(audio), clock_(std::move(clock)) {
  connect(&app_, &AppState::changed, this, [this] { lookAtMeeting(); });
  connect(&meeting_, &MeetingController::changed, this, [this] { lookAtMeeting(); });
  const QAbstractItemModel* people = app_.participants();
  connect(people, &QAbstractItemModel::modelReset, this, [this] { lookAtPeople(); });
  connect(people, &QAbstractItemModel::rowsInserted, this, [this] { lookAtPeople(); });
  connect(people, &QAbstractItemModel::rowsRemoved, this, [this] { lookAtPeople(); });
  if (audio_ != nullptr) {
    connect(audio_, &AudioController::changed, this, [this] { lookAtAudio(); });
    audioLost_ = audio_->outputSeeking();
    onSpare_ = audio_->onSpare();
  }
  const SlotModel* slotRows = app_.slotList();
  startLookingAtSlots();
  connect(slotRows, &QAbstractItemModel::dataChanged, this, [this](const QModelIndex&, const QModelIndex&, const QList<int>& roles) {
    if (roles.size() != 1 || roles.first() != SlotModel::LevelRole) lookAtSlots();  // the meters alone say nothing new
  });
  // Rows added, taken away or moved: what is there then is the new start, not a change.
  connect(slotRows, &QAbstractItemModel::modelReset, this, [this] { startLookingAtSlots(); });
  connect(slotRows, &QAbstractItemModel::rowsInserted, this, [this] { startLookingAtSlots(); });
  connect(slotRows, &QAbstractItemModel::rowsRemoved, this, [this] { startLookingAtSlots(); });
  connect(slotRows, &QAbstractItemModel::rowsMoved, this, [this] { startLookingAtSlots(); });
  if (audio_ != nullptr) connect(audio_, &AudioController::slotPeak, this, [this](int row, float peak) { measure(row, peak); });
  lookAtMeeting();  // already in a meeting when the log starts (the demo is)
}

qint64 LogController::nowMs() const { return clock_ ? clock_() : QDateTime::currentMSecsSinceEpoch(); }

bool LogController::canSave() const { return canPickFiles(); }

void LogController::note(LogKind kind, const QString& who, int slot) {
  log_.add(nowMs(), kind, who.toStdString(), slot);
  emit changed();
}

void LogController::lookAtMeeting() {
  const bool in = app_.connected_;
  if (in == wasIn_) return;
  wasIn_ = in;
  if (in) {
    arrivals_.joined(nowMs());
    note(LogKind::MeetingJoined, app_.meetingName_);
    // The list may have come before the meeting counted as joined. Not after a drop: the
    // list on the screen is then still the old one, kept so that people return to their
    // slots; the new one follows.
    if (!afterDrop_) lookAtPeople();
    afterDrop_ = false;
    return;
  }
  // Who was there is forgotten without a line each: this PC went, not they.
  arrivals_.left();
  people_.clear();
  listed_ = false;
  afterDrop_ = meeting_.rejoining();
  note(afterDrop_ ? LogKind::MeetingDropped : LogKind::MeetingLeft);
}

void LogController::lookAtPeople() {
  if (!wasIn_) return;
  const QVector<ParticipantRow>& rows = app_.participants()->rows();
  if (rows.isEmpty()) return;  // the list is not there yet (or being put away)
  QHash<quint32, QString> now;
  for (const ParticipantRow& row : rows) {
    if (!row.isSelf) now.insert(row.id, row.name);
  }
  for (const ParticipantRow& row : rows) {  // in the order of the list
    if (row.isSelf || people_.contains(row.id)) continue;
    note(listed_ ? LogKind::PersonCame : LogKind::PersonHere, row.name);
  }
  for (auto it = people_.constBegin(); it != people_.constEnd(); ++it) {
    if (!now.contains(it.key())) note(LogKind::PersonLeft, it.value());
  }
  people_ = now;
  listed_ = true;
}

void LogController::lookAtAudio() {
  const bool lost = audio_->outputSeeking(), spare = audio_->onSpare();
  if (spare && !onSpare_) {
    note(LogKind::AudioOnSpare, app_.spareDeviceName());
  } else if (lost && !audioLost_) {
    note(LogKind::AudioLost, app_.audioDeviceName_);
  } else if (!lost && !spare && (audioLost_ || onSpare_)) {
    note(LogKind::AudioBack, app_.audioDeviceName_);
  }
  audioLost_ = lost;
  onSpare_ = spare;
}

void LogController::startLookingAtSlots() {
  const QVector<SlotRow>& rows = app_.slotList()->rows();
  slotWas_ = QVector<SlotWas>(rows.size(), SlotWas::Nobody);
  for (int i = 0; i < rows.size(); ++i) slotWas_[i] = slotNow(rows[i]);
}

// The person of a slot going out of reach and coming back. Only while this PC is in the
// meeting: when it leaves or is cut off, the slots empty or turn "lost" together, and that
// is not what the people did.
void LogController::lookAtSlots() {
  const QVector<SlotRow>& rows = app_.slotList()->rows();
  if (slotWas_.size() != rows.size()) {
    startLookingAtSlots();
    return;
  }
  for (int i = 0; i < rows.size(); ++i) {
    const SlotRow& r = rows[i];
    const SlotWas now = slotNow(r);
    const SlotWas before = slotWas_[i];
    if (now == before) continue;
    slotWas_[i] = now;
    bool ok = false;
    const int number = r.situation.kind == backhaul::SlotKind::Person ? r.number.toInt(&ok) : 0;
    if (!ok || number < 1 || !app_.connected_) continue;
    if (now == SlotWas::Out && before == SlotWas::There) note(LogKind::SlotLost, r.zoomName, number);
    else if (before == SlotWas::Out && now == SlotWas::There) note(LogKind::SlotBack, r.zoomName, number);
    else if (before == SlotWas::Out && now == SlotWas::Nobody) note(LogKind::SlotFree, r.zoomName, number);
    // Somebody new in an empty slot. (Not a person who was out of reach and is back: that is
    // the same person, and the log has its own line for it.)
    if (before == SlotWas::Nobody && now == SlotWas::There) {
      arrivals_.setEnabled(app_.tellsArrivals());
      const std::optional<backhaul::ArrivalNotice> told = arrivals_.arrived(nowMs(), r.zoomName.toStdString());
      if (told) {
        const QString who = QString::fromStdString(told->who);
        if (who.isEmpty()) emit arrivalNotice(T("だれかが枠に入りました"));
        else if (told->others > 0) emit arrivalNotice(T("%1 ほか%2人が入りました").arg(who).arg(told->others));
        else emit arrivalNotice(T("%1 が入りました").arg(who));
      }
    }
  }
}

void LogController::measure(int row, float peak) {
  const QVector<SlotRow>& rows = app_.slotList()->rows();
  if (row < 0 || row >= rows.size()) return;
  const SlotRow& r = rows[row];
  bool ok = false;
  const int number = r.situation.kind == backhaul::SlotKind::Person ? r.number.toInt(&ok) : 0;
  if (!ok || number < 1) return;
  const bool active = app_.connected_ && r.situation.assigned && r.situation.connected && r.situation.audioOn;
  levels_.add(number, nowMs(), peak, active);
}

QByteArray LogController::csv() const {
  const std::string text = log_.csv(
      T("時刻,できごと,名前").toStdString(),
      [](std::int64_t at) { return QDateTime::fromMSecsSinceEpoch(at).toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")).toStdString(); },
      [](LogKind kind) { return wordOf(kind).toStdString(); });
  return QByteArray("\xEF\xBB\xBF") + QByteArray::fromStdString(text);
}

void LogController::save() {
  const QString suggested = QStringLiteral("backhaul-log-%1.csv").arg(QDateTime::fromMSecsSinceEpoch(nowMs()).toString(QStringLiteral("yyyyMMdd-HHmm")));
  const QString path = pickSaveFile(T("本番ログを書き出す"), suggested, FileKind::Csv);
  if (!path.isEmpty()) saveTo(path);
}

bool LogController::saveTo(const QString& path) {
  QSaveFile file(path);  // an old file of that name stays whole unless the new one is written completely
  const QByteArray text = csv();
  failed_ = !file.open(QIODevice::WriteOnly) || file.write(text) != text.size() || !file.commit();
  message_ = failed_ ? T("書き出せませんでした：%1").arg(file.errorString()) : T("「%1」に書き出しました（%2件）").arg(QFileInfo(path).fileName()).arg(count());
  emit changed();
  return !failed_;
}

QByteArray LogController::reportCsv() const {
  const backhaul::ShowReport report = backhaul::summarize(log_.entries(), levels_, nowMs());
  const std::string text = backhaul::reportCsv(
      report,
      [](std::int64_t at) { return QDateTime::fromMSecsSinceEpoch(at).toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")).toStdString(); },
      reportWord);
  return QByteArray("\xEF\xBB\xBF") + QByteArray::fromStdString(text);
}

void LogController::saveReport() {
  const QString suggested = QStringLiteral("backhaul-report-%1.csv").arg(QDateTime::fromMSecsSinceEpoch(nowMs()).toString(QStringLiteral("yyyyMMdd-HHmm")));
  const QString path = pickSaveFile(T("本番後のレポートを書き出す"), suggested, FileKind::Csv);
  if (!path.isEmpty()) saveReportTo(path);
}

bool LogController::saveReportTo(const QString& path) {
  QSaveFile file(path);
  const QByteArray text = reportCsv();
  failed_ = !file.open(QIODevice::WriteOnly) || file.write(text) != text.size() || !file.commit();
  message_ = failed_ ? T("書き出せませんでした：%1").arg(file.errorString()) : T("「%1」にレポートを書き出しました").arg(QFileInfo(path).fileName());
  emit changed();
  return !failed_;
}
