#include "overlay/overlayclass.h"

#include "overlaytype/overlaytypeclass.h"
#include "types/tiberiumclass.h"

// gamemd 0x5FDD20 OverlayClass::GetTiberiumType(int)
int OverlayClass::GetTiberiumType(int overlayIndex)
{
	if (overlayIndex == -1) {
		return -1;
	}
	OverlayTypeClass const * const overlay = OverlayTypeClass::Array.Items[overlayIndex];
	if (!overlay->Tiberium) {
		return -1;
	}
	int const count = TiberiumClass::ArrayCount;
	for (int i = 0; i < count; ++i) {
		TiberiumClass const * const tiberium = TiberiumClass::ArrayItems[i];
		int const first = tiberium->Image->ArrayIndex;
		int const slopes = first + tiberium->NumImages;
		if ((first <= overlayIndex && overlayIndex < slopes)
			|| (slopes <= overlayIndex && overlayIndex < slopes + tiberium->NumSlopes)) {
			return tiberium->ArrayIndex;
		}
	}
	// The debug log "Overlay %s not really tiberium" (the type's ID copied
	// to the stack) goes through the logging thunk at 0x4068E0; nothing to
	// keep.
	return 0;
}
