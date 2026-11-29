#include "project_controller.h"
#include "dictionary_translator.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QSaveFile>

#include "app_state.h"
#include "file_pick.h"
#include "plugin_controller.h"

namespace {
constexpr qint64 kMaxProjectBytes = 256 * 1024 * 1024;  // plug-in settings can be large, but not this large
}

ProjectController::ProjectController(AppState& app, PluginController& plugins, std::function<void()> afterOpen,
                                     QObject* parent)
    : QObject(parent), app_(app), plugins_(plugins), afterOpen_(std::move(afterOpen)) {}

bool ProjectController::canPick() const { return canPickFiles(); }

void ProjectController::say(const QString& message, bool failed) {
  message_ = message;
  failed_ = failed;
  emit changed();
}

void ProjectController::save() {
  const QString suggested = fileName_.isEmpty() ? QStringLiteral("project.backhaul") : fileName_;
  const QString path = pickSaveFile(T("プロジェクトを保存"), suggested);
  if (!path.isEmpty()) saveTo(path);
}

void ProjectController::open() {
  const QString path = pickOpenFile(T("プロジェクトを開く"));
  if (!path.isEmpty()) openFrom(path);
}

QString ProjectController::templateTitle(const QString& id) {
  if (id == QStringLiteral("lecture")) return T("講演会");
  if (id == QStringLiteral("congress")) return T("学会");
  if (id == QStringLiteral("stream")) return T("配信");
  return id;
}

QJsonObject ProjectController::settingsFromTemplate(const QJsonObject& current, const backhaul::ProjectTemplate& tmpl) {
  constexpr int kChannels = 32;  // the most output channels a project routes to
  QJsonArray slotArray;
  int person = 0, row = 0;
  for (const backhaul::TemplateSlot& s : tmpl.entries) {
    QJsonObject slot;
    slot[QStringLiteral("kind")] = s.share ? QStringLiteral("share") : QStringLiteral("person");
    if (s.share) {
      slot[QStringLiteral("label")] = T("スライド");
    } else {
      ++person;
      slot[QStringLiteral("label")] = T("演者%1").arg(person);
    }
    slot[QStringLiteral("zoomName")] = QString();  // who is in which slot is set up at the venue
    slot[QStringLiteral("freezeOnLoss")] = s.freezeOnLoss;
    slot[QStringLiteral("gainDb")] = 0;
    slot[QStringLiteral("delayMs")] = 0;
    // One output channel each, in order (the same as a project that was never changed).
    QJsonArray channels;
    if (row < kChannels) channels.push_back(row + 1);
    slot[QStringLiteral("channels")] = channels;
    if (s.share) slot[QStringLiteral("cropTo169")] = s.cropTo169;
    slotArray.push_back(slot);
    ++row;
  }
  QJsonObject out = current;
  out[QStringLiteral("slots")] = slotArray;
  out[QStringLiteral("role")] = QString::fromLatin1(backhaul::keyOf(tmpl.role));
  out[QStringLiteral("roleScreen")] = QString();
  QJsonObject twoShot;
  twoShot[QStringLiteral("fill")] = tmpl.twoShotFill;
  twoShot[QStringLiteral("solo")] = tmpl.twoShotSolo;
  twoShot[QStringLiteral("swapped")] = tmpl.twoShotSwapped;
  out[QStringLiteral("twoShot")] = twoShot;
  // Which monitor shows which slot belongs to the venue, not to the template.
  out[QStringLiteral("outputs")] = QJsonArray();
  out[QStringLiteral("gridScreen")] = QString();
  out[QStringLiteral("standbyText")] = QStringLiteral("SLIDE");
  // The plug-ins of the slots belong to the slots that are gone; the one on the microphone stays.
  const QJsonObject plugins = current.value(QStringLiteral("plugins")).toObject();
  if (plugins.contains(QStringLiteral("mic"))) {
    QJsonObject kept;
    kept[QStringLiteral("mic")] = plugins.value(QStringLiteral("mic"));
    out[QStringLiteral("plugins")] = kept;
  } else {
    out.remove(QStringLiteral("plugins"));
  }
  return out;
}

bool ProjectController::newFromTemplate(const QString& id) {
  const QByteArray key = id.toLatin1();
  const backhaul::ProjectTemplate* tmpl = backhaul::findProjectTemplate(std::string_view(key.constData(), static_cast<std::size_t>(key.size())));
  if (tmpl == nullptr) {
    say(T("ひな形を開けませんでした：「%1」というひな形はありません").arg(id), true);
    return false;
  }
  plugins_.capture();  // the microphone's plug-ins as they are right now
  if (!app_.applySettings(settingsFromTemplate(app_.settingsJson(), *tmpl))) {
    say(T("ひな形を開けませんでした：設定の値に、このバージョンで読めないものがあります"), true);
    return false;
  }
  app_.setGridMode(tmpl->grid);  // a switch of the screen, not a part of the project file
  plugins_.restore();
  if (afterOpen_) afterOpen_();
  emit app_.settingsEdited();
  app_.notifyChanged();
  fileName_.clear();  // not a saved project yet
  say(T("ひな形「%1」から新規作成しました。保存するまでファイルにはなりません").arg(templateTitle(id)), false);
  return true;
}

bool ProjectController::saveTo(const QString& path) {
  plugins_.capture();  // the plug-ins' settings as they are right now
  QSaveFile file(path);  // the old file stays whole unless the new one is written completely
  const QByteArray text = QJsonDocument(app_.settingsJson()).toJson(QJsonDocument::Indented);
  if (!file.open(QIODevice::WriteOnly) || file.write(text) != text.size() || !file.commit()) {
    say(T("保存できませんでした：%1").arg(file.errorString()), true);
    return false;
  }
  fileName_ = QFileInfo(path).fileName();
  say(T("「%1」に保存しました").arg(fileName_), false);
  return true;
}

// Says in words why a file that parsed as JSON is not a project this program can open.
// Empty when nothing obvious is wrong (the details are then in values the reader refuses).
QString ProjectController::explain(const QJsonObject& file) {
  const QJsonValue format = file.value(QStringLiteral("format"));
  if (format.isUndefined()) return T("backhaulのプロジェクトではありません（「format」がありません）");
  if (!format.isDouble()) return T("backhaulのプロジェクトではありません（「format」が数字ではありません）");
  if (format.toInt() > 1) return T("もっと新しいバージョンのbackhaulで作られています。backhaulを更新してから開いてください");
  if (format.toInt() != 1) return T("backhaulのプロジェクトではありません（「format」が読めません）");
  for (const char* key : {"slots", "audio"}) {
    if (file.value(QLatin1String(key)).isUndefined()) return T("必要な項目「%1」がありません。途中で切れたファイルかもしれません").arg(QLatin1String(key));
  }
  if (!file.value(QStringLiteral("slots")).isArray()) return T("項目「slots」が一覧ではありません");
  if (!file.value(QStringLiteral("audio")).isObject()) return T("項目「audio」が読めません");
  if (file.value(QStringLiteral("slots")).toArray().isEmpty()) return T("枠が1つもありません");
  return QString();
}

bool ProjectController::openFrom(const QString& path) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) {
    say(T("開けませんでした：%1").arg(file.errorString()), true);
    return false;
  }
  if (file.size() > kMaxProjectBytes) {
    say(T("開けませんでした：ファイルが大きすぎます"), true);
    return false;
  }
  const QByteArray bytes = file.readAll();
  if (bytes.trimmed().isEmpty()) {
    say(T("開けませんでした：ファイルが空です"), true);
    return false;
  }
  QJsonParseError parse{};
  const QJsonDocument document = QJsonDocument::fromJson(bytes, &parse);
  if (parse.error != QJsonParseError::NoError) {
    say(T("開けませんでした：backhaulのプロジェクトではないか、壊れています（%1バイト目付近）").arg(parse.offset), true);
    return false;
  }
  if (!document.isObject()) {
    say(T("開けませんでした：backhaulのプロジェクトではありません"), true);
    return false;
  }
  // applySettings checks everything first and changes nothing when the file is not acceptable.
  if (!app_.applySettings(document.object())) {
    const QString why = explain(document.object());
    say(why.isEmpty() ? T("開けませんでした：設定の値に、このバージョンで読めないものがあります")
                      : T("開けませんでした：%1").arg(why),
        true);
    return false;
  }
  plugins_.restore();
  if (afterOpen_) afterOpen_();
  emit app_.settingsEdited();  // from now on this is the set-up that is kept between runs
  app_.notifyChanged();
  fileName_ = QFileInfo(path).fileName();
  say(T("「%1」を開きました").arg(fileName_), false);
  return true;
}
