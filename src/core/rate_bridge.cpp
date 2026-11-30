#include "core/rate_bridge.h"

#include <cmath>
#include <cstdio>
#include <numeric>
#include <stdexcept>

namespace backhaul {
namespace {

void checkArguments(int deviceRate, int channels, std::size_t maxFrames) {
  if (!rateSupported(deviceRate)) throw std::invalid_argument("RateBridge: unsupported device rate");
  if (channels < 1 || maxFrames < 1) throw std::invalid_argument("RateBridge: bad channels or block size");
}

}  // namespace

int deviceRateHz(double hz) {
  if (!(hz > 0.0) || hz > 10'000'000.0) return 0;  // also false for NaN
  return static_cast<int>(std::lround(hz));
}

bool rateSupported(int hz) { return hz == 44100 || hz == 48000 || hz == 88200 || hz == 96000; }

std::string rateLabel(int hz) {
  if (hz <= 0) return {};
  const int whole = hz / 1000, part = hz % 1000;
  if (part == 0) return std::to_string(whole) + "kHz";
  char digits[4];
  std::snprintf(digits, sizeof digits, "%03d", part);
  std::string fraction(digits);
  while (!fraction.empty() && fraction.back() == '0') fraction.pop_back();
  return std::to_string(whole) + "." + fraction + "kHz";
}

// ---- playing side ----

RateBridgeOut::RateBridgeOut(int deviceRate, int channels, std::size_t maxFrames)
    : deviceRate_(deviceRate), channels_(channels), maxFrames_(maxFrames) {
  checkArguments(deviceRate, channels, maxFrames);
  if (!converts()) return;
  const int g = std::gcd(deviceRate, kInternalRate);
  const int up = deviceRate / g, down = kInternalRate / g;
  const auto u = static_cast<std::size_t>(up), d = static_cast<std::size_t>(down);
  // For T outputs the converter never needs more than T * down / up + 1 inputs; one more
  // to be safe. The outputs of that many inputs, and what is left over after a block.
  maxIn_ = maxFrames * d / u + 2;
  maxOut_ = (maxIn_ * u + d - 1) / d + 1;
  carryCap_ = u / d + 1;
  const std::size_t ch = static_cast<std::size_t>(channels);
  resamplers_.reserve(ch);
  for (std::size_t c = 0; c < ch; ++c) resamplers_.emplace_back(up, down);
  mix_.assign(maxIn_ * ch, 0.0f);
  one_.assign(maxIn_, 0.0f);
  converted_.assign(maxOut_, 0.0f);
  carry_.assign(carryCap_ * ch, 0.0f);
}

double RateBridgeOut::delayMs() const {
  if (!converts()) return 0.0;
  return resamplers_.front().delayInOutputSamples() * 1000.0 / deviceRate_;
}

std::size_t RateBridgeOut::mixerFramesFor(std::size_t frames) const {
  if (!converts()) return frames;
  if (carried_ >= frames) return 0;
  return resamplers_.front().inputsFor(frames - carried_);
}

void RateBridgeOut::convert(std::size_t mixed, float* out, std::size_t frames) {
  const std::size_t ch = static_cast<std::size_t>(channels_);
  const std::size_t produced = mixed > 0 ? resamplers_.front().outputsFor(mixed) : 0;
  const std::size_t total = carried_ + produced;  // at least `frames`, by mixerFramesFor()
  for (std::size_t c = 0; c < ch; ++c) {
    Resampler& r = resamplers_[c];
    if (mixed > 0) {
      bool silent = true;
      for (std::size_t i = 0; i < mixed; ++i) {
        const float v = mix_[i * ch + c];
        one_[i] = v;
        silent = silent && v == 0.0f;
      }
      if (silent) {
        r.processSilence(mixed, converted_.data());
      } else {
        r.process(one_.data(), mixed, converted_.data());
      }
    }
    float* carry = carry_.data() + c * carryCap_;
    for (std::size_t i = 0; i < frames; ++i) out[i * ch + c] = i < carried_ ? carry[i] : converted_[i - carried_];
    for (std::size_t j = 0; j + frames < total; ++j) {
      const std::size_t at = frames + j;
      carry[j] = at < carried_ ? carry[at] : converted_[at - carried_];
    }
  }
  carried_ = total - frames;
}

// ---- recording side ----

RateBridgeIn::RateBridgeIn(int deviceRate, int channels, std::size_t maxFrames)
    : deviceRate_(deviceRate), channels_(channels), maxFrames_(maxFrames) {
  checkArguments(deviceRate, channels, maxFrames);
  maxOut_ = maxFrames;
  if (!converts()) return;
  const int g = std::gcd(deviceRate, kInternalRate);
  const int up = kInternalRate / g, down = deviceRate / g;
  maxOut_ = (maxFrames * static_cast<std::size_t>(up) + static_cast<std::size_t>(down) - 1) / static_cast<std::size_t>(down) + 1;
  pair_.reserve(2);
  pair_.emplace_back(up, down);
  pair_.emplace_back(up, down);
  one_.assign(maxFrames, 0.0f);
  converted_.assign(maxOut_, 0.0f);
}

double RateBridgeIn::delayMs() const {
  if (!converts()) return 0.0;
  return pair_.front().delayInOutputSamples() * 1000.0 / kInternalRate;
}

std::size_t RateBridgeIn::convert(const float* in, std::size_t frames, int first, float* out) {
  if (in == nullptr || out == nullptr || first < 0 || first >= channels_ || frames == 0) return 0;
  frames = std::min(frames, maxFrames_);
  const std::size_t ch = static_cast<std::size_t>(channels_);
  const int sides = first + 1 < channels_ ? 2 : 1;
  if (!converts()) {
    std::fill(out, out + frames * ch, 0.0f);
    for (int side = 0; side < sides; ++side) {
      const std::size_t c = static_cast<std::size_t>(first + side);
      for (std::size_t i = 0; i < frames; ++i) out[i * ch + c] = in[i * ch + c];
    }
    return frames;
  }
  if (first != first_) {  // another pair: what the filters hold belongs to other channels
    for (Resampler& r : pair_) r.reset();
    first_ = first;
  }
  const std::size_t n = pair_.front().outputsFor(frames);
  std::fill(out, out + n * ch, 0.0f);
  for (int side = 0; side < sides; ++side) {
    const std::size_t c = static_cast<std::size_t>(first + side);
    for (std::size_t i = 0; i < frames; ++i) one_[i] = in[i * ch + c];
    pair_[static_cast<std::size_t>(side)].process(one_.data(), frames, converted_.data());
    for (std::size_t i = 0; i < n; ++i) out[i * ch + c] = converted_[i];
  }
  return n;
}

}  // namespace backhaul
