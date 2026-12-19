// Library Delta 4 (Phobos 0.4): buildings as destroyable path-finding
// obstacles (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// [BuildingType] IsDestroyableObstacle= (no): the cells the building
// blocks are Destroyable (PassabilityType 2, a wall's and a tree's) to the
// path finder's zones (CellClass::RecalcPassability), so only the movement
// zones that cross walls (MapClass::MovementAdjustArray's column 2:
// Destroyer, AmphibiousDestroyer, Subterrannean, InfantryDestroyer, Fly
// and CrusherAll) plan through it. A vehicle or soldier of another zone is
// stopped there whoever owns it (UnitClass's and InfantryClass's
// IsCellOccupied); one of those zones meets it as gamemd's own buildings:
// an enemy's to be shot through (attacked by its locomotor), a friend's in
// the way. One that cannot hurt it gets stuck in front of it, as the page
// warns. The zones are worked out again when such a building is put down
// or lifted in the game (BuildingClass::Mark): each cell recalculated
// (RecalcAttributes) and, where its passability changed, its zones as
// gamemd does for a wall (RecalculateZones as one is put down, ResetZones
// as one goes, RecalculateSubZones after either; the neighbours'
// BlockedNeighbours are every building's own, BuildingClass::Unlimbo and
// its destruction). The map's own are counted at the scenario's start
// (every cell recalculated there).
// The page's text names the key IsDestroyableBlockage; its code block,
// read here, IsDestroyableObstacle.

#include "library/delta4.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "ini/iniclass.h"
#include "map/mapclass.h"
#include "types/technotypeclass.h"

#include <unordered_set>

namespace Library {
namespace Delta4 {

namespace {

std::unordered_set<TechnoTypeClass const *> obstacles; // IsDestroyableObstacle=yes

bool Is_Obstacle(BuildingClass const * building)
{
	return !obstacles.empty() && In_Series() && building != nullptr && obstacles.count(building->Type) != 0;
}

} // namespace

void Read_Obstacle_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	if (ini->ReadBool(type->ID, "IsDestroyableObstacle", obstacles.count(type) != 0)) {
		obstacles.insert(type);
	} else {
		obstacles.erase(type);
	}
}

bool Obstacle_Cell(BuildingClass const * building, CellClass const * cell)
{
	return Is_Obstacle(building) && cell != nullptr && building->BlocksCell(cell);
}

bool Obstacle_Blocks(FootClass const * foot, BuildingClass const * building, CellClass const * cell)
{
	if (foot == nullptr || !Obstacle_Cell(building, cell)) {
		return false;
	}
	TechnoTypeClass const * const type = foot->GetTechnoType();
	if (type == nullptr) {
		return true;
	}
	int const zone = type->MovementZone;
	if (zone < 0 || zone >= 13) {
		return true;
	}
	return MapClass::MovementAdjustArray[zone][static_cast<int>(PassabilityType::Destroyable)] != 1;
}

void Obstacle_Moved(BuildingClass * building, bool placed)
{
	if (!Is_Obstacle(building) || Unsorted::ScenarioInit != 0) {
		return;
	}
	CellStruct buffer;
	CellStruct const origin = *building->GetMapCoords(&buffer);
	CellStruct const * offset = building->GetFoundationData(false);
	if (offset == nullptr) {
		return;
	}
	MapClass & map = MapClass::Instance;
	for (; offset->X != 0x7FFF || offset->Y != 0x7FFF; ++offset) {
		CellStruct const at{static_cast<short>(offset->X + origin.X), static_cast<short>(offset->Y + origin.Y)};
		CellClass * const cell = map.GetCellAt(at);
		int const before = cell->Passability;
		cell->RecalcAttributes(-1);
		if (cell->Passability != before) {
			if (placed) {
				map.RecalculateZones(at);
			} else {
				map.ResetZones(at);
			}
			map.RecalculateSubZones(at);
		}
	}
}

void Reset_Obstacles()
{
	obstacles.clear();
}

} // namespace Delta4
} // namespace Library
