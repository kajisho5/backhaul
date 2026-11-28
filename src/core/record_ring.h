// The hand-over between the sound's thread and the thread that writes a recording: one
// ring per slot, one writer, one reader, neither waits for the other. The writer side
// never allocates and never blocks; when the reader falls behind, new sound is dropped
// and counted (so the recording shows a gap that is reported, not a silent one).
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace backhaul {

class RecordRing {
 public:
  static constexpr std::size_t kCapacity = std::size_t{1} << 17;  // 131072 samples, 2.7 s at 48 kHz

  RecordRing();

  // Any thread that is not the sound's thread. While off, write() does nothing.
  void setEnabled(bool on) { enabled_.store(on, std::memory_order_release); }
  bool enabled() const { return enabled_.load(std::memory_order_acquire); }

  // Sound's thread. Mono floats, -1..1; they are kept as 16-bit. Does nothing when off.
  void write(const float* samples, std::size_t count);

  // Reading thread. Takes up to `max` samples; returns how many.
  std::size_t read(std::int16_t* out, std::size_t max);
  // Reading thread. Throws away what is waiting (call while off).
  void clear();
  // Reading thread. Samples dropped since the last call.
  std::uint64_t takeDropped() { return dropped_.exchange(0, std::memory_order_relaxed); }

 private:
  std::vector<std::int16_t> data_;
  std::atomic<std::size_t> write_{0}, read_{0};
  std::atomic<std::uint64_t> dropped_{0};
  std::atomic<bool> enabled_{false};
};

}  // namespace backhaul
