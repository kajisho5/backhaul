// The diagnostic file: what support needs to understand a problem on this PC, in one text
// file the operator saves and sends along. Made only when the operator asks, never sent by
// the program. Names of people, the meeting ID, keys and passcodes are left out.
#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <functional>

class AppState;
class AudioController;
class LicenceController;
class LogController;
class MeetingController;
class UpdateController;

// The settings without what names people or a meeting (slot names, Zoom names, the meeting
// ID, the name this PC joins under, the word on the slide output, plug-in states).
QJsonObject withoutPersonalSettings(const QJsonObject& settings);

class DiagnosticsController : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool canSave READ canSave CONSTANT)
  Q_PROPERTY(QString message READ message NOTIFY changed)
  Q_PROPERTY(bool failed READ failed NOTIFY changed)

 public:
  using Clock = std::function<qint64()>;  // milliseconds since 1970
  // Any of the pointers may be null (a test, or a PC where that part does not exist).
  DiagnosticsController(AppState& app, QString version, MeetingController* meeting, AudioController* audio,
                        LicenceController* licence, UpdateController* update, LogController* log, Clock clock = {},
                        QObject* parent = nullptr);

  bool canSave() const;
  QString message() const { return message_; }
  bool failed() const { return failed_; }

  QString text() const;
  Q_INVOKABLE void save();
  bool saveTo(const QString& path);

 signals:
  void changed();

 private:
  qint64 nowMs() const;

  AppState& app_;
  QString version_;
  MeetingController* meeting_;
  AudioController* audio_;
  LicenceController* licence_;
  UpdateController* update_;
  LogController* log_;
  Clock clock_;
  QString message_;
  bool failed_ = false;
};
