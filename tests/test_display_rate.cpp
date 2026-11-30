#include "check.h"
#include "core/display_rate.h"

using namespace backhaul;

void testDisplayRate() {
  using enum RateMatch;

  {  // the words in the files, both ways
    for (const VenueRate r : {VenueRate::Any, VenueRate::Hz5994, VenueRate::Hz60, VenueRate::Hz50}) {
      VenueRate back = r == VenueRate::Any ? VenueRate::Hz50 : VenueRate::Any;
      CHECK(venueRateFromKey(venueRateKey(r), &back) && back == r);
    }
    VenueRate kept = VenueRate::Hz50;
    CHECK(!venueRateFromKey("59.940", &kept) && kept == VenueRate::Hz50);
    CHECK(!venueRateFromKey("25", &kept) && kept == VenueRate::Hz50);
    CHECK(!venueRateFromKey("60.00", &kept) && kept == VenueRate::Hz50);
    CHECK(venueRateFromKey("", nullptr));
  }
  {  // what the venue rates are in Hz
    CHECK(venueRateHz(VenueRate::Any) == 0);
    CHECK_NEAR(venueRateHz(VenueRate::Hz5994), 59.94006, 0.00001);
    CHECK(venueRateHz(VenueRate::Hz60) == 60.0);
    CHECK(venueRateHz(VenueRate::Hz50) == 50.0);
  }
  {  // reading rates: nonsense is "not known"
    CHECK(known(exactRate(60000, 1001)) && exactRate(60000, 1001).exact);
    CHECK(!known(exactRate(60, 0)));
    CHECK(!known(exactRate(0, 1)));
    CHECK(!known(exactRate(1, 1)));  // what some systems give when they do not know
    CHECK(!known(exactRate(2000000, 1)));
    CHECK(!known(approximateRate(0)));
    CHECK(!known(approximateRate(1)));
    CHECK(!known(approximateRate(-60)));
    CHECK(!known(approximateRate(std::nan(""))));
    CHECK(!known(RefreshRate{}));
    CHECK(known(approximateRate(60)) && !approximateRate(60).exact);
  }
  {  // nothing is checked without a venue rate, or for a monitor that does not go to the venue
    CHECK(compareRate(VenueRate::Any, exactRate(60, 1), true) == NotChecked);
    CHECK(compareRate(VenueRate::Any, RefreshRate{}, true) == NotChecked);
    CHECK(compareRate(VenueRate::Hz5994, exactRate(60, 1), false) == NotChecked);
    CHECK(compareRate(VenueRate::Hz5994, RefreshRate{}, false) == NotChecked);
  }
  {  // exact rates: 59.94 and 60.00 are told apart
    const RefreshRate ntsc = exactRate(60000, 1001);
    const RefreshRate sixty = exactRate(60, 1);
    const RefreshRate fifty = exactRate(50, 1);
    CHECK(compareRate(VenueRate::Hz5994, ntsc, true) == Same);
    CHECK(compareRate(VenueRate::Hz5994, sixty, true) == Differs);
    CHECK(compareRate(VenueRate::Hz5994, fifty, true) == Differs);
    CHECK(compareRate(VenueRate::Hz60, sixty, true) == Same);
    CHECK(compareRate(VenueRate::Hz60, ntsc, true) == Differs);
    CHECK(compareRate(VenueRate::Hz50, fifty, true) == Same);
    CHECK(compareRate(VenueRate::Hz50, ntsc, true) == Differs);
    // Drivers do not always give 60000/1001 itself: a close fraction is the same.
    CHECK(compareRate(VenueRate::Hz5994, exactRate(5994, 100), true) == Same);
    CHECK(compareRate(VenueRate::Hz5994, exactRate(148500000, 2477475), true) == Same);  // 59.9400…Hz from pixel clock / total pixels
    CHECK(compareRate(VenueRate::Hz60, exactRate(59999, 1000), true) == Same);           // 0.001Hz off
    CHECK(compareRate(VenueRate::Hz60, exactRate(5998, 100), true) == Differs);          // 0.02Hz off
    CHECK(compareRate(VenueRate::Hz50, exactRate(0, 1), true) == Unknown);
  }
  {  // rounded figures: clear differences are told, 59.94 against 60 cannot be
    CHECK(compareRate(VenueRate::Hz50, approximateRate(60), true) == Differs);
    CHECK(compareRate(VenueRate::Hz5994, approximateRate(50), true) == Differs);
    CHECK(compareRate(VenueRate::Hz50, approximateRate(50), true) == Same);
    CHECK(compareRate(VenueRate::Hz50, approximateRate(49.5), true) == Same);
    CHECK(compareRate(VenueRate::Hz5994, approximateRate(60), true) == Unknown);
    CHECK(compareRate(VenueRate::Hz5994, approximateRate(59), true) == Unknown);
    CHECK(compareRate(VenueRate::Hz5994, approximateRate(59.94), true) == Unknown);
    CHECK(compareRate(VenueRate::Hz60, approximateRate(60), true) == Unknown);
    CHECK(compareRate(VenueRate::Hz60, approximateRate(75), true) == Differs);
    CHECK(compareRate(VenueRate::Hz60, approximateRate(0), true) == Unknown);
  }
}
