#include "core/osc.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace backhaul::osc {
namespace {

std::size_t padded(std::size_t n) { return (n + 4) & ~static_cast<std::size_t>(3); }  // text plus its zero byte, to 4

// A text that ends in zero bytes up to a 4-byte boundary. Moves `pos` past it.
bool readText(const std::uint8_t* d, std::size_t size, std::size_t& pos, std::string& out) {
  std::size_t end = pos;
  while (end < size && d[end] != 0) ++end;
  if (end >= size) return false;  // no terminating zero
  const std::size_t next = pos + padded(end - pos);
  if (next > size) return false;
  for (std::size_t i = end; i < next; ++i) {
    if (d[i] != 0) return false;
  }
  out.assign(reinterpret_cast<const char*>(d + pos), end - pos);
  pos = next;
  return true;
}

bool readU32(const std::uint8_t* d, std::size_t size, std::size_t& pos, std::uint32_t& out) {
  if (pos > size || size - pos < 4) return false;
  out = (std::uint32_t{d[pos]} << 24) | (std::uint32_t{d[pos + 1]} << 16) | (std::uint32_t{d[pos + 2]} << 8) | d[pos + 3];
  pos += 4;
  return true;
}

bool parseMessage(const std::uint8_t* d, std::size_t size, Message& out) {
  std::size_t pos = 0;
  if (!readText(d, size, pos, out.address) || out.address.empty() || out.address[0] != '/') return false;
  if (pos == size) return true;  // old senders leave the type tags out: a message without arguments
  std::string tags;
  if (!readText(d, size, pos, tags) || tags.empty() || tags[0] != ',') return false;
  if (tags.size() - 1 > kMaxArgs) return false;
  for (std::size_t t = 1; t < tags.size(); ++t) {
    Arg a;
    switch (tags[t]) {
      case 'i': {
        std::uint32_t v = 0;
        if (!readU32(d, size, pos, v)) return false;
        a.type = ArgType::Int;
        a.i = static_cast<std::int32_t>(v);
        break;
      }
      case 'f': {
        std::uint32_t v = 0;
        if (!readU32(d, size, pos, v)) return false;
        a.type = ArgType::Float;
        std::memcpy(&a.f, &v, sizeof a.f);
        break;
      }
      case 's':
        a.type = ArgType::String;
        if (!readText(d, size, pos, a.s)) return false;
        break;
      case 'T': a.type = ArgType::True; break;
      case 'F': a.type = ArgType::False; break;
      default: return false;
    }
    out.args.push_back(std::move(a));
  }
  return pos == size;
}

bool parseInto(const std::uint8_t* d, std::size_t size, int depth, std::vector<Message>& out) {
  if (size == 0 || size % 4 != 0) return false;
  if (d[0] == '/') {
    if (out.size() >= kMaxBundleMessages) return false;
    Message m;
    if (!parseMessage(d, size, m)) return false;
    out.push_back(std::move(m));
    return true;
  }
  static const char kBundle[8] = {'#', 'b', 'u', 'n', 'd', 'l', 'e', '\0'};
  if (depth >= kMaxBundleDepth || size < 16 || std::memcmp(d, kBundle, 8) != 0) return false;
  std::size_t pos = 16;  // the name and the time tag
  while (pos < size) {
    std::uint32_t length = 0;
    if (!readU32(d, size, pos, length) || length > size - pos) return false;
    if (!parseInto(d + pos, length, depth + 1, out)) return false;
    pos += length;
  }
  return true;
}

void putU32(std::vector<std::uint8_t>& out, std::uint32_t v) {
  out.push_back(static_cast<std::uint8_t>(v >> 24));
  out.push_back(static_cast<std::uint8_t>(v >> 16));
  out.push_back(static_cast<std::uint8_t>(v >> 8));
  out.push_back(static_cast<std::uint8_t>(v));
}

bool putText(std::vector<std::uint8_t>& out, const std::string& text) {
  if (text.find('\0') != std::string::npos) return false;
  out.insert(out.end(), text.begin(), text.end());
  out.insert(out.end(), padded(text.size()) - text.size(), 0);
  return true;
}

bool parseNumber(const std::string& text, int max, int& out) {
  if (text.empty() || text.size() > 3) return false;
  int v = 0;
  for (char c : text) {
    if (c < '0' || c > '9') return false;
    v = v * 10 + (c - '0');
  }
  if (v < 1 || v > max) return false;
  out = v;
  return true;
}

std::vector<std::string> splitPath(const std::string& address) {
  std::vector<std::string> parts;
  std::size_t start = 1;
  while (start <= address.size()) {
    const std::size_t slash = address.find('/', start);
    const std::size_t end = slash == std::string::npos ? address.size() : slash;
    parts.push_back(address.substr(start, end - start));
    if (slash == std::string::npos) break;
    start = slash + 1;
  }
  return parts;
}

bool parseAddress(const std::string& text, std::uint32_t& out) {
  std::uint32_t value = 0;
  int parts = 0;
  std::size_t i = 0;
  while (true) {
    if (i >= text.size() || text[i] < '0' || text[i] > '9') return false;
    int octet = 0;
    int digits = 0;
    while (i < text.size() && text[i] >= '0' && text[i] <= '9') {
      octet = octet * 10 + (text[i] - '0');
      if (++digits > 3 || octet > 255) return false;
      ++i;
    }
    value = (value << 8) | static_cast<std::uint32_t>(octet);
    if (++parts == 4) break;
    if (i >= text.size() || text[i] != '.') return false;
    ++i;
  }
  if (i != text.size()) return false;
  out = value;
  return true;
}

bool sameText(const std::string& a, const std::string& b) {
  // Always looks at every byte of the longer text, so the time taken does not say how much matched.
  unsigned diff = a.size() == b.size() ? 0u : 1u;
  const std::size_t n = std::max(a.size(), b.size());
  for (std::size_t i = 0; i < n; ++i) {
    const unsigned x = i < a.size() ? static_cast<unsigned char>(a[i]) : 0u;
    const unsigned y = i < b.size() ? static_cast<unsigned char>(b[i]) : 0u;
    diff |= x ^ y;
  }
  return diff == 0;
}

}  // namespace

bool parse(const std::uint8_t* data, std::size_t size, std::vector<Message>& out) {
  if (data == nullptr || size > kMaxPacket) return false;
  std::vector<Message> found;
  if (!parseInto(data, size, 0, found)) return false;
  for (Message& m : found) out.push_back(std::move(m));
  return true;
}

std::vector<std::uint8_t> build(const Message& message) {
  if (message.address.empty() || message.address[0] != '/' || message.args.size() > kMaxArgs) return {};
  std::vector<std::uint8_t> out;
  if (!putText(out, message.address)) return {};
  std::string tags = ",";
  for (const Arg& a : message.args) {
    switch (a.type) {
      case ArgType::Int: tags += 'i'; break;
      case ArgType::Float: tags += 'f'; break;
      case ArgType::String: tags += 's'; break;
      case ArgType::True: tags += 'T'; break;
      case ArgType::False: tags += 'F'; break;
    }
  }
  putText(out, tags);
  for (const Arg& a : message.args) {
    if (a.type == ArgType::Int) {
      putU32(out, static_cast<std::uint32_t>(a.i));
    } else if (a.type == ArgType::Float) {
      std::uint32_t v = 0;
      std::memcpy(&v, &a.f, sizeof v);
      putU32(out, v);
    } else if (a.type == ArgType::String && !putText(out, a.s)) {
      return {};
    }
  }
  return out;
}

std::optional<Command> interpret(const Message& message) {
  if (message.address.empty() || message.address[0] != '/') return std::nullopt;
  const std::vector<std::string> p = splitPath(message.address);
  if (p.size() != 4 || p[0] != "backhaul" || p[1] != "slot") return std::nullopt;
  Command c;
  if (p[2] == "s") {
    c.slide = true;
  } else if (!parseNumber(p[2], kMaxSlotNumber, c.number)) {
    return std::nullopt;
  }
  const auto& args = message.args;
  const auto number = [](const Arg& a, double& v) {
    if (a.type == ArgType::Int) v = a.i;
    else if (a.type == ArgType::Float) v = static_cast<double>(a.f);
    else return false;
    return std::isfinite(v);
  };
  if (p[3] == "gain") {
    double v = 0.0;
    if (args.size() != 1 || !number(args[0], v)) return std::nullopt;
    c.kind = Command::Kind::Gain;
    c.gainDb = std::clamp(v, kMinGainDb, kMaxGainDb);
    return c;
  }
  if (p[3] == "hold") {
    if (args.size() != 1) return std::nullopt;
    double v = 0.0;
    if (args[0].type == ArgType::True) c.hold = true;
    else if (args[0].type == ArgType::False) c.hold = false;
    else if (number(args[0], v) && (v == 0.0 || v == 1.0)) c.hold = v == 1.0;
    else return std::nullopt;
    c.kind = Command::Kind::Hold;
    return c;
  }
  if (p[3] == "select") {
    // A button sends 1 on press and 0 on release: only the press selects.
    double v = 1.0;
    if (args.size() > 1 || (args.size() == 1 && args[0].type != ArgType::True && !number(args[0], v))) return std::nullopt;
    if (!args.empty() && (args[0].type == ArgType::False || v == 0.0)) return std::nullopt;
    c.kind = Command::Kind::Select;
    return c;
  }
  return std::nullopt;
}

bool parseAllowList(const std::string& text, std::vector<Network>& out, std::string* error) {
  out.clear();
  const auto fail = [&](const std::string& why) {
    out.clear();
    if (error != nullptr) *error = why;
    return false;
  };
  std::string item;
  const auto flush = [&]() -> const char* {
    if (item.empty()) return nullptr;
    int prefix = 32;
    std::string host = item;
    const std::size_t slash = item.find('/');
    if (slash != std::string::npos) {
      host = item.substr(0, slash);
      const std::string digits = item.substr(slash + 1);
      if (digits.empty() || digits.size() > 2) return "prefix";
      prefix = 0;
      for (char c : digits) {
        if (c < '0' || c > '9') return "prefix";
        prefix = prefix * 10 + (c - '0');
      }
      if (prefix > 32) return "prefix";
      if (prefix < kMinPrefix) return "wide";
    }
    Network n;
    if (!parseAddress(host, n.address)) return "address";
    n.mask = prefix == 0 ? 0 : (~std::uint32_t{0}) << (32 - prefix);
    n.address &= n.mask;
    out.push_back(n);
    item.clear();
    return nullptr;
  };
  const auto explain = [&](const char* code) {
    const std::string shown = item;
    return fail(std::string(code) + ":" + shown);
  };
  for (char c : text) {
    if (c == ',' || c == ';' || c == ' ' || c == '\n' || c == '\r' || c == '\t') {
      if (const char* code = flush()) return explain(code);
    } else {
      item += c;
    }
  }
  if (const char* code = flush()) return explain(code);
  if (out.size() > 32) return fail("many:");
  return true;
}

bool allowed(const std::vector<Network>& list, std::uint32_t address) {
  return std::any_of(list.begin(), list.end(), [address](const Network& n) { return (address & n.mask) == n.address; });
}

bool usable(const GuardConfig& config) {
  if (!config.password.empty() && (config.password.size() < kMinPasswordLength || config.password.size() > kMaxPasswordLength)) return false;
  return !config.allow.empty() || !config.password.empty();
}

Verdict Guard::check(std::uint32_t source, std::vector<Arg>& args, std::int64_t nowMs) {
  if (!sourceAllowed(source)) return Verdict::BadSource;
  if (nowMs < lockedUntilMs_) return Verdict::TooMany;
  if (nowMs - windowStartMs_ >= 1000 || nowMs < windowStartMs_) {
    windowStartMs_ = nowMs;
    inWindow_ = 0;
  }
  if (++inWindow_ > kMaxPerSecond) return Verdict::TooMany;
  if (config_.password.empty()) return Verdict::Accept;
  const bool right = !args.empty() && args[0].type == ArgType::String && sameText(args[0].s, config_.password);
  if (!right) {
    if (nowMs - wrongStartMs_ >= kWrongWindowMs || nowMs < wrongStartMs_) {
      wrongStartMs_ = nowMs;
      wrong_ = 0;
    }
    if (++wrong_ >= kMaxWrongPasswords) {
      lockedUntilMs_ = nowMs + kLockMs;
      wrong_ = 0;
    }
    return Verdict::BadPassword;
  }
  args.erase(args.begin());
  return Verdict::Accept;
}

}  // namespace backhaul::osc
