// How the screen looks to the person using it: the size of the text, how big the things
// to press are, and whether the colours are the high-contrast ones. Plain numbers only,
// so that the rules can be tested without a screen.
#pragma once

#include <string_view>

namespace backhaul {

// The three sizes of text on the operator screen. Output pictures (what goes to the
// monitors) are never affected.
enum class TextSize { Standard, Large, ExtraLarge };

// 1.0, 1.25 or 1.5.
double textScale(TextSize size);
// A size in pixels at that text size, rounded to whole pixels. Never below 1.
int scaledPixels(int base, TextSize size);

// The word kept in the settings file: "standard", "large" or "xlarge".
const char* textSizeKey(TextSize size);
// False (and `out` untouched) for any other word.
bool parseTextSize(std::string_view key, TextSize* out);

// The smallest height, in pixels, of something to press when the big-buttons display is on.
inline constexpr int kTouchMinPixels = 48;
// The height of something to press: `base` as it is, or at least kTouchMinPixels with the
// big-buttons display on.
int pressHeight(int base, bool touch);

// How long the number and name shown over an output stay (milliseconds).
inline constexpr int kTagFlashMs = 4000;

// The WCAG contrast ratio (1 to 21) between two colours given as 0xRRGGBB.
double contrastRatio(unsigned rgbA, unsigned rgbB);

}  // namespace backhaul
