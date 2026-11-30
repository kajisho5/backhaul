#include "core/resampler.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace backhaul {
namespace {

constexpr double kPi = 3.14159265358979323846;

// Zeroth-order modified Bessel function of the first kind (for the Kaiser window).
double besselI0(double x) {
  double sum = 1.0, term = 1.0;
  for (int k = 1; k < 50; ++k) {
    term *= (x / (2.0 * k)) * (x / (2.0 * k));
    sum += term;
    if (term < 1e-12 * sum) break;
  }
  return sum;
}

}  // namespace

Resampler::Resampler(int up, int down, int tapsPerPhase) : up_(up), down_(down), taps_(tapsPerPhase) {
  if (up < 1 || down < 1 || tapsPerPhase < 2) throw std::invalid_argument("Resampler: bad ratio or taps");

  const int n = up_ * taps_;
  h_.resize(static_cast<std::size_t>(n));
  // Cut-off just below the lower of the two Nyquist limits, in cycles per upsampled sample.
  const double cutoff = 0.5 / std::max(up_, down_) * 0.92;
  const double beta = 9.0;
  const double centre = (n - 1) / 2.0;
  const double i0Beta = besselI0(beta);
  for (int i = 0; i < n; ++i) {
    const double t = i - centre;
    const double sinc = (t == 0.0) ? 2.0 * cutoff : std::sin(2.0 * kPi * cutoff * t) / (kPi * t);
    const double r = t / centre;
    const double window = besselI0(beta * std::sqrt(std::max(0.0, 1.0 - r * r))) / i0Beta;
    h_[static_cast<std::size_t>(i)] = static_cast<float>(up_ * sinc * window);
  }
  hist_.assign(static_cast<std::size_t>(taps_ - 1), 0.0f);
}

void Resampler::reset() {
  std::fill(hist_.begin(), hist_.end(), 0.0f);
  inCount_ = 0;
  nextUp_ = 0;
}

double Resampler::delayInOutputSamples() const { return (up_ * taps_ - 1) / 2.0 / down_; }

std::size_t Resampler::outputsFor(std::size_t frames) const {
  const std::uint64_t end = (inCount_ + frames) * static_cast<std::uint64_t>(up_);
  if (end <= nextUp_) return 0;
  const auto down = static_cast<std::uint64_t>(down_);
  return static_cast<std::size_t>((end - nextUp_ + down - 1) / down);
}

std::size_t Resampler::inputsFor(std::size_t outputs) const {
  if (outputs == 0) return 0;
  // The last of them sits at nextUp_ + (outputs - 1) * down; it comes out once the input
  // count passes its position divided by up.
  const std::uint64_t last = nextUp_ + (static_cast<std::uint64_t>(outputs) - 1) * static_cast<std::uint64_t>(down_);
  const std::uint64_t needed = last / static_cast<std::uint64_t>(up_) + 1;
  return needed > inCount_ ? static_cast<std::size_t>(needed - inCount_) : 0;
}

bool Resampler::quiet() const {
  for (const float v : hist_) {
    if (v != 0.0f) return false;
  }
  return true;
}

void Resampler::process(const float* in, std::size_t frames, std::vector<float>& out) {
  const std::size_t at = out.size();
  out.resize(at + outputsFor(frames));
  run(in, frames, out.data() + at);
}

std::size_t Resampler::process(const float* in, std::size_t frames, float* out) { return run(in, frames, out); }

std::size_t Resampler::processSilence(std::size_t frames, float* out) {
  if (!quiet()) return run(nullptr, frames, out);
  // Every sample the filter would add up is zero: the outputs are zeros, and so stays the history.
  const std::size_t n = outputsFor(frames);
  std::fill(out, out + n, 0.0f);
  inCount_ += frames;
  nextUp_ += static_cast<std::uint64_t>(n) * static_cast<std::uint64_t>(down_);
  return n;
}

std::size_t Resampler::run(const float* in, std::size_t frames, float* out) {
  const auto up = static_cast<std::uint64_t>(up_);
  const auto down = static_cast<std::uint64_t>(down_);
  const auto taps = static_cast<std::uint64_t>(taps_);
  const std::uint64_t blockStart = inCount_;
  const std::uint64_t end = inCount_ + frames;
  const std::size_t histSize = hist_.size();

  // Output sample at upsampled index k uses inputs base, base-1, ... base-(taps-1), base = k / up.
  // The next output never needs anything older than the history (see the end of this function).
  std::size_t n = 0;
  while (nextUp_ / up < end) {
    const std::uint64_t base = nextUp_ / up;
    const std::uint64_t phase = nextUp_ % up;
    double acc = 0.0;
    for (std::uint64_t t = 0; t < taps; ++t) {
      if (t > base) break;  // before the start of the stream: silence
      const std::uint64_t idx = base - t;
      float x = 0.0f;
      if (idx >= blockStart) {
        if (in != nullptr) x = in[static_cast<std::size_t>(idx - blockStart)];
      } else {
        x = hist_[histSize - static_cast<std::size_t>(blockStart - idx)];
      }
      acc += static_cast<double>(h_[static_cast<std::size_t>(phase + t * up)]) * static_cast<double>(x);
    }
    out[n++] = static_cast<float>(acc);
    nextUp_ += down;
  }
  inCount_ = end;

  // Keep the last taps - 1 inputs: the next output's base is at least the input count, so
  // it reaches back no further than that.
  if (frames >= histSize) {
    for (std::size_t i = 0; i < histSize; ++i) hist_[i] = in != nullptr ? in[frames - histSize + i] : 0.0f;
  } else {
    std::copy(hist_.begin() + static_cast<std::ptrdiff_t>(frames), hist_.end(), hist_.begin());
    for (std::size_t i = 0; i < frames; ++i) hist_[histSize - frames + i] = in != nullptr ? in[i] : 0.0f;
  }
  return n;
}

}  // namespace backhaul
