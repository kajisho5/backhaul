// OSC (Open Sound Control) over UDP, the small part backhaul needs: reading and writing
// messages, turning them into the few operations that may be remote-controlled, and the
// guard that decides who is let in. No sockets and no Qt here; the program's side
// (src/app/osc_controller) owns the socket and carries the operations out.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace backhaul::osc {

enum class ArgType { Int, Float, String, True, False };

struct Arg {
  ArgType type = ArgType::Int;
  std::int32_t i = 0;
  float f = 0.0f;
  std::string s;
};

struct Message {
  std::string address;  // starts with "/"
  std::vector<Arg> args;
};

constexpr std::size_t kMaxPacket = 1024;       // bigger packets are refused unread
constexpr std::size_t kMaxArgs = 8;
constexpr std::size_t kMaxBundleMessages = 16;  // in one bundle, nested bundles included
constexpr int kMaxBundleDepth = 2;

// Reads one message or one bundle. False when the bytes are not a well-formed packet
// (nothing is added to `out` then). Message addresses must start with "/"; argument types
// other than i, f, s, T and F make the whole message malformed.
bool parse(const std::uint8_t* data, std::size_t size, std::vector<Message>& out);

// Writes one message. Empty when it cannot be written (no leading "/", too many
// arguments, or a text with a zero byte in it).
std::vector<std::uint8_t> build(const Message& message);

// ---- What may be controlled --------------------------------------------------------
//
//   /backhaul/slot/<n>/gain <dB>    level of person slot n (1-based); `s` instead of n = the slide
//   /backhaul/slot/<n>/hold <0|1>   keep the slot's sound from going out (音止め) / let it out
//   /backhaul/slot/<n>/select [1]   put the operator's selection on the slot (press only)
//
// Nothing else is understood.

struct Command {
  enum class Kind { Gain, Hold, Select };
  Kind kind = Kind::Gain;
  bool slide = false;  // the slide slot instead of person slot `number`
  int number = 0;      // 1-based person slot, when not the slide
  double gainDb = 0.0;  // Gain: clamped to kMinGainDb..kMaxGainDb
  bool hold = false;    // Hold
};

constexpr double kMinGainDb = -60.0;
constexpr double kMaxGainDb = 12.0;
constexpr int kMaxSlotNumber = 99;

// Empty for any address or argument that is not one of the operations above.
std::optional<Command> interpret(const Message& message);

// ---- Who is let in -----------------------------------------------------------------

// An IPv4 network: `address` and `mask` in host byte order (a single PC has mask 0xffffffff).
struct Network {
  std::uint32_t address = 0;
  std::uint32_t mask = 0;
};

// "192.168.10.5, 192.168.10.0/24": separated by commas, semicolons, spaces or line breaks.
// A prefix shorter than /16 is refused (it would let most of a network in). On failure
// returns false, leaves `out` empty and says why in `error`: "address:<text>", "prefix:<text>",
// "wide:<text>" (shorter than /16) or "many:" (more than 32 entries).
constexpr int kMinPrefix = 16;
bool parseAllowList(const std::string& text, std::vector<Network>& out, std::string* error);
bool allowed(const std::vector<Network>& list, std::uint32_t address);

constexpr std::size_t kMinPasswordLength = 8;
constexpr std::size_t kMaxPasswordLength = 64;

struct GuardConfig {
  std::vector<Network> allow;  // empty = any source may send (then a password is required)
  std::string password;        // empty = none asked for (then an allow list is required)
};

// Remote control may only be switched on with a source list or a password, or both.
bool usable(const GuardConfig& config);

enum class Verdict {
  Accept,
  BadSource,    // the sender is not on the allow list
  BadPassword,  // the first argument is not the password
  TooMany,      // too many messages this second, or locked after wrong passwords
};

// Decides for each message. When a password is set, the first argument of every message
// must be that password as a string; `check` removes it from `args` on acceptance.
class Guard {
 public:
  static constexpr int kMaxPerSecond = 100;
  static constexpr int kMaxWrongPasswords = 10;  // within kWrongWindowMs ...
  static constexpr std::int64_t kWrongWindowMs = 10000;
  static constexpr std::int64_t kLockMs = 10000;  // ... and then everything is refused for this long

  explicit Guard(GuardConfig config) : config_(std::move(config)) {}

  // Whether the sender is on the allow list (true when there is none). `check` looks at it too.
  bool sourceAllowed(std::uint32_t source) const { return config_.allow.empty() || allowed(config_.allow, source); }

  Verdict check(std::uint32_t source, std::vector<Arg>& args, std::int64_t nowMs);

 private:
  GuardConfig config_;
  std::int64_t windowStartMs_ = 0;
  int inWindow_ = 0;
  std::int64_t wrongStartMs_ = 0;
  int wrong_ = 0;
  std::int64_t lockedUntilMs_ = 0;
};

}  // namespace backhaul::osc
