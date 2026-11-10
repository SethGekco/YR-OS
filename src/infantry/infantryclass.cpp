#include "infantry/infantryclass.h"

#include "infantrytype/infantrytypeclass.h"

// InfantryClass::GetType() const at 0x51FAF0: no pseudocode (vtable-only);
// mov eax, [ecx+0x6C0]; ret.
ObjectTypeClass * InfantryClass::GetType() const
{
	return Type;
}

#include "cell/cellclass.h"
#include "game/globals.h"
#include "map/mapclass.h"

// gamemd 0x5224D0 InfantryClass::IsEngineer() const
bool InfantryClass::IsEngineer() const
{
	// The type is read unchecked in the original; none means no engineer.
	return Type != nullptr && Type->Engineer;
}

// gamemd 0x521850 InfantryClass::UnmarkAllOccupationBits(CoordStruct const &)
void InfantryClass::UnmarkAllOccupationBits(CoordStruct const & coords)
{
	int const bit = CellClass::OccupationBitOfPosition(coords);
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y});
	int const ground = MapClass::Instance.GetZPos(coords);
	// The infantry code's own copy of the bridge height (0xA8F234), one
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

// gamemd 0x522CB0 InfantryClass::IsDying() const (?)
bool InfantryClass::IsDying() const
{
	switch (SequenceAnim) {
	case Sequence::Die1:
	case Sequence::Die2:
	case Sequence::Die3:
	case Sequence::Die4:
	case Sequence::Die5:
	case Sequence::AirDeathStart:
	case Sequence::AirDeathFalling:
	case Sequence::AirDeathFinish:
	case Sequence::WetDie1:
	case Sequence::WetDie2:
		return true;
	default:
		return false;
	}
}
