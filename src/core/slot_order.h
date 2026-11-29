// Moving a slot to another place in the list: where everything that points at a slot by its
// position (the person in it, the monitor showing it, the selection) ends up.
#pragma once

namespace backhaul {

// The slot at `from` is taken out and put back so that it stands at `to` (both are positions
// in the list of `count` slots). Returns the new position of whatever stood at `index`.
// A position outside the list, or a move that does nothing, comes back unchanged.
int positionAfterMove(int index, int from, int to, int count);

// True when moving from `from` to `to` changes anything and both are inside the list.
bool isRealMove(int from, int to, int count);

}  // namespace backhaul
