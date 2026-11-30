#include "check.h"
#include "core/cursor_place.h"

using namespace backhaul;

namespace {

CursorScene scene(double pw, double ph, double ow, double oh, FitMode mode, Rotation turn = Rotation::None) {
  CursorScene s;
  s.arrowOn = true;
  s.live = true;
  s.pictureW = pw;
  s.pictureH = ph;
  s.outputW = ow;
  s.outputH = oh;
  s.mode = mode;
  s.rotation = turn;
  return s;
}

}  // namespace

void testCursorPlace() {
  {  // same shape: the point scales straight onto the output
    const CursorSpot s = placeCursor(960, 540, scene(1920, 1080, 1280, 720, FitMode::Letterbox));
    CHECK(s.show);
    CHECK_NEAR(s.x, 640, 1e-9);
    CHECK_NEAR(s.y, 360, 1e-9);
    CHECK_NEAR(s.size, 720 * kCursorArrowShare, 1e-9);  // 2.5 % of the output height
    const CursorSpot corner = placeCursor(0, 0, scene(1920, 1080, 1920, 1080, FitMode::Letterbox));
    CHECK(corner.show && corner.x == 0 && corner.y == 0);
    CHECK_NEAR(placeCursor(0, 0, scene(1920, 1080, 1920, 1080, FitMode::Letterbox)).size, 27, 1e-9);  // about 27 px at 1080p
  }
  {  // 16:10 with black bars: the point moves down by the bar
    const CursorScene s = scene(1920, 1200, 1920, 1080, FitMode::Letterbox);  // picture 1728 wide, bars 96 left and right
    const CursorSpot c = placeCursor(0, 0, s);
    CHECK(c.show);
    CHECK_NEAR(c.x, 96, 1e-9);
    CHECK_NEAR(c.y, 0, 1e-9);
    const CursorSpot m = placeCursor(960, 600, s);
    CHECK_NEAR(m.x, 960, 1e-9);
    CHECK_NEAR(m.y, 540, 1e-9);
  }
  {  // 16:10 cut to 16:9: 60 px cut at the top and the bottom; a point there is not shown
    const CursorScene s = scene(1920, 1200, 1920, 1080, FitMode::CropToFill);
    CHECK(!placeCursor(500, 59, s).show);
    CHECK(!placeCursor(500, 1141, s).show);
    const CursorSpot top = placeCursor(500, 60, s);
    CHECK(top.show);
    CHECK_NEAR(top.x, 500, 1e-9);
    CHECK_NEAR(top.y, 0, 1e-9);
    const CursorSpot mid = placeCursor(960, 600, s);
    CHECK_NEAR(mid.y, 540, 1e-9);
  }
  {  // off the picture altogether (a pointer outside what is shared): not shown
    const CursorScene s = scene(1920, 1080, 1920, 1080, FitMode::Letterbox);
    CHECK(!placeCursor(-1, 10, s).show);
    CHECK(!placeCursor(10, -1, s).show);
    CHECK(!placeCursor(1920, 10, s).show);
    CHECK(!placeCursor(10, 1080, s).show);
    CHECK(placeCursor(1919, 1079, s).show);
  }
  {  // a picture turned a quarter: the point turns with it
    // 1080 wide x 1920 high (upright), turned right: 1920 x 1080 on a 1920 x 1080 output.
    const CursorScene right = scene(1080, 1920, 1920, 1080, FitMode::Letterbox, Rotation::Right90);
    const CursorSpot r = placeCursor(0, 0, right);  // the top left pixel goes to the top right one
    CHECK(r.show);
    CHECK_NEAR(r.x, 1919, 1e-9);
    CHECK_NEAR(r.y, 0, 1e-9);
    const CursorSpot r2 = placeCursor(1080, 1919, right);
    CHECK(!r2.show);  // x = 1080 is past the right edge of the upright picture
    const CursorSpot r3 = placeCursor(0, 1919, right);  // the bottom left goes to the top left
    CHECK(r3.show);
    CHECK_NEAR(r3.x, 0, 1e-9);
    CHECK_NEAR(r3.y, 0, 1e-9);
    const CursorScene left = scene(1080, 1920, 1920, 1080, FitMode::Letterbox, Rotation::Left90);
    const CursorSpot l = placeCursor(0, 0, left);  // the top left pixel goes to the bottom left one
    CHECK(l.show);
    CHECK_NEAR(l.x, 0, 1e-9);
    CHECK_NEAR(l.y, 1079, 1e-9);
    const CursorSpot l2 = placeCursor(540, 960, left);  // the middle stays in the middle
    CHECK_NEAR(l2.x, 960, 1e-9);
    CHECK_NEAR(l2.y, 539, 1e-9);
    CHECK(!placeCursor(1080, 0, left).show);  // past the right edge of the upright picture
  }
  {  // sizes that mean nothing: not shown
    CHECK(!placeCursor(1, 1, scene(0, 1080, 1920, 1080, FitMode::Letterbox)).show);
    CHECK(!placeCursor(1, 1, scene(1920, 1080, 0, 0, FitMode::Letterbox)).show);
  }
  {  // standing still for 3 s: gone; moving again: back at once; the same place does not count
    CursorWatch w;
    CHECK(!w.seen() && !w.fresh(0) && w.hidesAtMs(0) == 0);
    CHECK(w.moved(100, 200, 1000));
    CHECK(w.seen() && w.x() == 100 && w.y() == 200);
    CHECK(w.fresh(1000) && w.fresh(3999));
    CHECK(w.hidesAtMs(1500) == 4000);
    CHECK(!w.moved(100, 200, 3000));  // the same place again
    CHECK(!w.fresh(4000) && w.hidesAtMs(4000) == 0);
    CHECK(w.moved(101, 200, 9000));
    CHECK(w.fresh(9000) && w.hidesAtMs(9000) == 12000);
    w.clear();  // the share changed or stopped
    CHECK(!w.seen() && !w.fresh(9001));
    CHECK(w.moved(101, 200, 9100));  // the same place counts again after a clear
  }
  {  // the whole decision
    CursorWatch w;
    w.moved(960, 540, 0);
    CursorScene s = scene(1920, 1080, 1920, 1080, FitMode::Letterbox);
    CHECK(cursorOnOutput(w, 100, s).show);
    CHECK(!cursorOnOutput(w, kCursorStillHideMs, s).show);  // stood still
    s.arrowOn = false;
    CHECK(!cursorOnOutput(w, 100, s).show);  // "do not show" (the default)
    s.arrowOn = true;
    s.live = false;
    CHECK(!cursorOnOutput(w, 100, s).show);  // the last picture held: no arrow on a still picture
    s.live = true;
    CursorWatch none;
    CHECK(!cursorOnOutput(none, 100, s).show);  // nothing has come
  }
}
