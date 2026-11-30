// Turns a picture by a quarter turn, plane by plane (brightness, colour pairs, or whole pixels).
#pragma once

#include <cstdint>

#include "core/aspect_fit.h"

namespace backhaul {

// Size of the picture after the turn: width and height are exchanged for a quarter turn.
int rotatedWidth(int width, int height, Rotation rotation);
int rotatedHeight(int width, int height, Rotation rotation);

// Turns one plane of `width` x `height` units of `unitBytes` bytes each (1 = brightness,
// 2 = a Cb/Cr pair of NV12, 4 = a whole RGB pixel). `srcStride` and `dstStride` are bytes per
// row and may be larger than the row. The result is rotatedWidth x rotatedHeight units and
// must not overlap the source. Returns false and writes nothing for sizes or strides that
// make no sense.
bool rotatePlane(const std::uint8_t* src, int srcStride, int width, int height, int unitBytes, Rotation rotation,
                 std::uint8_t* dst, int dstStride);

// NV12: a brightness plane of width x height and a plane of (width + 1) / 2 x (height + 1) / 2
// colour pairs. Both turn together, the pairs staying whole; odd sizes keep their rounded-up
// colour plane. The result is again NV12 of rotatedWidth x rotatedHeight.
bool rotateNv12(const std::uint8_t* y, int yStride, const std::uint8_t* uv, int uvStride, int width, int height,
                Rotation rotation, std::uint8_t* yOut, int yOutStride, std::uint8_t* uvOut, int uvOutStride);

}  // namespace backhaul
