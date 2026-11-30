// Between the application's 48 kHz and a sound device that runs at another rate.
//
// Everything inside the application stays at 48 kHz (the meeting, plugins, recording,
// delays, the protection of the outputs). A device that runs at 44.1, 88.2 or 96 kHz is
// met here, at the one place where sound goes in and out of it. The device's rate is
// never changed by the application: it is what the desk or the house clock says.
//
// Both directions run on the device's thread and never allocate: all memory is taken
// when a bridge is made. At 48 kHz they pass the sound through untouched.
#pragma once

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include "core/resampler.h"

namespace backhaul {

inline constexpr int kInternalRate = 48000;

// A rate a device reports (ASIO gives it as a double) rounded to whole Hz; 0 for none
// (zero, negative, not a number, or absurdly high).
int deviceRateHz(double hz);
// Whether the application can work with a device at this rate: 44.1, 48, 88.2 or 96 kHz.
bool rateSupported(int hz);
// For the screen: "44.1kHz", "48kHz", "96kHz", "176.4kHz", "47.952kHz". "" for 0 or less.
std::string rateLabel(int hz);

// The playing side: takes 48 kHz sound and gives it at the device's rate.
class RateBridgeOut {
 public:
  // `deviceRate` must be supported, `channels` at least 1, `maxFrames` the largest block the
  // device asks for at once (at least 1). Throws std::invalid_argument otherwise.
  RateBridgeOut(int deviceRate, int channels, std::size_t maxFrames);

  int deviceRate() const { return deviceRate_; }
  int channels() const { return channels_; }
  bool converts() const { return deviceRate_ != kInternalRate; }
  // Delay of the conversion, in milliseconds (0 when passing through).
  double delayMs() const;

  // Device thread. Writes frames * channels() interleaved samples at the device's rate.
  // `render(float* interleaved, std::size_t frames)` is asked for exactly the 48 kHz sound
  // that is needed, with channels() channels (at 48 kHz it writes straight into `out`).
  // What one call turns out beyond `frames` is kept for the next. A channel that is silent,
  // with nothing left ringing in its filter, is not filtered at all (the result is the same).
  template <class Render>
  void fill(float* out, std::size_t frames, Render&& render) {
    const std::size_t ch = static_cast<std::size_t>(channels_);
    while (frames > 0) {
      const std::size_t n = std::min(frames, maxFrames_);
      if (!converts()) {
        render(out, n);
      } else {
        const std::size_t need = mixerFramesFor(n);
        if (need > 0) render(mix_.data(), need);
        convert(need, out, n);
      }
      out += n * ch;
      frames -= n;
    }
  }

  // 48 kHz frames the next fill() of `frames` (at most maxFrames) asks render() for. For tests.
  std::size_t mixerFramesFor(std::size_t frames) const;

 private:
  void convert(std::size_t mixed, float* out, std::size_t frames);

  int deviceRate_;
  int channels_;
  std::size_t maxFrames_;
  std::size_t maxIn_ = 0, maxOut_ = 0, carryCap_ = 0;
  std::vector<Resampler> resamplers_;  // one per channel, always fed alike
  std::vector<float> mix_;             // 48 kHz, interleaved, maxIn_ frames
  std::vector<float> one_;             // one channel of mix_
  std::vector<float> converted_;       // one channel at the device's rate
  std::vector<float> carry_;           // per channel, carryCap_ samples each
  std::size_t carried_ = 0;            // samples waiting in carry_, the same for every channel
};

// The recording side: takes one pair of channels at the device's rate and gives it at 48 kHz.
class RateBridgeIn {
 public:
  // The same rules as RateBridgeOut.
  RateBridgeIn(int deviceRate, int channels, std::size_t maxFrames);

  int deviceRate() const { return deviceRate_; }
  int channels() const { return channels_; }
  bool converts() const { return deviceRate_ != kInternalRate; }
  double delayMs() const;
  // The most 48 kHz frames one convert() writes.
  std::size_t maxOutputFrames() const { return maxOut_; }

  // Device thread. `in` has frames (at most maxFrames) * channels() interleaved samples.
  // Converts the channel `first` and, when there is one, the channel after it; writes the
  // result to `out` (maxOutputFrames() * channels() samples of room) with all the other
  // channels silent, so that it reads like the device's own block. Returns the 48 kHz
  // frames written. When `first` differs from the call before, the conversion starts
  // afresh; when it is not a channel of the device nothing is written and 0 returned.
  std::size_t convert(const float* in, std::size_t frames, int first, float* out);

 private:
  int deviceRate_;
  int channels_;
  std::size_t maxFrames_;
  std::size_t maxOut_ = 0;
  int first_ = -1;
  std::vector<Resampler> pair_;  // left, right
  std::vector<float> one_;
  std::vector<float> converted_;
};

}  // namespace backhaul
