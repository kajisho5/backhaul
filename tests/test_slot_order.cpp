#include "check.h"
#include "core/slot_order.h"

using namespace backhaul;

void testSlotOrder() {
  // [A B C D] move A to the end: [B C D A]
  CHECK(positionAfterMove(0, 0, 3, 4) == 3);
  CHECK(positionAfterMove(1, 0, 3, 4) == 0);
  CHECK(positionAfterMove(2, 0, 3, 4) == 1);
  CHECK(positionAfterMove(3, 0, 3, 4) == 2);
  // [A B C D] move D to the front: [D A B C]
  CHECK(positionAfterMove(3, 3, 0, 4) == 0);
  CHECK(positionAfterMove(0, 3, 0, 4) == 1);
  CHECK(positionAfterMove(2, 3, 0, 4) == 3);
  // [A B C D] move B to position 2: [A C B D]
  CHECK(positionAfterMove(0, 1, 2, 4) == 0);
  CHECK(positionAfterMove(1, 1, 2, 4) == 2);
  CHECK(positionAfterMove(2, 1, 2, 4) == 1);
  CHECK(positionAfterMove(3, 1, 2, 4) == 3);
  // nothing happens
  CHECK(!isRealMove(2, 2, 4));
  CHECK(!isRealMove(-1, 2, 4));
  CHECK(!isRealMove(0, 4, 4));
  CHECK(isRealMove(0, 3, 4));
  CHECK(positionAfterMove(1, 2, 2, 4) == 1);
  CHECK(positionAfterMove(5, 0, 3, 4) == 5);
  CHECK(positionAfterMove(-1, 0, 3, 4) == -1);
  // every position stays a position: the result is a permutation
  for (int from = 0; from < 5; ++from) {
    for (int to = 0; to < 5; ++to) {
      bool seen[5] = {};
      for (int i = 0; i < 5; ++i) seen[positionAfterMove(i, from, to, 5)] = true;
      for (bool s : seen) CHECK(s);
    }
  }
}
