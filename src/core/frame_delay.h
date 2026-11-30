// Holds pictures back for a set time, so a picture can be lined up with a sound that is
// later than it (lip-sync). Knows nothing about what a picture is: the caller says how
// big each one is and what time it is.
#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <utility>
#include <vector>

namespace backhaul {

inline constexpr int kMaxVideoDelayMs = 500;  // the longest a picture is held back
inline constexpr int kVideoDelayStepMs = 10;
// The most one slot may hold back at a time. A 1080p picture is about 8 MB, so this keeps
// half a second at 30 pictures a second (15 of them, about 124 MB) with room to spare.
inline constexpr std::size_t kMaxVideoDelayBytes = std::size_t{192} * 1024 * 1024;

inline int clampVideoDelayMs(long long ms) {
  if (ms < 0) return 0;
  if (ms > kMaxVideoDelayMs) return kMaxVideoDelayMs;
  return static_cast<int>(ms);
}

template <class Picture>
class FrameDelay {
 public:
  explicit FrameDelay(std::size_t maxBytes = kMaxVideoDelayBytes) : maxBytes_(maxBytes) {}

  // Takes effect for the pictures already waiting too: a shorter delay lets them go sooner.
  void setDelayMs(int ms) { delayMs_ = clampVideoDelayMs(ms); }
  int delayMs() const { return delayMs_; }

  // `nowMs` is any steady clock, in milliseconds. If the waiting pictures grow past the byte
  // limit the oldest are let go (never kept silently late); `dropped()` counts them.
  void push(std::int64_t nowMs, Picture picture, std::size_t bytes) {
    waiting_.push_back(Item{nowMs, std::move(picture), bytes});
    bytes_ += bytes;
    while (bytes_ > maxBytes_ && waiting_.size() > 1) {
      bytes_ -= waiting_.front().bytes;
      waiting_.pop_front();
      ++dropped_;
    }
  }

  // The pictures whose time has come, oldest first. Appends to `out`; returns how many.
  std::size_t takeDue(std::int64_t nowMs, std::vector<Picture>& out) {
    std::size_t n = 0;
    while (!waiting_.empty() && waiting_.front().at + delayMs_ <= nowMs) {
      bytes_ -= waiting_.front().bytes;
      out.push_back(std::move(waiting_.front().picture));
      waiting_.pop_front();
      ++n;
    }
    return n;
  }

  bool empty() const { return waiting_.empty(); }
  std::size_t size() const { return waiting_.size(); }
  std::size_t bytes() const { return bytes_; }
  std::size_t dropped() const { return dropped_; }
  void clear() {
    waiting_.clear();
    bytes_ = 0;
  }

 private:
  struct Item {
    std::int64_t at;
    Picture picture;
    std::size_t bytes;
  };
  std::deque<Item> waiting_;
  std::size_t bytes_ = 0;
  std::size_t maxBytes_;
  std::size_t dropped_ = 0;
  int delayMs_ = 0;
};

}  // namespace backhaul
