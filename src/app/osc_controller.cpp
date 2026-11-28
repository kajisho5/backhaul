#include "osc_controller.h"

#include <QElapsedTimer>
#include <QHostAddress>
#include <QNetworkProxy>
#include <cmath>

#include "app_state.h"
#include "credential_store.h"
#include "dictionary_translator.h"

namespace osc = backhaul::osc;

namespace {

std::int64_t steadyMs() {
  static const QElapsedTimer started = [] {
    QElapsedTimer t;
    t.start();
    return t;
  }();
  return started.elapsed();
}

QString explainAllow(const std::string& code) {
  const QString text = QString::fromStdString(code);
  const qsizetype colon = text.indexOf(QLatin1Char(':'));
  const QString kind = text.left(colon);
  const QString item = text.mid(colon + 1);
  if (kind == QStringLiteral("address")) return T("「%1」はIPアドレスとして読めません（例：192.168.10.5）").arg(item);
  if (kind == QStringLiteral("prefix")) return T("「%1」の「/」のあとは0〜32の数字にしてください（例：192.168.10.0/24）").arg(item);
  if (kind == QStringLiteral("wide")) return T("「%1」は範囲が広すぎます。/16より小さい範囲（/16〜/32）にしてください").arg(item);
  return T("許可するPCは32件までです");
}

}  // namespace

OscController::OscController(AppState& app, std::unique_ptr<SecretStore> store, QObject* parent)
    : QObject(parent), app_(app), store_(std::move(store)) {
  if (store_ != nullptr) password_ = QString::fromUtf8(store_->load());
  // Another project was opened or the settings changed while it listens: what the screen
  // shows must be what is in force, so it goes off rather than keep listening under old terms.
  connect(&app_, &AppState::settingsEdited, this, [this] {
    if (socket_ != nullptr && (app_.oscPort() != activePort_ || app_.oscAllow() != activeAllow_)) {
      setEnabled(false);
      say(T("許可するPCかポートが変わったので、OSCを切りました"), false);
    }
  });
}

OscController::~OscController() = default;

int OscController::port() const { return app_.oscPort(); }
QString OscController::allowText() const { return app_.oscAllow(); }
quint16 OscController::localPort() const { return socket_ != nullptr ? socket_->localPort() : 0; }

QString OscController::allowError() const {
  std::vector<osc::Network> parsed;
  std::string error;
  return osc::parseAllowList(app_.oscAllow().toStdString(), parsed, &error) ? QString() : explainAllow(error);
}

std::optional<osc::GuardConfig> OscController::config(QString* why) const {
  osc::GuardConfig c;
  std::string error;
  if (!osc::parseAllowList(app_.oscAllow().toStdString(), c.allow, &error)) {
    if (why != nullptr) *why = explainAllow(error);
    return std::nullopt;
  }
  c.password = password_.toStdString();
  if (!osc::usable(c)) {
    if (why != nullptr) *why = T("許可するPCのIPアドレスか、パスワードのどちらかを決めてください（両方でもかまいません）");
    return std::nullopt;
  }
  return c;
}

bool OscController::canEnable() const { return enabled() || config(nullptr).has_value(); }

void OscController::say(const QString& text, bool failed) {
  message_ = text;
  failed_ = failed;
  emit changed();
}

void OscController::setPort(int port) {
  if (enabled()) return;
  app_.setOscPort(port);
  emit changed();
}

void OscController::setAllowText(const QString& text) {
  if (enabled()) return;
  app_.setOscAllow(text);
  emit changed();
}

void OscController::setPassword(const QString& text) {
  if (enabled()) return;
  if (text.size() < static_cast<qsizetype>(osc::kMinPasswordLength) || text.size() > static_cast<qsizetype>(osc::kMaxPasswordLength)) {
    say(T("パスワードは%1〜%2文字にしてください").arg(osc::kMinPasswordLength).arg(osc::kMaxPasswordLength), true);
    return;
  }
  if (store_ != nullptr && !store_->save(text.toUtf8())) {
    say(T("パスワードを保存できませんでした"), true);
    return;
  }
  password_ = text;
  say(store_ != nullptr ? T("パスワードを決めました") : T("パスワードを決めました（このPCには保存されません）"), false);
}

void OscController::clearPassword() {
  if (enabled()) return;
  if (store_ != nullptr && !store_->clear()) {
    say(T("パスワードを消せませんでした"), true);
    return;
  }
  password_.clear();
  say(T("パスワードを消しました"), false);
}

void OscController::setEnabled(bool on) {
  if (on == enabled()) return;
  if (!on) {
    socket_.reset();
    guard_.reset();
    say(T("OSCを切りました"), false);
    return;
  }
  QString why;
  const std::optional<osc::GuardConfig> c = config(&why);
  if (!c) {
    say(why, true);
    return;
  }
  const int port = app_.oscPort();
  auto socket = std::make_unique<QUdpSocket>();
  socket->setProxy(QNetworkProxy::NoProxy);  // a listening socket has nothing to do with the system's web proxy
  // IPv4 only: the allow list is made of IPv4 addresses.
  if (!socket->bind(QHostAddress::AnyIPv4, static_cast<quint16>(port), QUdpSocket::DontShareAddress)) {
    say(T("ポート%1を使えません（%2）。ほかのソフトが使っていないか確かめてください").arg(port).arg(socket->errorString()), true);
    return;
  }
  guard_ = std::make_unique<osc::Guard>(*c);
  socket_ = std::move(socket);
  activePort_ = app_.oscPort();
  activeAllow_ = app_.oscAllow();
  handled_ = 0;
  refused_ = 0;
  lastRefusal_.clear();
  connect(socket_.get(), &QUdpSocket::readyRead, this, &OscController::readPending);
  say(T("OSCを入れました。ポート%1で待ち受けています").arg(socket_->localPort()), false);
}

void OscController::turnAway(const QString& why) {
  ++refused_;
  lastRefusal_ = why;
}

void OscController::readPending() {
  // A burst is read in full each time but looked at only up to a limit, so that a flood
  // from the network cannot keep the screen from being drawn.
  int budget = 200;
  while (socket_ != nullptr && socket_->hasPendingDatagrams()) {
    const qint64 size = socket_->pendingDatagramSize();
    QHostAddress from;
    QByteArray packet;
    if (budget <= 0 || size < 0 || size > static_cast<qint64>(osc::kMaxPacket)) {
      QByteArray dropped(static_cast<qsizetype>(std::min<qint64>(std::max<qint64>(size, 1), 65536)), 0);
      socket_->readDatagram(dropped.data(), dropped.size(), &from);
      if (budget > 0) turnAway(T("大きすぎるデータ"));
      budget = budget > 0 ? budget : 0;
      continue;
    }
    --budget;
    packet.resize(static_cast<qsizetype>(size));
    socket_->readDatagram(packet.data(), packet.size(), &from);
    bool v4 = false;
    const quint32 source = from.toIPv4Address(&v4);
    if (!v4) {
      turnAway(T("IPv4ではない送り主"));
      continue;
    }
    // Who sent it is looked at before the bytes are, so that a PC that is not allowed gets nothing read.
    if (!guard_->sourceAllowed(source)) {
      turnAway(T("許可していないPCから（%1）").arg(from.toString()));
      continue;
    }
    std::vector<osc::Message> messages;
    if (!osc::parse(reinterpret_cast<const std::uint8_t*>(packet.constData()), static_cast<std::size_t>(packet.size()), messages)) {
      turnAway(T("OSCとして読めないデータ"));
      continue;
    }
    for (osc::Message& m : messages) {
      switch (guard_->check(source, m.args, steadyMs())) {
        case osc::Verdict::BadSource: turnAway(T("許可していないPCから（%1）").arg(from.toString())); continue;  // not reached: looked at above
        case osc::Verdict::BadPassword: turnAway(T("パスワードが違います（%1）").arg(from.toString())); continue;
        case osc::Verdict::TooMany: turnAway(T("多すぎるため受け付けませんでした")); continue;
        case osc::Verdict::Accept: break;
      }
      const std::optional<osc::Command> command = osc::interpret(m);
      if (!command) {
        turnAway(T("対応していない操作です"));
        continue;
      }
      carryOut(*command);
    }
  }
  emit changed();
}

void OscController::carryOut(const osc::Command& command) {
  const auto& rows = app_.slotList()->rows();
  const int row = command.slide ? app_.shareRow() : command.number - 1;
  const bool share = row >= 0 && row < rows.size() && rows[row].situation.kind == backhaul::SlotKind::Share;
  if (row < 0 || row >= rows.size() || share == !command.slide || !app_.slotActive(row)) {
    turnAway(T("その枠はありません"));
    return;
  }
  switch (command.kind) {
    case osc::Command::Kind::Gain: {
      const double steps = std::round((command.gainDb - rows[row].gainDb) / 0.5);
      app_.nudgeGain(row, static_cast<int>(steps));
      break;
    }
    case osc::Command::Kind::Hold: app_.setHeld(row, command.hold); break;
    case osc::Command::Kind::Select: app_.setSelected(row); break;
  }
  ++handled_;
}
