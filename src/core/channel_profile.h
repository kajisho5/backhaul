// Names for the output channels, and what is remembered per output device:
// a multi-channel device (a Dante card, a mixer's USB) means something different on
// every channel, so its names and its slot assignments are kept under the device's name.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace backhaul {

constexpr std::size_t kMaxChannelNameChars = 16;  // characters (not bytes): it has to fit a column heading
constexpr std::size_t kMaxChannelProfiles = 16;   // devices remembered at once

// A name as it may be kept: control characters become spaces, runs of spaces (including
// the full-width one) collapse, both ends are trimmed, and it is cut to kMaxChannelNameChars
// characters without splitting a UTF-8 character. Invalid UTF-8 gives an empty name.
std::string cleanChannelName(const std::string& raw);

// "ch 3" or "ch 3 FOH L". `channel` is 1-based.
std::string channelLabel(int channel, const std::string& name);

struct ChannelProfile {
  std::vector<std::string> names;    // index 0 = ch 1; empty = no name
  std::vector<std::uint32_t> routes;  // one bit mask per slot row (bit 0 = ch 1)
};

// Profiles by device name. Storing for a name that is there replaces it; when full,
// the one stored longest ago is dropped.
class ChannelProfileBook {
 public:
  // An empty device name is not stored (returns false).
  bool store(const std::string& device, ChannelProfile profile);
  const ChannelProfile* find(const std::string& device) const;
  void clear() { entries_.clear(); }
  std::size_t size() const { return entries_.size(); }

  struct Entry {
    std::string device;
    ChannelProfile profile;
  };
  const std::vector<Entry>& entries() const { return entries_; }  // oldest first

 private:
  std::vector<Entry> entries_;
};

}  // namespace backhaul
