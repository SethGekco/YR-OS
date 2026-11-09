#include "anim/animclass.h"

#include "animtype/animtypeclass.h"
#include "types/technotypeclass.h"  // ClassID

// gamemd 0x422BE0 AnimClass::GetCoords(CoordStruct *) const
// (Ghidra's FUN_00422BE0; the name is slot 18's in YRpp's AbstractClass.h)
CoordStruct * AnimClass::GetCoords(CoordStruct * result) const
{
	if (OwnerObject != nullptr) {
		CoordStruct own;
		ObjectClass::GetCoords(&own);
		CoordStruct owner;
		OwnerObject->GetCoords(&owner); // slot 18
		result->X = owner.X + own.X;
		result->Y = owner.Y + own.Y;
		result->Z = owner.Z + own.Z;
		return result;
	}
	CoordStruct own;
	ObjectClass::GetCoords(&own);
	*result = own;
	return result;
}

// gamemd 0x425520 AnimClass::GetType() const
ObjectTypeClass * AnimClass::GetType() const
{
	return Type;
}

// gamemd 0x422BC0 AnimClass::GetYSort() const
// (Ghidra's FUN_00422BC0; the name is slot 46's in YRpp's ObjectClass.h)
int AnimClass::GetYSort() const
{
	return ObjectClass::GetYSort() + YSortAdjust;
}

// gamemd 0x425510 AnimClass::GetEnd() const
int AnimClass::GetEnd() const
{
	// The type is read without a null check.
	return Type->End;
}

// gamemd 0x424CB0 AnimClass::InWhichLayer() const
Layer AnimClass::InWhichLayer() const
{
	if (OwnerObject != nullptr) {
		return Layer::Ground;
	}
	if (Type != nullptr) {
		return Type->Layer;
	}
	return Layer::Air;
}

// gamemd 0x4238D0 AnimClass::GetFoundationData(bool) const
CellStruct * AnimClass::GetFoundationData(bool includeBib) const
{
	(void)includeBib;
	// A function-local static of the executable at 0x89A160, set to the
	// terminator on the first call.
	static CellStruct terminator[1] = {{0x7FFF, 0x7FFF}};
	return terminator;
}

#include "cell/cellclass.h"
#include "game/globals.h"
#include "map/mapclass.h"

// gamemd 0x4238B0 AnimClass::Mark(MarkType)
bool AnimClass::Mark(MarkType mark)
{
	return ObjectClass::Mark(mark);
}

// gamemd 0x426300 AnimClass::UnmarkAllOccupationBits(CoordStruct const &)
void AnimClass::UnmarkAllOccupationBits(CoordStruct const & coords)
{
	int const bit = CellClass::OccupationBitOfPosition(coords);
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y});
	int const ground = MapClass::Instance.GetZPos(coords);
	// The animation code's own copy of the bridge height (0x89A1B4), one
	// variable here.
	if (coords.Z < Unsorted::BridgeHeight + ground) {
		unsigned const low = (cell->OccupationFlags & 0xFFu) & ~(1u << (bit & 31)) & 0xFFu;
		cell->OccupationFlags = (cell->OccupationFlags & ~0xFFu) | low;
		if ((low & 0x1C) == 0) {
			cell->InfantryOwnerIndex = -1;
		}
	} else {
		unsigned const low = (cell->AltOccupationFlags & 0xFFu) & ~(1u << (bit & 31)) & 0xFFu;
		cell->AltOccupationFlags = (cell->AltOccupationFlags & ~0xFFu) | low;
		if ((low & 0x1C) == 0) {
			cell->AltInfantryOwnerIndex = -1;
		}
	}
}

// gamemd 0x426540 AnimClass::GetClassID(ClassID *) const
long AnimClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x0E272DC3, 0x11D19C0F, 0xA00009B7, 0xD1AFDD24.
	*id = ClassID{0x0E272DC3, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return 0;
}
