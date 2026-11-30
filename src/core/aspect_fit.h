// Where a picture of one shape goes on an output of another shape.
#pragma once

namespace backhaul {

struct Rect {
  double x = 0, y = 0, w = 0, h = 0;
};

// How the picture is turned before it is fitted. Right: the top of the picture ends up on
// the right-hand side (clockwise), as when a phone held upright is laid on its right side.
enum class Rotation {
  None,
  Right90,
  Left90,
};

enum class FitMode {
  Letterbox,   // show the whole picture, black bars where it does not reach
  CropToFill,  // fill the output, cut what sticks out (centred)
};

struct FitResult {
  Rect src;  // part of the source picture to use, in source pixels
  Rect dst;  // where it lands on the output, in output pixels
};

// All sizes must be positive. Returns empty rectangles otherwise.
// With a rotation, `src` is measured on the picture after it was turned (width and height
// exchanged for a quarter turn); with Rotation::None the result is the same as without it.
FitResult fit(double srcW, double srcH, double dstW, double dstH, FitMode mode, Rotation rotation = Rotation::None);

}  // namespace backhaul
