#include "core/colour_adjust.h"

#include <algorithm>
#include <cmath>

namespace backhaul {
namespace {

int clampPct(double value, int lo, int hi, int fallback) {
  if (!std::isfinite(value)) return fallback;
  const double rounded = std::round(value);
  if (rounded <= lo) return lo;
  if (rounded >= hi) return hi;
  return static_cast<int>(rounded);
}

}  // namespace

bool isNeutral(const ColourAdjust& adjust) {
  return adjust.brightnessPct == 0 && adjust.contrastPct == kDefaultContrastPct;
}

int clampBrightnessPct(double value) { return clampPct(value, kMinBrightnessPct, kMaxBrightnessPct, 0); }

int clampContrastPct(double value) { return clampPct(value, kMinContrastPct, kMaxContrastPct, kDefaultContrastPct); }

ColourAdjust makeColourAdjust(double brightnessPct, double contrastPct) {
  ColourAdjust a;
  a.brightnessPct = clampBrightnessPct(brightnessPct);
  a.contrastPct = clampContrastPct(contrastPct);
  return a;
}

void buildLumaMap(const ColourAdjust& adjust, bool limitedRange, std::uint8_t* map) {
  if (map == nullptr) return;
  const ColourAdjust a = makeColourAdjust(adjust.brightnessPct, adjust.contrastPct);
  if (isNeutral(a)) {
    for (int y = 0; y < 256; ++y) map[y] = static_cast<std::uint8_t>(y);
    return;
  }
  const int lo = limitedRange ? 16 : 0;
  const int hi = limitedRange ? 235 : 255;
  const double span = hi - lo;
  const double contrast = a.contrastPct / 100.0;
  const double brightness = a.brightnessPct / 100.0;
  for (int y = 0; y < 256; ++y) {
    const double t = std::clamp((y - lo) / span, 0.0, 1.0);
    const double adjusted = std::clamp((t - 0.5) * contrast + 0.5 + brightness, 0.0, 1.0);
    const int out = lo + static_cast<int>(std::lround(adjusted * span));
    map[y] = static_cast<std::uint8_t>(std::clamp(out, lo, hi));
  }
}

}  // namespace backhaul
