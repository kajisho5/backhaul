// The venue's frame rate (the method its switchers and scalers run on) and whether a
// monitor output runs at the same rate. Only the judgement lives here: reading the rates
// from the system and the words for the screen are made elsewhere. Nothing here knows
// Qt, Windows or the meeting service.
#pragma once

#include <cstdint>
#include <string_view>

namespace backhaul {

// What the operator chose for the venue. Any = not chosen: nothing is checked.
enum class VenueRate { Any, Hz5994, Hz60, Hz50 };

// The word kept in the settings and project files: "" for Any, then "59.94", "60", "50".
const char* venueRateKey(VenueRate rate);
// False (and *out unchanged) for a word that is not one of the above.
bool venueRateFromKey(std::string_view key, VenueRate* out);
// The rate in Hz (59.94 is 60000/1001); 0 for Any.
double venueRateHz(VenueRate rate);

// A monitor's refresh rate as it was read.
//  - exact: read as a fraction from the system (on Windows, the display configuration),
//    so that 59.94 (60000/1001) and 60.00 can be told apart.
//  - approximate: only a rounded figure was available (the "about" value of the window
//    system), which may well say 59 or 60 for a 59.94Hz output.
struct RefreshRate {
  double hz = 0;       // 0 = not known
  bool exact = false;
};

// numerator / denominator, exact. A zero denominator or a result outside 1..1000Hz is "not known".
RefreshRate exactRate(std::uint32_t numerator, std::uint32_t denominator);
// A rounded figure. Outside 1..1000Hz (0 and 1 are what systems give when they do not
// know), or not a number, is "not known".
RefreshRate approximateRate(double hz);
bool known(const RefreshRate& rate);

enum class RateMatch {
  NotChecked,  // nothing to check: no venue rate chosen, or the monitor does not go to the venue
  Same,        // the monitor runs at the venue's rate
  Differs,     // it does not
  Unknown,     // the rate could not be read well enough to tell
};

// Two exact rates closer than this are the same (59.94 and 60.00 are 0.06Hz apart).
inline constexpr double kSameRateHz = 0.01;
// How far a rounded figure may be from the real rate.
inline constexpr double kApproximateHz = 1.0;

// `used` says whether the monitor shows something that goes to the venue.
//  - Exact rates: the same when closer than kSameRateHz.
//  - Approximate rates: different when kApproximateHz or more apart. Closer than that, they
//    count as the same only when no other venue rate lies that close too; 59.94 and 60 are
//    within 1Hz of each other, so a rounded "60" (or "59") cannot tell them apart: Unknown.
RateMatch compareRate(VenueRate venue, const RefreshRate& rate, bool used);

}  // namespace backhaul
