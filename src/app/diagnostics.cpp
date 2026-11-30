#include "diagnostics.h"

#include <QDateTime>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QScreen>
#include <QSysInfo>

#include "app_state.h"
#include "audio_controller.h"
#include "dictionary_translator.h"
#include "file_pick.h"
#include "licence_controller.h"
#include "log_controller.h"
#include "meeting_controller.h"
#include "update_controller.h"

QJsonObject withoutPersonalSettings(const QJsonObject& settings) {
  QJsonObject out = settings;
  QJsonArray slotArray = out.value(QStringLiteral("slots")).toArray();
  for (qsizetype i = 0; i < slotArray.size(); ++i) {
    QJsonObject slot = slotArray[i].toObject();
    slot.remove(QStringLiteral("label"));
    slot.remove(QStringLiteral("zoomName"));
    slotArray[i] = slot;
  }
  if (out.contains(QStringLiteral("slots"))) out[QStringLiteral("slots")] = slotArray;
  QJsonObject zoom = out.value(QStringLiteral("zoom")).toObject();
  zoom.remove(QStringLiteral("meetingId"));
  zoom.remove(QStringLiteral("name"));
  if (out.contains(QStringLiteral("zoom"))) out[QStringLiteral("zoom")] = zoom;
  out.remove(QStringLiteral("standbyText"));
  out.remove(QStringLiteral("plugins"));
  return out;
}

DiagnosticsController::DiagnosticsController(AppState& app, QString version, MeetingController* meeting, AudioController* audio,
                                             LicenceController* licence, UpdateController* update, LogController* log, Clock clock,
                                             QObject* parent)
    : QObject(parent),
      app_(app),
      version_(std::move(version)),
      meeting_(meeting),
      audio_(audio),
      licence_(licence),
      update_(update),
      log_(log),
      clock_(std::move(clock)) {}

qint64 DiagnosticsController::nowMs() const { return clock_ ? clock_() : QDateTime::currentMSecsSinceEpoch(); }

bool DiagnosticsController::canSave() const { return canPickFiles(); }

QString DiagnosticsController::text() const {
  QStringList lines;
  auto line = [&lines](const QString& key, const QString& value) { lines << key + QStringLiteral(": ") + value; };
  // Written in English whatever the screen says, so that anyone helping can read it.
  lines << QStringLiteral("backhaul diagnostic file");
  line(QStringLiteral("made"), QDateTime::fromMSecsSinceEpoch(nowMs()).toString(Qt::ISODate));
  line(QStringLiteral("version"), version_);
  line(QStringLiteral("system"), QSysInfo::prettyProductName() + QStringLiteral(" (") + QSysInfo::kernelVersion() + QStringLiteral(", ") +
                                     QSysInfo::currentCpuArchitecture() + QStringLiteral(")"));
  line(QStringLiteral("qt"), QString::fromLatin1(qVersion()));
  int index = 0;
  for (const QScreen* screen : QGuiApplication::screens()) {
    line(QStringLiteral("screen %1").arg(++index), QStringLiteral("%1x%2 at %3 Hz, scale %4")
                                                       .arg(screen->size().width())
                                                       .arg(screen->size().height())
                                                       .arg(screen->refreshRate(), 0, 'f', 2)
                                                       .arg(screen->devicePixelRatio(), 0, 'f', 2));
  }
  line(QStringLiteral("role"), app_.role());
  line(QStringLiteral("language"), app_.language());
  if (meeting_ != nullptr) {
    line(QStringLiteral("meeting"), meeting_->statusText() + (meeting_->detail().isEmpty() ? QString() : QStringLiteral(" / ") + meeting_->detail()));
    line(QStringLiteral("line"), meeting_->line());
    // What x and y of the sharer's pointer mean is not known yet: taken to be pixels of the
    // shared picture as it arrives. The first position and the picture's size tell.
    const QString pointer = meeting_->firstShareCursor();
    line(QStringLiteral("share pointer, first position"), pointer.isEmpty() ? QStringLiteral("(none received)") : pointer);
  }
  if (audio_ != nullptr) {
    line(QStringLiteral("audio method"), app_.audioAsio() ? QStringLiteral("ASIO") : QStringLiteral("WASAPI"));
    line(QStringLiteral("audio device"), app_.audioDeviceName_.isEmpty() ? QStringLiteral("(none)") : app_.audioDeviceName_);
    line(QStringLiteral("audio channels"), QString::number(app_.audioChannels_));
    line(QStringLiteral("audio spare"), app_.spareDeviceName().isEmpty() ? QStringLiteral("(none)") : app_.spareDeviceName());
    line(QStringLiteral("audio running"), app_.audioOk_ ? QStringLiteral("yes") : QStringLiteral("no"));
    line(QStringLiteral("audio on spare"), audio_->onSpare() ? QStringLiteral("yes") : QStringLiteral("no"));
    if (!audio_->problem().isEmpty()) line(QStringLiteral("audio problem"), audio_->problem());
    QStringList devices;
    for (const QString& name : audio_->deviceNames()) devices << name;
    line(QStringLiteral("audio devices found"), devices.join(QStringLiteral(" | ")));
  }
  if (licence_ != nullptr) {
    line(QStringLiteral("licence"), !licence_->active() ? QStringLiteral("none")
                                     : QStringLiteral("PCs %1/%2, %3%4")
                                           .arg(licence_->used())
                                           .arg(licence_->seats())
                                           .arg(licence_->expiresText())
                                           .arg(licence_->stopped() ? QStringLiteral(", stopped") : QString()));
    line(QStringLiteral("zoom sign-in"), licence_->zoomSignedIn() ? QStringLiteral("yes") : QStringLiteral("no"));
  }
  if (update_ != nullptr) line(QStringLiteral("update check"), update_->status());

  lines << QString() << QStringLiteral("settings (names, meeting ID and plug-in states left out):");
  lines << QString::fromUtf8(QJsonDocument(withoutPersonalSettings(app_.settingsJson())).toJson(QJsonDocument::Indented)).trimmed();

  if (log_ != nullptr) {
    lines << QString() << QStringLiteral("show log (without names):");
    for (const backhaul::LogEntry& e : log_->log().entries()) {
      lines << QDateTime::fromMSecsSinceEpoch(e.atMs).toString(Qt::ISODate) + QStringLiteral("  ") + QString::fromLatin1(backhaul::keyOf(e.kind));
    }
  }
  return lines.join(QStringLiteral("\r\n")) + QStringLiteral("\r\n");
}

void DiagnosticsController::save() {
  const QString suggested = QStringLiteral("backhaul-diagnostic-%1.txt").arg(QDateTime::fromMSecsSinceEpoch(nowMs()).toString(QStringLiteral("yyyyMMdd-HHmm")));
  const QString path = pickSaveFile(T("診断ファイルを保存"), suggested, FileKind::Text);
  if (!path.isEmpty()) saveTo(path);
}

bool DiagnosticsController::saveTo(const QString& path) {
  QSaveFile file(path);
  const QByteArray bytes = text().toUtf8();
  failed_ = !file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit();
  message_ = failed_ ? T("保存できませんでした：%1").arg(file.errorString()) : T("「%1」に保存しました").arg(QFileInfo(path).fileName());
  emit changed();
  return !failed_;
}
