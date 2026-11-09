#include "unit/unitclass.h"

#include "unittype/unittypeclass.h"

// UnitClass::GetType() const at 0x741490: no pseudocode (vtable-only);
// mov eax, [ecx+0x6C4]; ret.
ObjectTypeClass * UnitClass::GetType() const
{
	return Type;
}

#include "cell/cellclass.h"
#include "game/globals.h"
#include "map/mapclass.h"

// gamemd 0x744210 UnitClass::UnmarkAllOccupationBits(const CoordStruct&)
void UnitClass::UnmarkAllOccupationBits(CoordStruct const & coords)
{
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y});
	int const ground = MapClass::Instance.GetZPos(coords);
	// The unit code's own copy of the bridge height (0xB1D0AC), one
	// variable here.
	if (ground + Unsorted::BridgeHeight <= coords.Z) {
		cell->AltOccupationFlags &= ~0x20u;
		return;
	}
	cell->OccupationFlags &= ~0x20u;
}

#include "game/initialvalues.h"

DynamicVectorClass<UnitClass *> & UnitClass::Array = InitialValues::UnitClass_Array;
