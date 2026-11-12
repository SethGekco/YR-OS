#include "types/technotypeclass.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "map/mapclass.h"

// gamemd 0x716150 TechnoTypeClass::CanPlaceHere(CellStruct *, HouseClass *)
bool TechnoTypeClass::CanPlaceHere(CellStruct * cell, HouseClass * owner) const
{
	// The zero cell (0xB0EB58).
	if (cell->X == InitialValues::g_b0eb58 && cell->Y == InitialValues::g_b0eb5a) {
		return false;
	}
	CellStruct const * foundation = GetFoundationData(true); // slot 36
	bool const building = WhatAmI() == AbstractType::BuildingType;
	bool refused = false;
	bool agreed = false;
	while (foundation != nullptr && !(foundation->X == 0x7FFF && foundation->Y == 0x7FFF)) {
		CellStruct const at{static_cast<short>(cell->X + foundation->X), static_cast<short>(cell->Y + foundation->Y)};
		++foundation;
		CellClass * const where = MapClass::Instance.GetCellAt(at);
		bool ok;
		if (building) {
			ok = where->CanThisExistHere(SpeedType, static_cast<BuildingTypeClass const *>(this), owner); // +0x67C
		} else {
			ok = where->IsClearToMove(SpeedType, false, false, -1, static_cast<::MovementZone>(0), -1, true);
		}
		if (ok) {
			agreed = true;
		} else {
			refused = true;
		}
	}
	if (building && static_cast<BuildingTypeClass const *>(this)->ToTile != nullptr) { // +0xE58
		return agreed;
	}
	return !refused;
}
