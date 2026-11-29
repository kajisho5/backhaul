#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "check.h"
#include "core/osc.h"

using namespace backhaul::osc;

namespace {

Arg i32(std::int32_t v) { Arg a; a.type = ArgType::Int; a.i = v; return a; }
Arg f32(float v) { Arg a; a.type = ArgType::Float; a.f = v; return a; }
Arg str(const std::string& v) { Arg a; a.type = ArgType::String; a.s = v; return a; }
Arg flag(bool v) { Arg a; a.type = v ? ArgType::True : ArgType::False; return a; }

bool parseOne(const std::vector<std::uint8_t>& bytes, std::vector<Message>& out) {
  return parse(bytes.data(), bytes.size(), out);
}

std::uint32_t ip(int a, int b, int c, int d) {
  return (static_cast<std::uint32_t>(a) << 24) | (static_cast<std::uint32_t>(b) << 16) | (static_cast<std::uint32_t>(c) << 8) |
         static_cast<std::uint32_t>(d);
}

std::vector<Network> list(const std::string& text) {
  std::vector<Network> out;
  std::string error;
  CHECK(parseAllowList(text, out, &error));
  return out;
}

void appendBytes(std::vector<std::uint8_t>& to, const std::vector<std::uint8_t>& from) { to.insert(to.end(), from.begin(), from.end()); }

std::vector<std::uint8_t> bundleOf(const std::vector<std::vector<std::uint8_t>>& parts) {
  std::vector<std::uint8_t> b = {'#', 'b', 'u', 'n', 'd', 'l', 'e', 0, 0, 0, 0, 0, 0, 0, 0, 1};
  for (const auto& p : parts) {
    const std::uint32_t n = static_cast<std::uint32_t>(p.size());
    b.push_back(static_cast<std::uint8_t>(n >> 24));
    b.push_back(static_cast<std::uint8_t>(n >> 16));
    b.push_back(static_cast<std::uint8_t>(n >> 8));
    b.push_back(static_cast<std::uint8_t>(n));
    appendBytes(b, p);
  }
  return b;
}

Message msg(const std::string& address, std::vector<Arg> args = {}) { Message m; m.address = address; m.args = std::move(args); return m; }

}  // namespace

void testOsc() {
  {  // the bytes of a message are the ones the specification shows
    const auto bytes = build(msg("/oscillator/4/frequency", {f32(440.0f)}));
    const std::vector<std::uint8_t> expected = {'/', 'o', 's', 'c', 'i', 'l', 'l', 'a', 't', 'o', 'r', '/', '4', '/', 'f', 'r', 'e', 'q',
                                                'u', 'e', 'n', 'c', 'y', 0,   ',', 'f', 0,   0,   0x43, 0xdc, 0, 0};
    CHECK(bytes == expected);
  }
  {  // build and parse agree for every argument type
    const Message in = msg("/backhaul/slot/2/x", {i32(-7), f32(-12.5f), str("abc"), str(""), flag(true), flag(false), str("1234")});
    std::vector<Message> out;
    CHECK(parseOne(build(in), out));
    CHECK(out.size() == 1);
    if (out.size() == 1) {
      CHECK(out[0].address == in.address);
      CHECK(out[0].args.size() == 7);
      if (out[0].args.size() == 7) {
        CHECK(out[0].args[0].type == ArgType::Int && out[0].args[0].i == -7);
        CHECK(out[0].args[1].type == ArgType::Float && out[0].args[1].f == -12.5f);
        CHECK(out[0].args[2].s == "abc");
        CHECK(out[0].args[3].type == ArgType::String && out[0].args[3].s.empty());
        CHECK(out[0].args[4].type == ArgType::True);
        CHECK(out[0].args[5].type == ArgType::False);
        CHECK(out[0].args[6].s == "1234");  // exactly four letters take a whole extra word
      }
    }
  }
  {  // a message without type tags (some old senders) has no arguments
    std::vector<std::uint8_t> bytes = {'/', 'a', 0, 0};
    std::vector<Message> out;
    CHECK(parseOne(bytes, out) && out.size() == 1 && out[0].args.empty());
  }
  {  // build refuses what cannot be written
    CHECK(build(msg("backhaul")).empty());
    CHECK(build(msg("")).empty());
    CHECK(build(msg("/a", std::vector<Arg>(kMaxArgs + 1, i32(0)))).empty());
    CHECK(build(msg("/a", {str(std::string("a\0b", 3))})).empty());
  }
  {  // malformed packets are refused and add nothing
    const auto good = build(msg("/backhaul/slot/1/gain", {f32(-6.0f)}));
    std::vector<Message> out;
    CHECK(!parse(nullptr, 0, out));
    CHECK(!parse(good.data(), 0, out));
    for (std::size_t cut = 1; cut < good.size(); ++cut) {
      std::vector<Message> o;
      // Every shorter prefix is not a packet, except the bare address (a message without type tags).
      CHECK(parse(good.data(), cut, o) == (cut == 24));
      CHECK(o.size() == (cut == 24 ? 1u : 0u));
    }
    auto noSlash = good;
    noSlash[0] = 'x';
    CHECK(!parseOne(noSlash, out));
    auto badTag = good;
    badTag[25] = 'q';  // the type tag after the comma
    CHECK(!parseOne(badTag, out));
    auto junk = good;
    junk.insert(junk.end(), {0, 0, 0, 0});  // bytes left over after the arguments
    CHECK(!parseOne(junk, out));
    auto padNotZero = build(msg("/abcd"));
    padNotZero[6] = 'x';  // the filling after the address is not zero
    CHECK(!parseOne(padNotZero, out));
    std::vector<std::uint8_t> noEnd = {'/', 'a', 'b', 'c'};  // no terminating zero
    CHECK(!parseOne(noEnd, out));
    std::vector<std::uint8_t> big(kMaxPacket + 4, 0);
    big[0] = '/';
    CHECK(!parseOne(big, out));
    const auto manyTags = std::vector<std::uint8_t>{'/', 'a', 0, 0, ',', 'i', 'i', 'i', 'i', 'i', 'i', 'i', 'i', 'i', 0, 0, 0, 0, 0, 0};
    CHECK(!parseOne(manyTags, out));  // nine arguments
    CHECK(out.empty());
  }
  {  // bundles: several messages, a bundle inside a bundle, limits
    const auto a = build(msg("/backhaul/slot/1/gain", {f32(0.0f)}));
    const auto b = build(msg("/backhaul/slot/2/hold", {i32(1)}));
    std::vector<Message> out;
    CHECK(parseOne(bundleOf({a, b}), out) && out.size() == 2);
    out.clear();
    CHECK(parseOne(bundleOf({a, bundleOf({b})}), out) && out.size() == 2);
    out.clear();
    CHECK(!parseOne(bundleOf({a, bundleOf({bundleOf({b})})}), out));  // too deep
    CHECK(out.empty());
    CHECK(!parseOne(bundleOf(std::vector<std::vector<std::uint8_t>>(kMaxBundleMessages + 1, a)), out));
    CHECK(out.empty());
    auto lying = bundleOf({a});
    lying[19] = 0x7f;  // the length of the element is larger than what follows
    CHECK(!parseOne(lying, out));
    CHECK(!parseOne(std::vector<std::uint8_t>{'#', 'b', 'u', 'n', 'd', 'l', 'e', 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0}, out));
  }
  {  // the operations that may be controlled
    auto c = interpret(msg("/backhaul/slot/3/gain", {f32(-6.5f)}));
    CHECK(c && c->kind == Command::Kind::Gain && !c->slide && c->number == 3);
    if (c) CHECK_NEAR(c->gainDb, -6.5, 1e-9);
    c = interpret(msg("/backhaul/slot/s/gain", {i32(3)}));
    CHECK(c && c->slide && c->gainDb == 3.0);
    c = interpret(msg("/backhaul/slot/1/gain", {f32(40.0f)}));
    CHECK(c && c->gainDb == kMaxGainDb);
    c = interpret(msg("/backhaul/slot/1/gain", {i32(-500)}));
    CHECK(c && c->gainDb == kMinGainDb);
    CHECK(!interpret(msg("/backhaul/slot/1/gain", {f32(std::nanf(""))})));
    CHECK(!interpret(msg("/backhaul/slot/1/gain", {str("3")})));
    CHECK(!interpret(msg("/backhaul/slot/1/gain")));
    CHECK(!interpret(msg("/backhaul/slot/1/gain", {f32(1.0f), f32(2.0f)})));
    c = interpret(msg("/backhaul/slot/2/hold", {i32(1)}));
    CHECK(c && c->kind == Command::Kind::Hold && c->hold);
    c = interpret(msg("/backhaul/slot/2/hold", {f32(0.0f)}));
    CHECK(c && !c->hold);
    c = interpret(msg("/backhaul/slot/2/hold", {flag(true)}));
    CHECK(c && c->hold);
    CHECK(!interpret(msg("/backhaul/slot/2/hold", {i32(2)})));
    CHECK(!interpret(msg("/backhaul/slot/2/hold", {f32(0.5f)})));
    CHECK(!interpret(msg("/backhaul/slot/2/hold")));
    c = interpret(msg("/backhaul/slot/4/select"));
    CHECK(c && c->kind == Command::Kind::Select && c->number == 4);
    CHECK(interpret(msg("/backhaul/slot/4/select", {i32(1)})));
    CHECK(interpret(msg("/backhaul/slot/4/select", {flag(true)})));
    CHECK(!interpret(msg("/backhaul/slot/4/select", {i32(0)})));  // the release of a button
    CHECK(!interpret(msg("/backhaul/slot/4/select", {flag(false)})));
    CHECK(!interpret(msg("/backhaul/slot/4/select", {i32(1), i32(1)})));
  }
  {  // everything else is not understood
    CHECK(!interpret(msg("/backhaul/slot/0/gain", {f32(0.0f)})));
    CHECK(!interpret(msg("/backhaul/slot/100/gain", {f32(0.0f)})));
    CHECK(!interpret(msg("/backhaul/slot/-1/gain", {f32(0.0f)})));
    CHECK(!interpret(msg("/backhaul/slot/1a/gain", {f32(0.0f)})));
    CHECK(!interpret(msg("/backhaul/slot/S/gain", {f32(0.0f)})));
    CHECK(!interpret(msg("/backhaul/slot/1/delay", {i32(10)})));
    CHECK(!interpret(msg("/backhaul/slot/1/gain/extra", {f32(0.0f)})));
    CHECK(!interpret(msg("/backhaul/slot/1", {f32(0.0f)})));
    CHECK(!interpret(msg("/backhaul/leave")));
    CHECK(!interpret(msg("/backhaul/slot/1/gain/", {f32(0.0f)})));
    CHECK(!interpret(msg("/other/slot/1/gain", {f32(0.0f)})));
    CHECK(!interpret(msg("/")));
    CHECK(!interpret(msg("")));
  }
  {  // the allow list
    const auto one = list("192.168.10.5");
    CHECK(one.size() == 1 && allowed(one, ip(192, 168, 10, 5)) && !allowed(one, ip(192, 168, 10, 6)));
    const auto net = list("192.168.10.77/24, 10.1.0.9;  172.16.0.0/16\n");
    CHECK(net.size() == 3);
    CHECK(allowed(net, ip(192, 168, 10, 200)) && !allowed(net, ip(192, 168, 11, 1)));
    CHECK(allowed(net, ip(10, 1, 0, 9)) && !allowed(net, ip(10, 1, 0, 10)));
    CHECK(allowed(net, ip(172, 16, 250, 1)) && !allowed(net, ip(172, 17, 0, 1)));
    CHECK(!allowed({}, ip(1, 2, 3, 4)));
    CHECK(list("").empty() && list(" ,; ").empty());
    for (const char* bad : {"192.168.10", "192.168.10.256", "192.168.10.1.1", "a.b.c.d", "192.168.10.1/33", "192.168.10.1/", "192.168.10.1/x",
                            "192.168.10.1/8", "0.0.0.0/0", "192.168.10.1/-1", "192.168..1", "192.168.10.1,1.2.3"}) {
      std::vector<Network> out;
      std::string error;
      CHECK(!parseAllowList(bad, out, &error));
      CHECK(out.empty() && !error.empty());
    }
    std::vector<Network> out;
    std::string error;
    CHECK(!parseAllowList("192.168.10.1/8", out, &error) && error.rfind("wide:", 0) == 0);
    CHECK(!parseAllowList("1.2.3", out, &error) && error == "address:1.2.3");
    CHECK(!parseAllowList("1.2.3.4/40", out, nullptr));
    std::string many;
    for (int i = 0; i < 33; ++i) many += "10.0.0." + std::to_string(i) + " ";
    CHECK(!parseAllowList(many, out, &error) && out.empty());
  }
  {  // when remote control may be switched on at all
    CHECK(!usable(GuardConfig{}));
    CHECK(usable(GuardConfig{list("10.0.0.5"), ""}));
    CHECK(usable(GuardConfig{{}, "longenough"}));
    CHECK(!usable(GuardConfig{{}, "short"}));
    CHECK(!usable(GuardConfig{list("10.0.0.5"), "short"}));  // a password that is set must be a good one
    CHECK(!usable(GuardConfig{{}, std::string(kMaxPasswordLength + 1, 'x')}));
  }
  {  // the guard: source only
    Guard g(GuardConfig{list("10.0.0.0/24"), ""});
    std::vector<Arg> args = {f32(1.0f)};
    CHECK(g.check(ip(10, 0, 0, 7), args, 1000) == Verdict::Accept);
    CHECK(args.size() == 1);  // nothing was taken off: no password is asked for
    CHECK(g.check(ip(10, 0, 1, 7), args, 1000) == Verdict::BadSource);
  }
  {  // the guard: password only; it is the first argument and is taken off
    Guard g(GuardConfig{{}, "correct-horse"});
    std::vector<Arg> good = {str("correct-horse"), f32(-3.0f)};
    CHECK(g.check(ip(1, 2, 3, 4), good, 1000) == Verdict::Accept);
    CHECK(good.size() == 1 && good[0].type == ArgType::Float);
    for (const std::vector<Arg>& wrong : {std::vector<Arg>{}, std::vector<Arg>{f32(1.0f)}, std::vector<Arg>{str("correct-horsE")},
                                         std::vector<Arg>{str("correct-hors")}, std::vector<Arg>{str("correct-horse2")},
                                         std::vector<Arg>{i32(1), str("correct-horse")}}) {
      std::vector<Arg> a = wrong;
      CHECK(g.check(ip(1, 2, 3, 4), a, 2000) == Verdict::BadPassword);
    }
  }
  {  // the guard: both are needed when both are set; the source is looked at first
    Guard g(GuardConfig{list("10.0.0.5"), "correct-horse"});
    std::vector<Arg> a = {str("correct-horse")};
    CHECK(g.check(ip(10, 0, 0, 6), a, 1000) == Verdict::BadSource);
    a = {str("nope-nope")};
    CHECK(g.check(ip(10, 0, 0, 5), a, 1000) == Verdict::BadPassword);
    a = {str("correct-horse")};
    CHECK(g.check(ip(10, 0, 0, 5), a, 1000) == Verdict::Accept);
  }
  {  // too many messages in a second; the next second starts afresh
    Guard g(GuardConfig{list("10.0.0.5"), ""});
    int accepted = 0, refused = 0;
    for (int n = 0; n < 150; ++n) {
      std::vector<Arg> a;
      (g.check(ip(10, 0, 0, 5), a, 5000 + n) == Verdict::Accept ? accepted : refused)++;
    }
    CHECK(accepted == Guard::kMaxPerSecond && refused == 50);
    std::vector<Arg> a;
    CHECK(g.check(ip(10, 0, 0, 5), a, 6500) == Verdict::Accept);
  }
  {  // wrong passwords in a row lock everything for a while, even the right password
    Guard g(GuardConfig{{}, "correct-horse"});
    std::vector<Arg> wrong = {str("guess")};
    for (int n = 0; n < Guard::kMaxWrongPasswords; ++n) {
      std::vector<Arg> a = wrong;
      CHECK(g.check(ip(1, 2, 3, 4), a, 1000 + n * 10) == Verdict::BadPassword);
    }
    std::vector<Arg> right = {str("correct-horse")};
    CHECK(g.check(ip(1, 2, 3, 4), right, 1500) == Verdict::TooMany);
    right = {str("correct-horse")};
    CHECK(g.check(ip(1, 2, 3, 4), right, 1000 + 90 + Guard::kLockMs + 1) == Verdict::Accept);
    // A few slips spread over a long time do not lock anything.
    Guard h(GuardConfig{{}, "correct-horse"});
    for (int n = 0; n < 40; ++n) {
      std::vector<Arg> a = wrong;
      CHECK(h.check(ip(1, 2, 3, 4), a, n * 5000) == Verdict::BadPassword);
    }
    right = {str("correct-horse")};
    CHECK(h.check(ip(1, 2, 3, 4), right, 40 * 5000) == Verdict::Accept);
  }
}
