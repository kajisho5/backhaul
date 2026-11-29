// Remote control by OSC over UDP, for the few things a control surface or another program
// may do: set a slot's level, hold or release its sound, move the operator's selection.
// What is understood and who is let in is decided in core/osc.h; this class owns the
// socket and carries the operations out through AppState, like a click on the screen.
//
// Off at every start. It listens only while switched on, and it cannot be switched on
// without a list of allowed PCs or a password (see docs/osc.ja.md).
#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QUdpSocket>
#include <memory>
#include <optional>

#include "core/osc.h"

class AppState;
class SecretStore;

class OscController : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool enabled READ enabled NOTIFY changed)
  Q_PROPERTY(bool canEnable READ canEnable NOTIFY changed)
  Q_PROPERTY(int port READ port NOTIFY changed)
  Q_PROPERTY(QString allowText READ allowText NOTIFY changed)
  Q_PROPERTY(QString allowError READ allowError NOTIFY changed)  // empty when the list reads well
  Q_PROPERTY(bool hasPassword READ hasPassword NOTIFY changed)
  Q_PROPERTY(bool passwordKept READ passwordKept CONSTANT)  // false: the password is not saved on this PC
  Q_PROPERTY(QString message READ message NOTIFY changed)
  Q_PROPERTY(bool failed READ failed NOTIFY changed)
  Q_PROPERTY(int handled READ handled NOTIFY changed)  // operations carried out since it was switched on
  Q_PROPERTY(int refused READ refused NOTIFY changed)  // packets turned away since it was switched on
  Q_PROPERTY(QString lastRefusal READ lastRefusal NOTIFY changed)

 public:
  /// `store` may be null: the password is then kept in memory only.
  OscController(AppState& app, std::unique_ptr<SecretStore> store, QObject* parent = nullptr);
  ~OscController() override;

  bool enabled() const { return socket_ != nullptr; }
  bool canEnable() const;
  int port() const;
  QString allowText() const;
  QString allowError() const;
  bool hasPassword() const { return !password_.isEmpty(); }
  bool passwordKept() const { return store_ != nullptr; }
  QString message() const { return message_; }
  bool failed() const { return failed_; }
  int handled() const { return handled_; }
  int refused() const { return refused_; }
  QString lastRefusal() const { return lastRefusal_; }
  /// The port the socket is bound to now, 0 when off.
  quint16 localPort() const;

  Q_INVOKABLE void setEnabled(bool on);
  Q_INVOKABLE void setPort(int port);
  Q_INVOKABLE void setAllowText(const QString& text);
  /// Refused (with a message) when shorter than the minimum. Not while switched on.
  Q_INVOKABLE void setPassword(const QString& text);
  Q_INVOKABLE void clearPassword();

 signals:
  void changed();

 private:
  void readPending();
  void carryOut(const backhaul::osc::Command& command);
  void turnAway(const QString& why);
  void say(const QString& text, bool failed);
  std::optional<backhaul::osc::GuardConfig> config(QString* why) const;

  AppState& app_;
  std::unique_ptr<SecretStore> store_;
  QString password_;
  std::unique_ptr<QUdpSocket> socket_;
  std::unique_ptr<backhaul::osc::Guard> guard_;
  QString activeAllow_;
  int activePort_ = 0;
  QString message_;
  bool failed_ = false;
  int handled_ = 0;
  int refused_ = 0;
  QString lastRefusal_;
};
