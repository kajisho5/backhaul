// Slowly brings the sound of one slot to a target level while the show runs, so that a
// quiet speaker and a loud one end up about equally loud without anybody touching a fader.
// It measures the short-term loudness (RMS) of speech, never of silence, and moves the gain
// a little at a time: up slowly, down faster, always smoothly (no steps, no clicks).
// Silence and room noise are not lifted: below the gate the gain stays where it is.
// It is independent of the manual level and of OutputLimiter (which protects the output and
// is not changed by this). Off unless switched on.
// setEnabled() and setTargetDb() from any thread; process() and reset() on one sound thread.
#pragma once

#include <atomic>
#include <cstddef>

#include "core/audio_effect.h"

namespace backhaul {

class AutoLevel : public AudioEffect {
 public:
  static constexpr float kMinTargetDb = -30.0f;    // RMS level to aim for, dBFS
  static constexpr float kMaxTargetDb = -10.0f;
  static constexpr float kDefaultTargetDb = -20.0f;
  static constexpr float kMaxBoostDb = 12.0f;      // never lifts more than this
  static constexpr float kMaxCutDb = -24.0f;       // never turns down more than this
  static constexpr float kGateDb = -45.0f;         // quieter than this (RMS) is silence: nothing changes
  static constexpr float kDeadbandDb = 1.0f;       // a gain this close to the wanted one is left alone
  static constexpr float kRiseDbPerSecond = 2.0f;  // lifting a quiet speaker
  static constexpr float kFallDbPerSecond = 8.0f;  // turning down a loud one
  static constexpr float kReleaseDbPerSecond = 12.0f;  // going back to no change after switching off
  static constexpr float kLevelRiseSeconds = 0.1f;  // how long the loudness of speech is averaged over,
  static constexpr float kLevelFallSeconds = 0.8f;  // when it gets louder / when it gets quieter

  explicit AutoLevel(int sampleRate = 48000);

  void setEnabled(bool on) { enabled_.store(on, std::memory_order_relaxed); }
  bool enabled() const { return enabled_.load(std::memory_order_relaxed); }
  // Clamped to kMinTargetDb..kMaxTargetDb; anything that is not a number is ignored.
  void setTargetDb(float db);
  float targetDb() const { return target_.load(std::memory_order_relaxed); }

  // Sound thread. One channel is measured (the first); every channel gets the same gain.
  // A sample that is not a number becomes silence.
  void process(float* const* channels, int channelCount, std::size_t frames) override;
  int latencySamples() const override { return 0; }

  // Sound thread: forget what was learned (somebody else is speaking now). Back to no change.
  void reset();
  // The gain applied at the end of the last call, in dB (0 = untouched). For tests and a meter.
  float currentGainDb() const { return gainDb_; }

 private:
  void segment(float* const* channels, int channelCount, std::size_t offset, std::size_t n);
  void finishWindow();

  std::atomic<bool> enabled_{false};
  std::atomic<float> target_{kDefaultTargetDb};
  int rate_;
  // Sound thread only.
  float gainDb_ = 0.0f;       // what is applied right now
  float wantedDb_ = 0.0f;     // where the gain is heading
  float speechPower_ = 0.0f;  // mean square of the speech heard so far (moving average)
  bool haveSpeech_ = false;
  bool speaking_ = false;     // the last 10 ms were speech (not silence or noise)
  double windowSum_ = 0.0;    // the 10 ms being measured; it runs on from one call to the next,
  std::size_t windowCount_ = 0;  // so the size of the device's blocks makes no difference
};

}  // namespace backhaul
