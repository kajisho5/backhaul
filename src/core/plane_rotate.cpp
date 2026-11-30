#include "core/plane_rotate.h"

#include <cstddef>
#include <cstring>

namespace backhaul {

namespace {
constexpr int kMaxSide = 16384;
}

int rotatedWidth(int width, int height, Rotation rotation) { return rotation == Rotation::None ? width : height; }
int rotatedHeight(int width, int height, Rotation rotation) { return rotation == Rotation::None ? height : width; }

bool rotatePlane(const std::uint8_t* src, int srcStride, int width, int height, int unitBytes, Rotation rotation,
                 std::uint8_t* dst, int dstStride) {
  if (src == nullptr || dst == nullptr) return false;
  if (width <= 0 || height <= 0 || width > kMaxSide || height > kMaxSide) return false;
  if (unitBytes < 1 || unitBytes > 8) return false;
  const std::size_t rowBytes = static_cast<std::size_t>(width) * static_cast<std::size_t>(unitBytes);
  const int outW = rotatedWidth(width, height, rotation);
  const int outH = rotatedHeight(width, height, rotation);
  const std::size_t outRowBytes = static_cast<std::size_t>(outW) * static_cast<std::size_t>(unitBytes);
  if (static_cast<std::size_t>(srcStride) < rowBytes || srcStride < 0) return false;
  if (static_cast<std::size_t>(dstStride) < outRowBytes || dstStride < 0) return false;

  const std::size_t u = static_cast<std::size_t>(unitBytes);
  for (int oy = 0; oy < outH; ++oy) {
    std::uint8_t* row = dst + static_cast<std::size_t>(oy) * static_cast<std::size_t>(dstStride);
    for (int ox = 0; ox < outW; ++ox) {
      int sx = ox;
      int sy = oy;
      if (rotation == Rotation::Right90) {  // out(ox, oy) = src(oy, height - 1 - ox)
        sx = oy;
        sy = height - 1 - ox;
      } else if (rotation == Rotation::Left90) {  // out(ox, oy) = src(width - 1 - oy, ox)
        sx = width - 1 - oy;
        sy = ox;
      }
      std::memcpy(row + static_cast<std::size_t>(ox) * u,
                  src + static_cast<std::size_t>(sy) * static_cast<std::size_t>(srcStride) + static_cast<std::size_t>(sx) * u, u);
    }
  }
  return true;
}

bool rotateNv12(const std::uint8_t* y, int yStride, const std::uint8_t* uv, int uvStride, int width, int height,
                Rotation rotation, std::uint8_t* yOut, int yOutStride, std::uint8_t* uvOut, int uvOutStride) {
  if (y == nullptr || uv == nullptr || yOut == nullptr || uvOut == nullptr) return false;
  if (width <= 0 || height <= 0 || width > kMaxSide || height > kMaxSide) return false;
  const int cw = (width + 1) / 2;
  const int ch = (height + 1) / 2;
  // Check everything first so that a refusal writes nothing.
  const int outW = rotatedWidth(width, height, rotation);
  const int outCw = (outW + 1) / 2;
  if (yStride < width || uvStride < 2 * cw || yOutStride < outW || uvOutStride < 2 * outCw) return false;
  // The colour plane of a picture is the plane of the half-size picture with 2-byte units: a
  // whole pair moves together, and the rounded-up size makes the last odd row or column land
  // where the rounded-up colour plane of the turned picture expects it.
  return rotatePlane(y, yStride, width, height, 1, rotation, yOut, yOutStride) &&
         rotatePlane(uv, uvStride, cw, ch, 2, rotation, uvOut, uvOutStride);
}

}  // namespace backhaul
