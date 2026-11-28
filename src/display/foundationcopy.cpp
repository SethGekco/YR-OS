// The foundation list copy the map's content tracking uses (wave 17b,
// lower range).
#include "display/foundationcopy.h"

#include "runtime/fixes.h"

// gamemd 0x48DEE0 Copy_Foundation(CellStruct const *, int, CellStruct *) (?)
void Copy_Foundation(CellStruct const * source, int count, CellStruct * destination)
{
	if (source == nullptr || destination == nullptr) {
		return;
	}
	if constexpr (Fixes::Enabled) {
		// FIX CopyFoundationNoCells: the executable writes the terminator one cell before `destination` when there are no cells to copy (count 0 or less); this writes nothing.
		if (count <= 0) {
			return;
		}
	}
	for (; count > 0; --count) {
		*destination = *source; // a dword copy
		if (destination->X == 0x7FFF && destination->Y == 0x7FFF) {
			return;
		}
		++destination;
		++source;
	}
	destination[-1] = CellStruct{0x7FFF, 0x7FFF};
}
