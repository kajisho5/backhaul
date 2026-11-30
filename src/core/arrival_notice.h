// "Someone has come into a slot": decides whether the operator is told, and with what.
// Pure logic with no clock of its own (the caller passes the time in milliseconds), so it
// can be tested. Showing the notice, and the setting that switches it on, belong to the app.
//
// What it does not do: it plays no sound. A sound for the operator would need a way out
// that is separate from the output channels going to the venue, and there is none yet.
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>

namespace backhaul {

struct ArrivalNotice {
  std::string who;  // the display name of the person who came (may be empty)
  int others = 0;   // how many more came in the same burst, before this one
};

class ArrivalWatch {
 public:
  // Arrivals this soon after the last one are one burst: they get one notice that counts
  // the others instead of one notice each.
  static constexpr std::int64_t kBurstMs = 3000;
  // The same person coming again within this time (a line that blinks) is not news again.
  static constexpr std::int64_t kSamePersonMs = 60 * 1000;
  // Right after this PC came into a meeting the people already there are given their slots;
  // that is not "someone came".
  static constexpr std::int64_t kQuietAfterJoinMs = 10 * 1000;
  // The most names remembered at once (the oldest go first).
  static constexpr std::size_t kMostRemembered = 64;

  // Off at first. Switching it off also forgets who was seen, so that switching it on later
  // starts clean.
  void setEnabled(bool on);
  bool enabled() const { return enabled_; }

  // This PC has come into a meeting (or back into it) at `nowMs`.
  void joined(std::int64_t nowMs);
  // This PC is out of the meeting: nothing is told until it comes in again.
  void left();

  // A person has come into a slot at `nowMs`. Returns what to tell the operator, or nothing.
  // A clock that jumps back is taken as a fresh start (nothing remembered), never as an error.
  std::optional<ArrivalNotice> arrived(std::int64_t nowMs, const std::string& who);

 private:
  void forget();

  bool enabled_ = false;
  bool in_ = false;
  std::int64_t joinedAtMs_ = 0;
  std::int64_t lastMs_ = 0;  // the last arrival that was told (or counted into a burst)
  bool haveLast_ = false;
  int burst_ = 0;            // arrivals in the running burst before the newest one
  std::map<std::string, std::int64_t> seen_;  // name -> when it was last told
};

}  // namespace backhaul
