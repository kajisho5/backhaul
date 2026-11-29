#include "core/slot_order.h"

namespace backhaul {

bool isRealMove(int from, int to, int count) {
  return from != to && from >= 0 && to >= 0 && from < count && to < count;
}

int positionAfterMove(int index, int from, int to, int count) {
  if (!isRealMove(from, to, count) || index < 0 || index >= count) return index;
  if (index == from) return to;
  if (from < to && index > from && index <= to) return index - 1;
  if (from > to && index >= to && index < from) return index + 1;
  return index;
}

}  // namespace backhaul
