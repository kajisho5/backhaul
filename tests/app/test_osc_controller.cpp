// Remote control by OSC, for real over the loopback network: what is carried out, what is
// turned away, and that nothing listens while it is off.
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QHostAddress>
#include <QNetworkProxy>
#include <QJsonDocument>
#include <QJsonObject>
#include <QThread>
#include <QUdpSocket>
#include <functional>

#include "app_state.h"
#include "check.h"
#include "core/osc.h"
#include "credential_store.h"
#include "osc_controller.h"

namespace osc = backhaul::osc;

namespace {

struct MemorySecret final : SecretStore {
  QByteArray kept;
  QByteArray load() override { return kept; }
  bool save(const QByteArray& s) override { kept = s; return true; }
  bool clear() override { kept.clear(); return true; }
};

osc::Arg num(float v) { osc::Arg a; a.type = osc::ArgType::Float; a.f = v; return a; }
osc::Arg whole(int v) { osc::Arg a; a.type = osc::ArgType::Int; a.i = v; return a; }
osc::Arg text(const char* v) { osc::Arg a; a.type = osc::ArgType::String; a.s = v; return a; }

void pump(int ms) {
  QElapsedTimer t;
  t.start();
  while (t.elapsed() < ms) {
    QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    QThread::msleep(2);
  }
}

bool waitFor(const std::function<bool()>& done) {
  QElapsedTimer t;
  t.start();
  while (t.elapsed() < 2000) {
    QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    if (done()) return true;
    QThread::msleep(2);
  }
  return done();
}

void send(quint16 port, const QByteArray& bytes) {
  QUdpSocket s;
  s.writeDatagram(bytes, QHostAddress::LocalHost, port);
}

void send(quint16 port, const char* address, std::vector<osc::Arg> args) {
  osc::Message m;
  m.address = address;
  m.args = std::move(args);
  const auto bytes = osc::build(m);
  send(port, QByteArray(reinterpret_cast<const char*>(bytes.data()), static_cast<qsizetype>(bytes.size())));
}

// A port nobody uses right now.
int freePort() {
  QUdpSocket s;
  s.bind(QHostAddress::AnyIPv4, 0);
  return s.localPort();
}

struct Rig {
  AppState app;
  std::unique_ptr<OscController> osc;
  explicit Rig(std::unique_ptr<SecretStore> store = nullptr) {
    app.loadDefaults();
    app.setRole(QStringLiteral("all"));
    app.setOscPort(freePort());
    osc = std::make_unique<OscController>(app, std::move(store));
  }
};

}  // namespace

int main(int argc, char* argv[]) {
  QGuiApplication qtApp(argc, argv);
  QNetworkProxy::setApplicationProxy(QNetworkProxy::NoProxy);  // the test's own sockets never ask the system's proxy settings

  {  // off by itself; it cannot be switched on with neither a source list nor a password
    Rig r;
    CHECK(!r.osc->enabled() && !r.osc->canEnable() && r.osc->localPort() == 0);
    r.osc->setEnabled(true);
    CHECK(!r.osc->enabled() && r.osc->failed() && !r.osc->message().isEmpty());
    r.osc->setAllowText(QStringLiteral("10.0.0.0/8"));  // too wide
    CHECK(!r.osc->allowError().isEmpty() && !r.osc->canEnable());
    r.osc->setEnabled(true);
    CHECK(!r.osc->enabled());
    r.osc->setAllowText(QStringLiteral("127.0.0.1"));
    CHECK(r.osc->allowError().isEmpty() && r.osc->canEnable());
  }

  {  // the three operations, from an allowed PC
    Rig r;
    r.osc->setAllowText(QStringLiteral("127.0.0.1"));
    r.osc->setEnabled(true);
    CHECK(r.osc->enabled() && !r.osc->failed());
    const quint16 port = r.osc->localPort();
    CHECK(port == r.app.oscPort());

    send(port, "/backhaul/slot/2/gain", {num(-6.0f)});
    CHECK(waitFor([&] { return r.app.slotList()->rows()[1].gainDb == -6.0; }));
    send(port, "/backhaul/slot/2/gain", {whole(100)});  // clamped to the top of the range
    CHECK(waitFor([&] { return r.app.slotList()->rows()[1].gainDb == 12.0; }));
    send(port, "/backhaul/slot/1/hold", {whole(1)});
    CHECK(waitFor([&] { return r.app.slotList()->rows()[0].held; }));
    send(port, "/backhaul/slot/1/hold", {whole(0)});
    CHECK(waitFor([&] { return !r.app.slotList()->rows()[0].held; }));
    send(port, "/backhaul/slot/3/select", {});
    CHECK(waitFor([&] { return r.app.selected() == 2; }));
    send(port, "/backhaul/slot/1/select", {whole(0)});  // the release of a button
    send(port, "/backhaul/slot/s/gain", {num(-3.5f)});
    CHECK(waitFor([&] { return r.app.slotList()->rows()[r.app.shareRow()].gainDb == -3.5; }));
    CHECK(r.app.selected() == 2);
    CHECK(r.osc->handled() == 6 && r.osc->refused() == 1);  // the release was turned away
  }

  {  // a bundle carries several operations at once
    Rig r;
    r.osc->setAllowText(QStringLiteral("127.0.0.1"));
    r.osc->setEnabled(true);
    osc::Message a, b;
    a.address = "/backhaul/slot/1/gain";
    a.args = {num(-10.0f)};
    b.address = "/backhaul/slot/4/hold";
    b.args = {whole(1)};
    const auto pa = osc::build(a), pb = osc::build(b);
    QByteArray bundle("#bundle\0", 8);
    bundle.append(QByteArray(7, '\0')).append('\x01');
    for (const auto* p : {&pa, &pb}) {
      const int n = static_cast<int>(p->size());
      bundle.append(char(0)).append(char(0)).append(char(n >> 8)).append(char(n));
      bundle.append(reinterpret_cast<const char*>(p->data()), n);
    }
    send(r.osc->localPort(), bundle);
    CHECK(waitFor([&] { return r.app.slotList()->rows()[0].gainDb == -10.0 && r.app.slotList()->rows()[3].held; }));
  }

  {  // a PC that is not on the list changes nothing and is counted
    Rig r;
    r.osc->setAllowText(QStringLiteral("10.9.9.9"));
    r.osc->setEnabled(true);
    send(r.osc->localPort(), "/backhaul/slot/2/gain", {num(-6.0f)});
    CHECK(waitFor([&] { return r.osc->refused() == 1; }));
    CHECK(r.app.slotList()->rows()[1].gainDb == 0.0 && r.osc->handled() == 0);
    CHECK(!r.osc->lastRefusal().isEmpty());
  }

  {  // the password is the first argument; a wrong or missing one changes nothing
    Rig r;
    r.osc->setPassword(QStringLiteral("short"));
    CHECK(!r.osc->hasPassword() && r.osc->failed());
    r.osc->setPassword(QStringLiteral("sample-pass-1"));
    CHECK(r.osc->hasPassword() && !r.osc->failed());
    r.osc->setEnabled(true);  // a password alone is enough
    CHECK(r.osc->enabled());
    const quint16 port = r.osc->localPort();
    send(port, "/backhaul/slot/2/gain", {num(-6.0f)});
    send(port, "/backhaul/slot/2/gain", {text("wrong-pass-1"), num(-6.0f)});
    CHECK(waitFor([&] { return r.osc->refused() == 2; }));
    CHECK(r.app.slotList()->rows()[1].gainDb == 0.0);
    send(port, "/backhaul/slot/2/gain", {text("sample-pass-1"), num(-6.0f)});
    CHECK(waitFor([&] { return r.app.slotList()->rows()[1].gainDb == -6.0; }));
    // While it listens, the password and the list cannot be changed.
    r.osc->setPassword(QStringLiteral("another-pass-2"));
    r.osc->clearPassword();
    CHECK(r.osc->hasPassword());
  }

  {  // what is not an operation, or not a slot, is turned away; junk does no harm
    Rig r;
    r.osc->setAllowText(QStringLiteral("127.0.0.1"));
    r.osc->setEnabled(true);
    const quint16 port = r.osc->localPort();
    send(port, "/backhaul/slot/9/gain", {num(0.0f)});   // no such slot
    send(port, "/backhaul/leave", {});                  // not something that may be controlled
    send(port, "/backhaul/slot/1/delay", {whole(500)});
    send(port, QByteArray("not osc at all"));
    send(port, QByteArray(2000, '/'));                  // too big
    send(port, QByteArray());
    CHECK(waitFor([&] { return r.osc->refused() >= 5; }));
    CHECK(r.osc->handled() == 0 && r.app.slotList()->rows()[0].delayMs == 0);
    send(port, "/backhaul/slot/1/hold", {whole(1)});  // still alive afterwards
    CHECK(waitFor([&] { return r.app.slotList()->rows()[0].held; }));
  }

  {  // switched off: the port is closed and nothing is carried out
    Rig r;
    r.osc->setAllowText(QStringLiteral("127.0.0.1"));
    r.osc->setEnabled(true);
    const quint16 port = r.osc->localPort();
    r.osc->setEnabled(false);
    CHECK(!r.osc->enabled() && r.osc->localPort() == 0);
    send(port, "/backhaul/slot/1/hold", {whole(1)});
    pump(150);
    CHECK(!r.app.slotList()->rows()[0].held);
    QUdpSocket again;  // the port can be taken by someone else
    CHECK(again.bind(QHostAddress::AnyIPv4, port));
  }

  {  // a port somebody else uses: it says so and stays off
    Rig r;
    QUdpSocket busy;
    CHECK(busy.bind(QHostAddress::AnyIPv4, 0, QUdpSocket::DontShareAddress));
    r.app.setOscPort(busy.localPort());
    r.osc->setAllowText(QStringLiteral("127.0.0.1"));
    r.osc->setEnabled(true);
    CHECK(!r.osc->enabled() && r.osc->failed());
  }

  {  // changing the port or the list from outside (a project opened) switches it off
    Rig r;
    r.osc->setAllowText(QStringLiteral("127.0.0.1"));
    r.osc->setEnabled(true);
    r.app.setOscAllow(QStringLiteral("127.0.0.2"));
    CHECK(!r.osc->enabled());
  }

  {  // the password is kept in the protected store and found again; clearing removes it
    auto* store = new MemorySecret;
    {
      Rig r{std::unique_ptr<SecretStore>(store)};
      r.osc->setPassword(QStringLiteral("sample-pass-1"));
      CHECK(store->kept == "sample-pass-1");
    }
    auto* again = new MemorySecret;
    again->kept = "sample-pass-1";
    Rig second{std::unique_ptr<SecretStore>(again)};
    CHECK(second.osc->hasPassword() && second.osc->passwordKept());
    second.osc->clearPassword();
    CHECK(!second.osc->hasPassword() && again->kept.isEmpty());
  }

  {  // the settings file keeps the port and the list, never the switch or the password
    AppState a;
    a.loadDefaults();
    CHECK(!a.settingsJson().contains(QStringLiteral("osc")));  // nothing set: nothing written
    a.setOscPort(9100);
    a.setOscAllow(QStringLiteral("192.168.10.5, 192.168.10.0/24"));
    const QJsonObject json = a.settingsJson();
    CHECK(json.value(QStringLiteral("osc")).toObject().value(QStringLiteral("port")).toInt() == 9100);
    CHECK(!QJsonDocument(json).toJson().contains("password"));
    AppState b;
    CHECK(b.applySettings(json));
    CHECK(b.oscPort() == 9100 && b.oscAllow() == QStringLiteral("192.168.10.5, 192.168.10.0/24"));
    QJsonObject broken = json;
    broken[QStringLiteral("osc")] = QJsonObject{{QStringLiteral("port"), 80}, {QStringLiteral("allow"), QString()}};
    AppState c;
    CHECK(!c.applySettings(broken));  // a privileged port is not a settings file this program wrote
    a.setOscPort(80);
    CHECK(a.oscPort() == 9100);
  }

  if (testing::failures() != 0) {
    std::printf("%d check(s) failed\n", testing::failures());
    return 1;
  }
  std::printf("all tests passed\n");
  return 0;
}
