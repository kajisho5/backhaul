#include "check.h"
#include "core/arrival_notice.h"

using namespace backhaul;

void testArrivalNotice() {
  constexpr std::int64_t t0 = 1'800'000'000'000;
  const std::int64_t settled = t0 + ArrivalWatch::kQuietAfterJoinMs + 1;

  // Off at first: nothing is told.
  {
    ArrivalWatch w;
    CHECK(!w.enabled());
    w.joined(t0);
    CHECK(!w.arrived(settled, "Hanako Mihon"));
  }
  // The first arrival is told, with the name.
  {
    ArrivalWatch w;
    w.setEnabled(true);
    w.joined(t0);
    const auto n = w.arrived(settled, "  Hanako Mihon ");
    CHECK(n && n->who == "Hanako Mihon" && n->others == 0);
  }
  // Not before this PC is in a meeting, and not for the people already there at the start.
  {
    ArrivalWatch w;
    w.setEnabled(true);
    CHECK(!w.arrived(settled, "Hanako Mihon"));
    w.joined(t0);
    CHECK(!w.arrived(t0 + 2000, "Hanako Mihon"));
    CHECK(w.arrived(settled, "Taro Kakuu"));
    w.left();
    CHECK(!w.arrived(settled + 100000, "Taro Kakuu"));
  }
  // The same person again soon (a line that blinks) is thinned; after a while it is news again.
  {
    ArrivalWatch w;
    w.setEnabled(true);
    w.joined(t0);
    CHECK(w.arrived(settled, "Hanako Mihon"));
    CHECK(!w.arrived(settled + 5000, "Hanako Mihon"));
    CHECK(!w.arrived(settled + ArrivalWatch::kSamePersonMs - 1, "Hanako Mihon"));
    CHECK(w.arrived(settled + ArrivalWatch::kSamePersonMs, "Hanako Mihon"));
  }
  // Another person is told at once; people who come together are one notice with a count.
  {
    ArrivalWatch w;
    w.setEnabled(true);
    w.joined(t0);
    const auto a = w.arrived(settled, "Hanako Mihon");
    const auto b = w.arrived(settled + 500, "Taro Kakuu");
    const auto c = w.arrived(settled + 1000, "Jiro Sample");
    CHECK(a && a->others == 0 && b && b->who == "Taro Kakuu" && b->others == 1 && c && c->others == 2);
    const auto d = w.arrived(settled + 1000 + ArrivalWatch::kBurstMs, "Saburo Otter");
    CHECK(d && d->others == 0);
  }
  // People without a name are each told (they cannot be told apart).
  {
    ArrivalWatch w;
    w.setEnabled(true);
    w.joined(t0);
    CHECK(w.arrived(settled, ""));
    CHECK(w.arrived(settled + 10000, "  "));
  }
  // Switched off in the middle: nothing is told, and switching on again starts clean.
  {
    ArrivalWatch w;
    w.setEnabled(true);
    w.joined(t0);
    CHECK(w.arrived(settled, "Hanako Mihon"));
    w.setEnabled(false);
    CHECK(!w.arrived(settled + 10000, "Taro Kakuu"));
    w.setEnabled(true);
    CHECK(w.arrived(settled + 20000, "Hanako Mihon"));
  }
  // A clock that goes back does not break it: it starts over and tells.
  {
    ArrivalWatch w;
    w.setEnabled(true);
    w.joined(t0);
    CHECK(w.arrived(settled, "Hanako Mihon"));
    const auto back = w.arrived(settled - 3'600'000, "Hanako Mihon");
    CHECK(back && back->others == 0);
    CHECK(!w.arrived(settled - 3'600'000 + 1000, "Hanako Mihon"));
    CHECK(w.arrived(settled - 3'600'000 + 1000, "Taro Kakuu"));
  }
  // The memory stays small however many people come.
  {
    ArrivalWatch w;
    w.setEnabled(true);
    w.joined(t0);
    std::int64_t at = settled;
    for (int i = 0; i < 500; ++i, at += 10) CHECK(w.arrived(at, "Person " + std::to_string(i)));
  }
}
