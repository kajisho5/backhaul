#include "core/look.h"

#include <algorithm>
#include <cmath>

namespace backhaul {

double textScale(TextSize size) {
  switch (size) {
    case TextSize::Large: return 1.25;
    case TextSize::ExtraLarge: return 1.5;
    case TextSize::Standard: break;
  }
  return 1.0;
}

int scaledPixels(int base, TextSize size) {
  const long scaled = std::lround(static_cast<double>(base) * textScale(size));
  return static_cast<int>(std::max(1L, scaled));
}

const char* textSizeKey(TextSize size) {
  switch (size) {
    case TextSize::Large: return "large";
    case TextSize::ExtraLarge: return "xlarge";
    case TextSize::Standard: break;
  }
  return "standard";
}

bool parseTextSize(std::string_view key, TextSize* out) {
  for (const TextSize size : {TextSize::Standard, TextSize::Large, TextSize::ExtraLarge}) {
    if (key == textSizeKey(size)) {
      *out = size;
      return true;
    }
  }
  return false;
}

int pressHeight(int base, bool touch) { return touch ? std::max(base, kTouchMinPixels) : base; }

namespace {
double channel(unsigned value) {
  const double c = static_cast<double>(value & 0xFFu) / 255.0;
  return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}
double luminance(unsigned rgb) {
  return 0.2126 * channel(rgb >> 16) + 0.7152 * channel(rgb >> 8) + 0.0722 * channel(rgb);
}
}  // namespace

double contrastRatio(unsigned rgbA, unsigned rgbB) {
  const double a = luminance(rgbA);
  const double b = luminance(rgbB);
  return (std::max(a, b) + 0.05) / (std::min(a, b) + 0.05);
}

}  // namespace backhaul
