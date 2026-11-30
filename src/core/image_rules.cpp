#include "core/image_rules.h"

namespace backhaul {

ReplaceImageCheck checkReplaceImage(int width, int height, std::int64_t bytes) {
  if (width <= 0 || height <= 0 || bytes <= 0) return ReplaceImageCheck::Unreadable;
  if (bytes > kMaxReplaceImageBytes) return ReplaceImageCheck::TooHeavy;
  if (width > kMaxReplaceImageSide || height > kMaxReplaceImageSide) return ReplaceImageCheck::TooLarge;
  return ReplaceImageCheck::Good;
}

}  // namespace backhaul
