#include "check.h"
#include "core/image_rules.h"

using namespace backhaul;

void testImageRules() {
  CHECK(checkReplaceImage(1920, 1080, 500000) == ReplaceImageCheck::Good);
  CHECK(checkReplaceImage(kMaxReplaceImageSide, kMaxReplaceImageSide, kMaxReplaceImageBytes) == ReplaceImageCheck::Good);
  CHECK(checkReplaceImage(kMaxReplaceImageSide + 1, 100, 1000) == ReplaceImageCheck::TooLarge);
  CHECK(checkReplaceImage(100, kMaxReplaceImageSide + 1, 1000) == ReplaceImageCheck::TooLarge);
  CHECK(checkReplaceImage(1920, 1080, kMaxReplaceImageBytes + 1) == ReplaceImageCheck::TooHeavy);
  CHECK(checkReplaceImage(0, 0, 1000) == ReplaceImageCheck::Unreadable);   // not a picture
  CHECK(checkReplaceImage(1920, 1080, 0) == ReplaceImageCheck::Unreadable);  // an empty file
  CHECK(checkReplaceImage(-1, 10, 1000) == ReplaceImageCheck::Unreadable);
}
