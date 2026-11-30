#include "core/arrival_notice.h"

#include <algorithm>

namespace backhaul {

namespace {

// Blanks around a name do not make another person.
std::string trimmed(const std::string& text) {
  const char* blanks = " \t\r\n";
  const std::size_t first = text.find_first_not_of(blanks);
  if (first == std::string::npos) return {};
  return text.substr(first, text.find_last_not_of(blanks) - first + 1);
}

}  // namespace

void ArrivalWatch::forget() {
  seen_.clear();
  haveLast_ = false;
  burst_ = 0;
}

void ArrivalWatch::setEnabled(bool on) {
  if (on == enabled_) return;
  enabled_ = on;
  forget();
}

void ArrivalWatch::joined(std::int64_t nowMs) {
  in_ = true;
  joinedAtMs_ = nowMs;
  forget();
}

void ArrivalWatch::left() {
  in_ = false;
  forget();
}

std::optional<ArrivalNotice> ArrivalWatch::arrived(std::int64_t nowMs, const std::string& who) {
  if (!enabled_ || !in_) return std::nullopt;
  // The clock went back (the PC's time was corrected): what was remembered is not comparable.
  if ((haveLast_ && nowMs < lastMs_) || nowMs < joinedAtMs_) {
    forget();
    joinedAtMs_ = nowMs - kQuietAfterJoinMs;  // the quiet time is over; it was counted on the old clock
  }
  if (nowMs - joinedAtMs_ < kQuietAfterJoinMs) return std::nullopt;

  const std::string name = trimmed(who);
  if (!name.empty()) {
    const auto it = seen_.find(name);
    if (it != seen_.end() && nowMs - it->second < kSamePersonMs) return std::nullopt;
    // Forget names that are old enough to count as new again, then keep the table small.
    for (auto old = seen_.begin(); old != seen_.end();) {
      old = nowMs - old->second >= kSamePersonMs ? seen_.erase(old) : std::next(old);
    }
    if (seen_.size() >= kMostRemembered) {
      const auto oldest = std::min_element(seen_.begin(), seen_.end(),
                                           [](const auto& a, const auto& b) { return a.second < b.second; });
      seen_.erase(oldest);
    }
    seen_[name] = nowMs;
  }

  burst_ = haveLast_ && nowMs - lastMs_ < kBurstMs ? burst_ + 1 : 0;
  lastMs_ = nowMs;
  haveLast_ = true;
  return ArrivalNotice{name, burst_};
}

}  // namespace backhaul
