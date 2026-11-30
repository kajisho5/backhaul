// A small brightness and contrast adjustment for the picture of one slot. It works on the
// brightness (luma) plane only, just before the picture is turned into pixels, so the
// colours of the picture are not touched. The range is narrow on purpose: this is for
// matching two cameras a little, not for grading.
#pragma once

#include <cstdint>

namespace backhaul {

inline constexpr int kMinBrightnessPct = -20;
inline constexpr int kMaxBrightnessPct = 20;
inline constexpr int kMinContrastPct = 80;
inline constexpr int kMaxContrastPct = 120;
inline constexpr int kDefaultContrastPct = 100;
// One press of a button moves the value by this many percent.
inline constexpr int kColourStepPct = 2;

struct ColourAdjust {
  int brightnessPct = 0;                  // -20..+20: shifts the whole brightness range
  int contrastPct = kDefaultContrastPct;  // 80..120: stretches the brightness around the middle
};

// True for the standard values: the picture must then be left completely alone.
bool isNeutral(const ColourAdjust& adjust);

// A value brought into the allowed range (rounded to a whole percent). NaN and infinity
// give the standard value.
int clampBrightnessPct(double value);
int clampContrastPct(double value);
// Both values at once; anything out of range or not a number is brought into range.
ColourAdjust makeColourAdjust(double brightnessPct, double contrastPct);

// Fills `map` (256 entries) so that map[y] is the adjusted brightness for the input y.
// For video levels the results stay within 16..235 (never darker than black, never
// brighter than white); for full range within 0..255. Input outside that range counts
// as black or white. Values outside the allowed range are brought into it first. For
// the standard values the map is exactly the identity.
void buildLumaMap(const ColourAdjust& adjust, bool limitedRange, std::uint8_t* map);

}  // namespace backhaul
