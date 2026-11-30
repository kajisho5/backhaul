#include "core/cursor_place.h"

namespace backhaul {

bool CursorWatch::moved(int x, int y, std::int64_t nowMs) {
  if (seen_ && x == x_ && y == y_) return false;  // standing still: the time it last moved stays
  seen_ = true;
  x_ = x;
  y_ = y;
  movedAtMs_ = nowMs;
  return true;
}

void CursorWatch::clear() {
  seen_ = false;
  x_ = y_ = 0;
  movedAtMs_ = 0;
}

bool CursorWatch::fresh(std::int64_t nowMs) const { return seen_ && nowMs - movedAtMs_ < kCursorStillHideMs; }

std::int64_t CursorWatch::hidesAtMs(std::int64_t nowMs) const { return fresh(nowMs) ? movedAtMs_ + kCursorStillHideMs : 0; }

CursorSpot placeCursor(double x, double y, const CursorScene& scene) {
  CursorSpot spot;
  if (scene.pictureW <= 0 || scene.pictureH <= 0 || scene.outputW <= 0 || scene.outputH <= 0) return spot;
  // The picture is turned before it is fitted (as the output does): turn the point with it,
  // as the pixel it is on (so the pixel at the top left lands on the pixel at the top right).
  double px = x, py = y;
  if (scene.rotation == Rotation::Right90) {  // clockwise: the top ends up on the right
    px = scene.pictureH - 1 - y;
    py = x;
  } else if (scene.rotation == Rotation::Left90) {
    px = y;
    py = scene.pictureW - 1 - x;
  }
  const FitResult f = fit(scene.pictureW, scene.pictureH, scene.outputW, scene.outputH, scene.mode, scene.rotation);
  if (f.src.w <= 0 || f.src.h <= 0) return spot;
  // Outside the part of the picture that is on the output: not shown (never stuck at an edge).
  if (px < f.src.x || py < f.src.y || px >= f.src.x + f.src.w || py >= f.src.y + f.src.h) return spot;
  spot.show = true;
  spot.x = f.dst.x + (px - f.src.x) * f.dst.w / f.src.w;
  spot.y = f.dst.y + (py - f.src.y) * f.dst.h / f.src.h;
  spot.size = scene.outputH * kCursorArrowShare;
  return spot;
}

CursorSpot cursorOnOutput(const CursorWatch& watch, std::int64_t nowMs, const CursorScene& scene) {
  if (!scene.arrowOn || !scene.live || !watch.fresh(nowMs)) return {};
  return placeCursor(watch.x(), watch.y(), scene);
}

}  // namespace backhaul
