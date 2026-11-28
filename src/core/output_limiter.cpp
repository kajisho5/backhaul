#include "core/output_limiter.h"

#include <algorithm>
#include <cmath>

namespace backhaul {

OutputLimiter::OutputLimiter(int sampleRate)
    : ceiling_(std::pow(10.0f, kCeilingDb / 20.0f)),
      release_(1.0f - std::exp(-1000.0f / (kReleaseMs * static_cast<float>(std::max(sampleRate, 1))))) {
  gain_.fill(1.0f);
  for (auto& a : acted_) a.store(false, std::memory_order_relaxed);
}

bool OutputLimiter::takeActed(int channel) {
  if (channel < 0 || channel >= kMaxChannels) return false;
  return acted_[static_cast<std::size_t>(channel)].exchange(false, std::memory_order_relaxed);
}

void OutputLimiter::process(float* out, std::size_t frames, int channels) {
  if (out == nullptr || channels < 1) return;
  const std::size_t ch = static_cast<std::size_t>(channels);
  const bool on = enabled();
  for (std::size_t c = 0; c < ch && c < static_cast<std::size_t>(kMaxChannels); ++c) {
    float g = gain_[c];
    if (!on) {  // switched off: forget, so that switching on again starts from full level
      gain_[c] = 1.0f;
      continue;
    }
    bool acted = false;
    for (std::size_t i = 0; i < frames; ++i) {
      float& v = out[i * ch + c];
      g += (1.0f - g) * release_;
      const float loud = std::fabs(v) * g;
      if (loud > ceiling_) {
        g = ceiling_ / std::fabs(v);
        acted = true;
      }
      v *= g;
      // What the arithmetic leaves over (a hair above the ceiling) is cut, and a broken
      // sample (not a number) is silence rather than a bang.
      v = std::isfinite(v) ? std::clamp(v, -ceiling_, ceiling_) : 0.0f;
    }
    if (!std::isfinite(g)) g = 1.0f;
    gain_[c] = g;
    if (acted) acted_[c].store(true, std::memory_order_relaxed);
  }
}

}  // namespace backhaul
