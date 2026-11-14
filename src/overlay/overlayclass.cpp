#include "overlay/overlayclass.h"

#include "cell/cellclass.h"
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
	int const count = TiberiumClass::Array.Count;
	for (int i = 0; i < count; ++i) {
		TiberiumClass const * const tiberium = TiberiumClass::Array.Items[i];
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

// gamemd 0x5FDCC0 OverlayClass::GetDrawOffset(Point2D *, int) (?)
Point2D * OverlayClass::GetDrawOffset(Point2D * result, int overlayIndex)
{
	OverlayTypeClass const * const type = OverlayTypeClass::Array.Items[overlayIndex]; // 0xA83D84
	int y = 0;
	// The type's own index (+0x294) is compared here, the argument below:
	// type 0x7E listed at its own place is moved by both.
	if (type->Tiberium || type->Wall || type->ArrayIndex == 0x7E || type->Crate) { // +0x2A9, +0x2A8, +0x294, +0x2AA
		y = -12;
	}
	if (type->Land == LandType::Railroad) { // +0x298 == 9
		--y;
	}
	if (overlayIndex == 0x7E) {
		--y;
	}
	result->X = 0;
	result->Y = y;
	return result;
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

#include "game/initialvalues.h"
#include "map/mapclass.h"

DynamicVectorClass<OverlayClass *> & OverlayClass::Array = InitialValues::OverlayClass_Array;
int OverlayClass::PlacingOwnerIndex = -1; // 0x8333BC

// gamemd 0x5FC380 OverlayClass::OverlayClass(OverlayTypeClass *, CellStruct const &, int)
OverlayClass::OverlayClass(OverlayTypeClass * type, CellStruct const & mapCoords, int ownerIndex)
	: Type(type)
{
	Create_ID();
	Array.AddItem(this);
	if (mapCoords.X != 0 || mapCoords.Y != 0) {
		PlacingOwnerIndex = ownerIndex;
		CoordStruct const coords{mapCoords.X * 256 + 128, mapCoords.Y * 256 + 128, 0};
		// OverlayClass::Unlimbo, inlined in the executable (the cell's
		// terrain check, then ObjectClass's body with facing 0); the
		// answer is dropped.
		OverlayClass::Unlimbo(coords, DirType::North);
		PlacingOwnerIndex = -1;
	}
}

// gamemd 0x5FD270 OverlayClass::Unlimbo(CoordStruct const &, DirType)
bool OverlayClass::Unlimbo(CoordStruct const & coords, DirType facing)
{
	CellStruct const cell{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
	if (MapClass::Instance.GetCellAt(cell)->GetTerrain(false) != nullptr) {
		return false;
	}
	return ObjectClass::Unlimbo(coords, facing);
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for OverlayClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4EFCB0 VectorClass<OverlayClass *>::~VectorClass() (deleting)
// gamemd 0x4EFD00 DynamicVectorClass<OverlayClass *>::~DynamicVectorClass() (deleting)
template VectorClass<OverlayClass *>::~VectorClass();
// gamemd 0x4EB000 VectorClass<OverlayClass *>::operator==(VectorClass<OverlayClass *> const &) const
template bool VectorClass<OverlayClass *>::operator==(VectorClass<OverlayClass *> const &) const;
// gamemd 0x4EB040 VectorClass<OverlayClass *>::SetCapacity(int, OverlayClass * *)
template bool VectorClass<OverlayClass *>::SetCapacity(int, OverlayClass * *);
// gamemd 0x4EB180 DynamicVectorClass<OverlayClass *>::SetCapacity(int, OverlayClass * *)
template bool DynamicVectorClass<OverlayClass *>::SetCapacity(int, OverlayClass * *);
// gamemd 0x4EB0F0 VectorClass<OverlayClass *>::Clear()
template void VectorClass<OverlayClass *>::Clear();
// gamemd 0x4E8720 DynamicVectorClass<OverlayClass *>::Clear()
template void DynamicVectorClass<OverlayClass *>::Clear();
// gamemd 0x4EB120 VectorClass<OverlayClass *>::FindItemIndex(OverlayClass * const &) const
template int VectorClass<OverlayClass *>::FindItemIndex(OverlayClass * const &) const;
// gamemd 0x4EB230 DynamicVectorClass<OverlayClass *>::FindItemIndex(OverlayClass * const &) const
template int DynamicVectorClass<OverlayClass *>::FindItemIndex(OverlayClass * const &) const;
// gamemd 0x4EB160 VectorClass<OverlayClass *>::GetItemIndex(OverlayClass * const *) const
// gamemd 0x4E8750 VectorClass<OverlayClass *>::GetItemIndex(OverlayClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<OverlayClass *>::GetItemIndex(OverlayClass * const *) const;
// gamemd 0x4E8770 VectorClass<OverlayClass *>::GetItem(int) const
template OverlayClass * VectorClass<OverlayClass *>::GetItem(int) const;
