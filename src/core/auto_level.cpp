#include "core/auto_level.h"

#include <algorithm>
#include <cmath>

namespace backhaul {
namespace {

constexpr float kWindowSeconds = 0.010f;  // the loudness is judged, and the gain aimed, every 10 ms
constexpr float kTinyPower = 1e-20f;      // keeps log10 finite for digital silence and denormals

float toLinear(float db) { return std::pow(10.0f, db / 20.0f); }

}  // namespace

AutoLevel::AutoLevel(int sampleRate) : rate_(std::clamp(sampleRate, 8000, 384000)) {}

void AutoLevel::setTargetDb(float db) {
  if (!std::isfinite(db)) return;
  target_.store(std::clamp(db, kMinTargetDb, kMaxTargetDb), std::memory_order_relaxed);
}

void AutoLevel::reset() {
  gainDb_ = 0.0f;
  wantedDb_ = 0.0f;
  speechPower_ = 0.0f;
  haveSpeech_ = false;
  speaking_ = false;
  windowSum_ = 0.0;
  windowCount_ = 0;
}

void AutoLevel::process(float* const* channels, int channelCount, std::size_t frames) {
  if (channels == nullptr || channelCount < 1 || frames == 0 || channels[0] == nullptr) return;
  const bool on = enabled_.load(std::memory_order_relaxed);
  if (!on && gainDb_ == 0.0f) {  // off and settled: the sound is not touched at all
    windowSum_ = 0.0;
    windowCount_ = 0;
    haveSpeech_ = false;
    speaking_ = false;
    wantedDb_ = 0.0f;
    return;
  }
  const std::size_t window = std::max<std::size_t>(1, static_cast<std::size_t>(kWindowSeconds * static_cast<float>(rate_)));
  std::size_t offset = 0;
  while (offset < frames) {
    const std::size_t n = std::min(frames - offset, window - windowCount_);
    segment(channels, channelCount, offset, n);
    offset += n;
    if (windowCount_ >= window) finishWindow();
  }
}

// n samples that all belong to the same 10 ms window.
void AutoLevel::segment(float* const* channels, int channelCount, std::size_t offset, std::size_t n) {
  const float dt = static_cast<float>(n) / static_cast<float>(rate_);
  const bool on = enabled_.load(std::memory_order_relaxed);

  // Measure the incoming sound before any gain (feed-forward, so the gain cannot chase itself).
  float* const first = channels[0] + offset;
  for (std::size_t i = 0; i < n; ++i) {
    if (!std::isfinite(first[i])) first[i] = 0.0f;
    windowSum_ += static_cast<double>(first[i]) * static_cast<double>(first[i]);
  }
  windowCount_ += n;
  for (int c = 1; c < channelCount; ++c) {
    float* const p = channels[c] + offset;
    for (std::size_t i = 0; i < n; ++i) {
      if (!std::isfinite(p[i])) p[i] = 0.0f;
    }
  }

  const float before = gainDb_;
  if (!on) {
    // Switched off: back to no change, smoothly.
    if (gainDb_ > 0.0f) gainDb_ = std::max(0.0f, gainDb_ - kReleaseDbPerSecond * dt);
    else gainDb_ = std::min(0.0f, gainDb_ + kReleaseDbPerSecond * dt);
  } else if (speaking_) {
    // Only while somebody speaks: in silence and noise the gain stays where it is.
    const float diff = wantedDb_ - gainDb_;
    if (diff > kDeadbandDb) gainDb_ += std::min(diff, kRiseDbPerSecond * dt);
    else if (diff < -kDeadbandDb) gainDb_ -= std::min(-diff, kFallDbPerSecond * dt);
  }
  gainDb_ = std::isfinite(gainDb_) ? std::clamp(gainDb_, kMaxCutDb, kMaxBoostDb) : 0.0f;

  // Glide from the old gain to the new one across the segment (linear in amplitude).
  if (gainDb_ == 0.0f && before == 0.0f) return;
  const float g0 = toLinear(before);
  const float g1 = toLinear(gainDb_);
  for (int c = 0; c < channelCount; ++c) {
    float* const p = channels[c] + offset;
    for (std::size_t i = 0; i < n; ++i) {
      const float t = static_cast<float>(i + 1) / static_cast<float>(n);
      p[i] *= g0 + (g1 - g0) * t;
    }
  }
}

// 10 ms are measured: decide whether it was speech and where the gain should head.
void AutoLevel::finishWindow() {
  const float power = std::max(static_cast<float>(windowSum_ / static_cast<double>(windowCount_)), kTinyPower);
  windowSum_ = 0.0;
  windowCount_ = 0;
  if (!enabled_.load(std::memory_order_relaxed)) {
    haveSpeech_ = false;  // what was learned is stale by the time it is switched on again
    speaking_ = false;
    return;
  }
  speaking_ = 10.0f * std::log10(power) >= kGateDb;
  if (!speaking_) return;  // silence and noise teach nothing
  if (!haveSpeech_) {
    speechPower_ = power;
    haveSpeech_ = true;
  } else {
    // Quicker to notice a louder voice than a quieter one.
    const float alpha = 1.0f - std::exp(-kWindowSeconds / (power > speechPower_ ? kLevelRiseSeconds : kLevelFallSeconds));
    speechPower_ += alpha * (power - speechPower_);
  }
  const float speechDb = 10.0f * std::log10(std::max(speechPower_, kTinyPower));
  wantedDb_ = std::clamp(target_.load(std::memory_order_relaxed) - speechDb, kMaxCutDb, kMaxBoostDb);
}

}  // namespace backhaul
