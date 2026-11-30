#include <vector>

#include "check.h"
#include "core/frame_delay.h"

using namespace backhaul;

void testFrameDelay() {
  {  // no delay: a picture is due the moment it comes, in order
    FrameDelay<int> d;
    std::vector<int> out;
    d.push(1000, 1, 10);
    d.push(1000, 2, 10);
    CHECK(d.takeDue(1000, out) == 2);
    CHECK(out.size() == 2 && out[0] == 1 && out[1] == 2);
    CHECK(d.empty() && d.bytes() == 0);
  }
  {  // held back for the time set, then let go oldest first
    FrameDelay<int> d;
    d.setDelayMs(120);
    std::vector<int> out;
    d.push(1000, 1, 10);
    d.push(1033, 2, 10);
    d.push(1066, 3, 10);
    CHECK(d.takeDue(1119, out) == 0);  // 1 ms early
    CHECK(d.takeDue(1120, out) == 1 && out.back() == 1);
    CHECK(d.takeDue(1200, out) == 2 && out.size() == 3 && out[1] == 2 && out[2] == 3);
    CHECK(d.empty());
  }
  {  // a shorter delay lets waiting pictures go sooner; a longer one holds the next ones
    FrameDelay<int> d;
    d.setDelayMs(400);
    std::vector<int> out;
    d.push(0, 1, 10);
    d.push(30, 2, 10);
    CHECK(d.takeDue(100, out) == 0);
    d.setDelayMs(50);
    CHECK(d.takeDue(100, out) == 2);
    d.setDelayMs(300);
    d.push(200, 3, 10);
    CHECK(d.takeDue(499, out) == 0);
    CHECK(d.takeDue(500, out) == 1);
  }
  {  // the delay is kept inside its range
    FrameDelay<int> d;
    d.setDelayMs(-5);
    CHECK(d.delayMs() == 0);
    d.setDelayMs(kMaxVideoDelayMs + 1);
    CHECK(d.delayMs() == kMaxVideoDelayMs);
    CHECK(clampVideoDelayMs(250) == 250 && clampVideoDelayMs(-1) == 0 && clampVideoDelayMs(1'000'000) == kMaxVideoDelayMs);
  }
  {  // over the byte limit the oldest go (and are counted), the newest always stays
    FrameDelay<int> d(100);
    d.setDelayMs(500);
    std::vector<int> out;
    for (int i = 0; i < 5; ++i) d.push(i * 33, i, 40);  // 5 x 40 = 200 bytes, limit 100
    CHECK(d.size() == 2 && d.bytes() == 80 && d.dropped() == 3);
    CHECK(d.takeDue(10'000, out) == 2 && out[0] == 3 && out[1] == 4);
    FrameDelay<int> big(100);  // one picture larger than the limit is still kept
    big.push(0, 7, 500);
    CHECK(big.size() == 1 && big.dropped() == 0);
  }
  {  // clear forgets everything waiting
    FrameDelay<int> d;
    d.setDelayMs(100);
    d.push(0, 1, 10);
    d.clear();
    std::vector<int> out;
    CHECK(d.takeDue(1000, out) == 0 && d.bytes() == 0);
  }
}
