#include "core/channel_profile.h"

#include <algorithm>

namespace backhaul {

namespace {

// Length in bytes of the UTF-8 character starting at s[i], or 0 when it is not valid.
std::size_t charLength(const std::string& s, std::size_t i) {
  const auto b = static_cast<unsigned char>(s[i]);
  std::size_t n = 0;
  std::uint32_t code = 0;
  if (b < 0x80) return 1;
  if (b >= 0xC2 && b <= 0xDF) { n = 2; code = b & 0x1Fu; }
  else if (b >= 0xE0 && b <= 0xEF) { n = 3; code = b & 0x0Fu; }
  else if (b >= 0xF0 && b <= 0xF4) { n = 4; code = b & 0x07u; }
  else return 0;
  if (i + n > s.size()) return 0;
  for (std::size_t k = 1; k < n; ++k) {
    const auto c = static_cast<unsigned char>(s[i + k]);
    if ((c & 0xC0u) != 0x80u) return 0;
    code = (code << 6) | (c & 0x3Fu);
  }
  if ((n == 3 && code < 0x800) || (n == 4 && (code < 0x10000 || code > 0x10FFFF)) || (code >= 0xD800 && code <= 0xDFFF)) return 0;
  return n;
}

}  // namespace

std::string cleanChannelName(const std::string& raw) {
  std::string out;
  std::size_t chars = 0;
  bool pendingSpace = false;
  for (std::size_t i = 0; i < raw.size();) {
    const std::size_t n = charLength(raw, i);
    if (n == 0) return std::string();
    const auto first = static_cast<unsigned char>(raw[i]);
    const bool control = first < 0x20 || first == 0x7F || (n == 2 && first == 0xC2 && static_cast<unsigned char>(raw[i + 1]) < 0xA0);
    const bool wideSpace = n == 3 && raw.compare(i, 3, "\xE3\x80\x80") == 0;
    if (control || first == ' ' || wideSpace) {
      pendingSpace = !out.empty();
      i += n;
      continue;
    }
    if (pendingSpace) {
      if (chars + 1 >= kMaxChannelNameChars) break;
      out += ' ';
      ++chars;
      pendingSpace = false;
    }
    if (chars >= kMaxChannelNameChars) break;
    out.append(raw, i, n);
    ++chars;
    i += n;
  }
  return out;
}

std::string channelLabel(int channel, const std::string& name) {
  std::string label = "ch " + std::to_string(channel);
  if (!name.empty()) label += " " + name;
  return label;
}

bool ChannelProfileBook::store(const std::string& device, ChannelProfile profile) {
  if (device.empty()) return false;
  entries_.erase(std::remove_if(entries_.begin(), entries_.end(), [&](const Entry& e) { return e.device == device; }),
                 entries_.end());
  if (entries_.size() >= kMaxChannelProfiles) entries_.erase(entries_.begin());
  entries_.push_back({device, std::move(profile)});
  return true;
}

const ChannelProfile* ChannelProfileBook::find(const std::string& device) const {
  for (const Entry& e : entries_) {
    if (e.device == device) return &e.profile;
  }
  return nullptr;
}

}  // namespace backhaul
