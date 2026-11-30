// The pointer of the person sharing a screen, drawn as an arrow over the slide output (#61).
// The meeting service tells only where the pointer is (x, y), not its shape or whether it is
// hidden, so: an arrow of one fixed shape, shown while the pointer moves and gone after it has
// stood still for a while. Knows nothing about Zoom, Qt or the system; the caller says what
// time it is.
//
// Assumption, not yet checked on a real meeting: x and y are in the pixels of the shared
// picture as it is received (0, 0 at its top left), the same pixels the picture arrives in.
// The diagnostic file records the first position that comes and the picture's size at that
// moment, so this can be checked on a real PC.
#pragma once

#include <cstdint>

#include "core/aspect_fit.h"

namespace backhaul {

inline constexpr std::int64_t kCursorStillHideMs = 3000;  // gone after standing still this long
inline constexpr double kCursorArrowShare = 0.025;         // arrow height, as a share of the output height

// The newest pointer position of one shared screen and when it last moved.
class CursorWatch {
 public:
  // A position came. True when it changes what may be shown (the first one, or a new place);
  // the same place again does not count as moving, so a pointer left still still goes away.
  bool moved(int x, int y, std::int64_t nowMs);
  // The share changed or stopped: nothing is shown until the next position comes.
  void clear();
  // A position has come since the last clear.
  bool seen() const { return seen_; }
  int x() const { return x_; }
  int y() const { return y_; }
  // Seen and moved within the last kCursorStillHideMs.
  bool fresh(std::int64_t nowMs) const;
  // When a fresh pointer goes away by itself; 0 when it is not fresh.
  std::int64_t hidesAtMs(std::int64_t nowMs) const;

 private:
  bool seen_ = false;
  int x_ = 0, y_ = 0;
  std::int64_t movedAtMs_ = 0;
};

// What the output is showing, as far as the arrow cares.
struct CursorScene {
  bool arrowOn = false;     // the operator chose "show the arrow"
  bool live = false;        // the share is running (not the last picture held, not black)
  double pictureW = 0, pictureH = 0;  // the received picture, before any turn
  Rotation rotation = Rotation::None;
  double outputW = 0, outputH = 0;
  FitMode mode = FitMode::Letterbox;
};

struct CursorSpot {
  bool show = false;
  double x = 0, y = 0;  // the arrow's tip, in output pixels
  double size = 0;      // the arrow's height, in output pixels
};

// Where the arrow goes on the output for a pointer at (x, y) of the received picture. Not
// shown when the pointer is outside the part of the picture on the output (cut off by 16:9,
// or off the picture altogether), so no arrow is left stuck at an edge.
CursorSpot placeCursor(double x, double y, const CursorScene& scene);

// The whole decision: shown only when asked for, while the share runs, while the pointer is
// fresh, and where placeCursor puts it.
CursorSpot cursorOnOutput(const CursorWatch& watch, std::int64_t nowMs, const CursorScene& scene);

}  // namespace backhaul
