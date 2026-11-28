// Protects what goes out: no output channel goes above the ceiling, however loud the slots
// add up (two people at once, a gain set high, a shout). Instant on, gentle back: a sample
// that would go over is turned down at once, and the level comes back over a moment.
// Nothing is held back in time (no look-ahead), so it adds no delay.
// setEnabled() and takeActed() from one thread, process() on the sound device's thread.
#pragma once

#include <array>
#include <atomic>
#include <cstddef>

namespace backhaul {

class OutputLimiter {
 public:
  static constexpr int kMaxChannels = 32;
  static constexpr float kCeilingDb = -1.0f;   // the loudest a sample may be (peak, dBFS)
  static constexpr float kReleaseMs = 150.0f;  // how long the level takes to come back (most of the way)

  explicit OutputLimiter(int sampleRate = 48000);

  void setEnabled(bool on) { enabled_.store(on, std::memory_order_relaxed); }
  bool enabled() const { return enabled_.load(std::memory_order_relaxed); }
  // True when the channel was turned down since the last call (for a sign on the meter).
  bool takeActed(int channel);

  // Device thread: `frames * channels` interleaved samples, changed in place.
  void process(float* out, std::size_t frames, int channels);

 private:
  std::atomic<bool> enabled_{true};
  std::array<std::atomic<bool>, kMaxChannels> acted_{};
  // Device thread only.
  std::array<float, kMaxChannels> gain_{};
  float ceiling_;
  float release_;  // per sample: how much of the way back to full level
};

}  // namespace backhaul
