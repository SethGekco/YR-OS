#include "overlay/overlayclass.h"

#include "overlaytype/overlaytypeclass.h"
#include "types/tiberiumclass.h"
#include "types/technotypeclass.h"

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

// gamemd 0x5FDF10 OverlayClass::GetClassID(CLSID *) const
long OverlayClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 0E272DC7, 11D19C0F, A00009B7, D1AFDD24.
	*id = ClassID{0x0E272DC7u, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return 0;
}

// gamemd 0x5FDDE0 OverlayClass::GetType() const
ObjectTypeClass * OverlayClass::GetType() const
{
	return Type;
}
