#include "core/display_rate.h"

#include <cmath>

namespace backhaul {

namespace {

constexpr VenueRate kChoices[] = {VenueRate::Hz5994, VenueRate::Hz60, VenueRate::Hz50};

bool plausible(double hz) { return std::isfinite(hz) && hz > 1.0 && hz <= 1000.0; }

}  // namespace

const char* venueRateKey(VenueRate rate) {
  switch (rate) {
    case VenueRate::Any: return "";
    case VenueRate::Hz5994: return "59.94";
    case VenueRate::Hz60: return "60";
    case VenueRate::Hz50: return "50";
  }
  return "";
}

bool venueRateFromKey(std::string_view key, VenueRate* out) {
  for (const VenueRate r : {VenueRate::Any, VenueRate::Hz5994, VenueRate::Hz60, VenueRate::Hz50}) {
    if (key == venueRateKey(r)) {
      if (out != nullptr) *out = r;
      return true;
    }
  }
  return false;
}

double venueRateHz(VenueRate rate) {
  switch (rate) {
    case VenueRate::Any: return 0;
    case VenueRate::Hz5994: return 60000.0 / 1001.0;
    case VenueRate::Hz60: return 60.0;
    case VenueRate::Hz50: return 50.0;
  }
  return 0;
}

RefreshRate exactRate(std::uint32_t numerator, std::uint32_t denominator) {
  if (denominator == 0) return {};
  const double hz = static_cast<double>(numerator) / static_cast<double>(denominator);
  if (!plausible(hz)) return {};
  return {hz, true};
}

RefreshRate approximateRate(double hz) {
  if (!plausible(hz)) return {};
  return {hz, false};
}

bool known(const RefreshRate& rate) { return plausible(rate.hz); }

RateMatch compareRate(VenueRate venue, const RefreshRate& rate, bool used) {
  if (venue == VenueRate::Any || !used) return RateMatch::NotChecked;
  if (!known(rate)) return RateMatch::Unknown;
  const double want = venueRateHz(venue);
  const double apart = std::fabs(rate.hz - want);
  if (rate.exact) return apart < kSameRateHz ? RateMatch::Same : RateMatch::Differs;
  if (apart >= kApproximateHz) return RateMatch::Differs;
  // Close to the venue's rate, but maybe just as close to another one.
  for (const VenueRate other : kChoices) {
    if (other != venue && std::fabs(rate.hz - venueRateHz(other)) <= kApproximateHz) return RateMatch::Unknown;
  }
  return RateMatch::Same;
}

}  // namespace backhaul
