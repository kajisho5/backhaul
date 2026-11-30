// Which pictures may be chosen as a slot's stand-in image. Only sizes are judged here;
// opening the file and reading its size is done where Qt is.
#pragma once

#include <cstdint>

namespace backhaul {

inline constexpr int kMaxReplaceImageSide = 8192;                       // width and height, pixels
inline constexpr std::int64_t kMaxReplaceImageBytes = 32LL * 1024 * 1024;  // the file itself

enum class ReplaceImageCheck { Good, Unreadable, TooLarge, TooHeavy };

// width/height are 0 or less when the file could not be read as a picture.
ReplaceImageCheck checkReplaceImage(int width, int height, std::int64_t bytes);

}  // namespace backhaul
