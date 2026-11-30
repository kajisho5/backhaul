#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

#include "check.h"
#include "core/colour_adjust.h"
#include "core/yuv.h"

namespace {

using backhaul::ColourAdjust;

// Plain numbers that look like a picture, with no pattern a conversion could hide behind.
std::vector<std::uint8_t> noise(std::size_t count, std::uint32_t seed) {
  std::vector<std::uint8_t> out(count);
  std::uint32_t s = seed;
  for (std::uint8_t& b : out) {
    s = s * 1664525u + 1013904223u;
    b = static_cast<std::uint8_t>(s >> 24);
  }
  return out;
}

void neutralLeavesEverythingAlone() {
  CHECK(backhaul::isNeutral(ColourAdjust{}));
  CHECK(!backhaul::isNeutral(ColourAdjust{2, 100}));
  CHECK(!backhaul::isNeutral(ColourAdjust{0, 98}));
  for (const bool limited : {true, false}) {
    std::uint8_t map[256];
    backhaul::buildLumaMap(ColourAdjust{}, limited, map);
    for (int y = 0; y < 256; ++y) CHECK(map[y] == y);  // even for values outside 16..235
  }
  // The converted picture is the same, byte for byte, with the standard map or with none. Odd sizes.
  const int sizes[][2] = {{1, 1}, {3, 5}, {7, 3}, {17, 9}};
  for (const auto& size : sizes) {
    const int w = size[0], h = size[1];
    const std::size_t luma = static_cast<std::size_t>(w) * h;
    const std::size_t chroma = static_cast<std::size_t>((w + 1) / 2) * ((h + 1) / 2);
    const std::vector<std::uint8_t> y = noise(luma, 1), u = noise(chroma, 2), v = noise(chroma, 3);
    for (const bool limited : {true, false}) {
      std::uint8_t map[256];
      backhaul::buildLumaMap(ColourAdjust{}, limited, map);
      std::vector<std::uint8_t> plain(luma * 4), mapped(luma * 4), nullMap(luma * 4);
      backhaul::i420ToBgra(y.data(), u.data(), v.data(), w, h, limited, plain.data());
      backhaul::i420ToBgra(y.data(), u.data(), v.data(), w, h, limited, mapped.data(), map);
      backhaul::i420ToBgra(y.data(), u.data(), v.data(), w, h, limited, nullMap.data(), nullptr);
      CHECK(plain == mapped);
      CHECK(plain == nullMap);
    }
  }
}

void outOfRangeIsRounded() {
  CHECK(backhaul::clampBrightnessPct(0) == 0);
  CHECK(backhaul::clampBrightnessPct(7.4) == 7);
  CHECK(backhaul::clampBrightnessPct(7.6) == 8);
  CHECK(backhaul::clampBrightnessPct(21) == 20);
  CHECK(backhaul::clampBrightnessPct(-21) == -20);
  CHECK(backhaul::clampBrightnessPct(1e30) == 20);
  CHECK(backhaul::clampBrightnessPct(-1e30) == -20);
  CHECK(backhaul::clampContrastPct(100) == 100);
  CHECK(backhaul::clampContrastPct(79) == 80);
  CHECK(backhaul::clampContrastPct(121) == 120);
  CHECK(backhaul::clampContrastPct(0) == 80);
  CHECK(backhaul::clampContrastPct(1e30) == 120);
  const ColourAdjust a = backhaul::makeColourAdjust(500, -500);
  CHECK(a.brightnessPct == 20 && a.contrastPct == 80);

  // A map built from values outside the range behaves as the edge of the range.
  std::uint8_t edge[256], wild[256];
  backhaul::buildLumaMap(ColourAdjust{20, 120}, true, edge);
  backhaul::buildLumaMap(ColourAdjust{9999, 9999}, true, wild);
  for (int y = 0; y < 256; ++y) CHECK(edge[y] == wild[y]);
  backhaul::buildLumaMap(ColourAdjust{-20, 80}, false, edge);
  backhaul::buildLumaMap(ColourAdjust{-9999, -9999}, false, wild);
  for (int y = 0; y < 256; ++y) CHECK(edge[y] == wild[y]);
}

void notANumberAndExtremes() {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  const double inf = std::numeric_limits<double>::infinity();
  CHECK(backhaul::clampBrightnessPct(nan) == 0);
  CHECK(backhaul::clampBrightnessPct(inf) == 0);
  CHECK(backhaul::clampBrightnessPct(-inf) == 0);
  CHECK(backhaul::clampContrastPct(nan) == 100);
  CHECK(backhaul::clampContrastPct(inf) == 100);
  CHECK(backhaul::isNeutral(backhaul::makeColourAdjust(nan, nan)));
  std::uint8_t map[256];
  backhaul::buildLumaMap(backhaul::makeColourAdjust(nan, inf), true, map);
  for (int y = 0; y < 256; ++y) CHECK(map[y] == y);
  // No map pointer: nothing to write, nothing happens.
  backhaul::buildLumaMap(ColourAdjust{10, 110}, true, nullptr);
  // Extreme integers go through the same clamp.
  const ColourAdjust big{std::numeric_limits<int>::max(), std::numeric_limits<int>::min()};
  backhaul::buildLumaMap(big, true, map);
  for (int y = 0; y < 256; ++y) CHECK(map[y] >= 16 && map[y] <= 235);
}

void videoLevelsStayInside() {
  // Every allowed pair (but the standard one), in both ranges: nothing leaves 16..235 (or 0..255), the map never
  // reverses the order of two brightnesses, and the ends of the range hold or move inward only
  // as far as the setting asks.
  for (int b = backhaul::kMinBrightnessPct; b <= backhaul::kMaxBrightnessPct; ++b) {
    for (int c = backhaul::kMinContrastPct; c <= backhaul::kMaxContrastPct; ++c) {
      for (const bool limited : {true, false}) {
        std::uint8_t map[256];
        backhaul::buildLumaMap(ColourAdjust{b, c}, limited, map);
        const int lo = limited ? 16 : 0, hi = limited ? 235 : 255;
        const bool standard = b == 0 && c == 100;  // the identity, which callers skip, so input is left as it came
        for (int y = 0; y < 256; ++y) {
          if (!standard) CHECK(map[y] >= lo && map[y] <= hi);
          if (y > 0) CHECK(map[y] >= map[y - 1]);
        }
      }
    }
  }
  // Contrast alone keeps the middle where it is and the ends inside; brightness alone moves it.
  std::uint8_t map[256];
  backhaul::buildLumaMap(ColourAdjust{0, 120}, true, map);
  CHECK(map[16] == 16 && map[235] == 235);                // the ends cannot go further out
  CHECK(map[126] >= 125 && map[126] <= 126);              // the middle stays
  CHECK(map[80] < 80 && map[180] > 180);                  // dark gets darker, light lighter
  backhaul::buildLumaMap(ColourAdjust{0, 80}, true, map);
  CHECK(map[16] > 16 && map[235] < 235);                  // flatter: the ends move in
  CHECK(map[80] > 80 && map[180] < 180);
  backhaul::buildLumaMap(ColourAdjust{20, 100}, true, map);
  CHECK(map[126] > 126 && map[235] == 235 && map[16] > 16);
  backhaul::buildLumaMap(ColourAdjust{-20, 100}, true, map);
  CHECK(map[126] < 126 && map[16] == 16 && map[235] < 235);
  // Input below black or above white counts as black or white.
  backhaul::buildLumaMap(ColourAdjust{0, 120}, true, map);
  CHECK(map[0] == 16 && map[15] == 16 && map[236] == 235 && map[255] == 235);
}

void pictureOfOddSize() {
  // 3x5 with a limited-range grey ramp: every output pixel is grey (colour untouched) and the
  // result is brighter with +brightness, on a size whose chroma rounds up.
  const int w = 3, h = 5;
  std::vector<std::uint8_t> y(w * h), u(2 * 3, 128), v(2 * 3, 128);
  for (int i = 0; i < w * h; ++i) y[static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(40 + i * 12);
  std::uint8_t map[256];
  backhaul::buildLumaMap(ColourAdjust{10, 100}, true, map);
  std::vector<std::uint8_t> plain(w * h * 4), bright(w * h * 4);
  backhaul::i420ToBgra(y.data(), u.data(), v.data(), w, h, true, plain.data());
  backhaul::i420ToBgra(y.data(), u.data(), v.data(), w, h, true, bright.data(), map);
  for (int i = 0; i < w * h; ++i) {
    const std::uint8_t* p = &plain[static_cast<std::size_t>(i) * 4];
    const std::uint8_t* q = &bright[static_cast<std::size_t>(i) * 4];
    CHECK(q[0] == q[1] && q[1] == q[2] && q[3] == 255);
    CHECK(q[0] >= p[0]);
  }
  CHECK(bright[0] > plain[0]);
}

}  // namespace

void testColourAdjust() {
  neutralLeavesEverythingAlone();
  outOfRangeIsRounded();
  notANumberAndExtremes();
  videoLevelsStayInside();
  pictureOfOddSize();
}
