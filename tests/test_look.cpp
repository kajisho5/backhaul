#include "check.h"
#include <cmath>

#include "core/look.h"

using namespace backhaul;

void testLook() {
  // Three sizes, each a clear step up from the one before.
  CHECK(textScale(TextSize::Standard) == 1.0);
  CHECK(textScale(TextSize::Large) == 1.25);
  CHECK(textScale(TextSize::ExtraLarge) == 1.5);
  CHECK(scaledPixels(12, TextSize::Standard) == 12);
  CHECK(scaledPixels(12, TextSize::Large) == 15);
  CHECK(scaledPixels(12, TextSize::ExtraLarge) == 18);
  CHECK(scaledPixels(13, TextSize::Large) == 16);   // 16.25 rounds down
  CHECK(scaledPixels(11, TextSize::Large) == 14);   // 13.75 rounds up
  CHECK(scaledPixels(1, TextSize::Standard) == 1);
  CHECK(scaledPixels(0, TextSize::ExtraLarge) == 1);  // never vanishes

  // The words in the settings file round-trip, and anything else is refused.
  for (const TextSize size : {TextSize::Standard, TextSize::Large, TextSize::ExtraLarge}) {
    TextSize back = TextSize::Standard;
    CHECK(parseTextSize(textSizeKey(size), &back) && back == size);
  }
  TextSize kept = TextSize::Large;
  CHECK(!parseTextSize("huge", &kept) && kept == TextSize::Large);
  CHECK(!parseTextSize("", &kept) && !parseTextSize("Large", &kept) && kept == TextSize::Large);

  // Big buttons: small things grow to the minimum, big things stay as they are.
  CHECK(pressHeight(30, false) == 30);
  CHECK(pressHeight(30, true) == kTouchMinPixels);
  CHECK(pressHeight(kTouchMinPixels, true) == kTouchMinPixels);
  CHECK(pressHeight(64, true) == 64);
  CHECK(pressHeight(64, false) == 64);

  // The number over an output goes away by itself, and soon.
  CHECK(kTagFlashMs >= 2000 && kTagFlashMs <= 10000);

  // Contrast ratios: the two ends of the scale, and a middle one worked out by hand.
  CHECK(std::abs(contrastRatio(0x000000, 0xFFFFFF) - 21.0) < 1e-9);
  CHECK(std::abs(contrastRatio(0xFFFFFF, 0xFFFFFF) - 1.0) < 1e-9);
  CHECK(std::abs(contrastRatio(0x777777, 0xFFFFFF) - 4.478) < 0.01);
  CHECK(contrastRatio(0x123456, 0xABCDEF) == contrastRatio(0xABCDEF, 0x123456));
}
