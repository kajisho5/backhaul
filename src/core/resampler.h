// Streaming sample-rate converter by a fixed ratio up/down (for example 3/2 turns
// Zoom's 32 kHz audio into 48 kHz, 147/160 turns 48 kHz into 44.1 kHz). Polyphase
// windowed-sinc filter.
//
// All memory is taken when it is made: process() with a plain output pointer never
// allocates, so it may run on a sound device's thread.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace backhaul {

class Resampler {
 public:
  // up and down must be >= 1. tapsPerPhase sets quality (and delay); 32 is plenty for speech.
  Resampler(int up, int down, int tapsPerPhase = 32);

  // How many samples the next process() of `frames` input samples writes.
  std::size_t outputsFor(std::size_t frames) const;
  // The fewest input samples after which at least `outputs` more samples have come out.
  std::size_t inputsFor(std::size_t outputs) const;

  // Writes exactly outputsFor(frames) samples to `out` and returns that number. Feeding
  // the same audio in different chunk sizes produces exactly the same output.
  std::size_t process(const float* in, std::size_t frames, float* out);
  // The same, appended to a vector (which may grow: not for a sound device's thread).
  void process(const float* in, std::size_t frames, std::vector<float>& out);
  // The same as process() with `frames` zeros. When only silence is left inside (quiet()),
  // it writes zeros without any filtering work; the result is the same either way.
  std::size_t processSilence(std::size_t frames, float* out);
  // True while every input sample the filter still looks back on is zero, so that
  // silence in gives silence out.
  bool quiet() const;

  void reset();

  // Delay through the converter, measured in output samples.
  double delayInOutputSamples() const;

  int up() const { return up_; }
  int down() const { return down_; }

 private:
  std::size_t run(const float* in, std::size_t frames, float* out);  // in == nullptr: zeros

  int up_, down_, taps_;
  std::vector<float> h_;         // prototype filter, length up_ * taps_
  std::vector<float> hist_;      // the last taps_ - 1 input samples, oldest first
  std::uint64_t inCount_ = 0;    // absolute input samples received so far
  std::uint64_t nextUp_ = 0;     // absolute index, at the upsampled rate, of the next output
};

}  // namespace backhaul
