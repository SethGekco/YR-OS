// Library Delta 6 (Phobos 0.5): the computer's base construction keys;
// delta6.h.
//
// [AI] AIAutoDeployMCV= (yes): no, a computer's vehicle that deploys into
// a construction yard (one of the rules' BuildConst) does not deploy by
// itself while its house has a construction yard: UnitClass::Mission_Hunt
// hunts as any other vehicle (FootClass's hunt). Ordered deploys (the
// Unload mission, a team's script) are left alone.
// [AI] AISetBaseCenter= (yes): no, a computer's construction yard deployed
// while its house already had one does not become the base's centre (its
// spawn cell, the base plan's centre and its first node stay where they
// were).
// [AI] AIBiasSpawnCell= (no): yes, where gamemd makes a construction yard
// the computer's base centre (a deployed yard, a base restarted at a yard,
// a house handed to the computer, trigger action 74's SetAutoBaseBuilding
// on), a computer house's yard nearest its start position is taken
// instead, when it has more than one yard (Phobos 0.5's fix: only then) and outside a
// campaign.
// [AI] AIForbidConYard= (no): yes, a computer does not put down a
// ConstructionYard=yes building its base plan built: the production is
// given up (BuildingClass::UpdateFactory refunds it) and the node goes, so
// the plan goes on with its other buildings.
// [AI] AINodeWallsOnly= (no): yes, the wall pieces a computer's new wall
// lays toward its other walls (MapClass::BuildingToWall) go only into
// cells its base plan has a wall node for.
// [AI] AICleanWallNode= (no): yes, a computer does not put down a wall
// with no ProtectWithWall building of its own around the cell; the wall
// node goes, as above.
//
// Modelled: "around" is within two cells (the 5x5 square on the wall's
// cell), the reach of gamemd's own ring of wall nodes
// (HouseClass::PlanWallAroundBuilding puts it about the building's centre
// cell, up to two cells off its foundation). A wall node is a node of a
// Wall=yes type at the cell. The start position is the starting waypoint
// the game gave the house (ScenarioClass::HouseIndices; the waypoint the
// start cells list holds at that place), so it holds in a saved game; a
// house whose start cell was drawn at random (a map short of starting
// waypoints) has none, and its yard is not changed. Nearest by the cells'
// squared distance, the first in ConYards on a tie. AINodeWallsOnly= and
// AICleanWallNode= leave firestorm walls alone (they are not Wall=yes).
//
// Before Delta 6 the keys are not read and gamemd's rules hold.

#include "library/delta6.h"

#include "base/baseclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "unit/unitclass.h"

namespace Library {
namespace Delta6 {

namespace {

bool autoDeployMCV = true;  // [AI] AIAutoDeployMCV=
bool setBaseCenter = true;  // [AI] AISetBaseCenter=
bool biasSpawnCell = false; // [AI] AIBiasSpawnCell=
bool forbidConYard = false; // [AI] AIForbidConYard=
bool nodeWallsOnly = false; // [AI] AINodeWallsOnly=
bool cleanWallNode = false; // [AI] AICleanWallNode=

bool Computer(HouseClass const * house)
{
	return house != nullptr && !house->IsControlledByHuman();
}

CellStruct Cell_Of(CoordStruct const & at)
{
	return CellStruct{static_cast<short>(at.X / 256), static_cast<short>(at.Y / 256)};
}

// The start position the game gave the house: the starting waypoint at the
// place ScenarioClass::HouseIndices records for it (the last such place,
// as the start cells are given out), counted over the defined waypoints as
// ScenarioClass::StartingCells lists them. False when there is none.
bool Start_Cell(HouseClass const * house, CellStruct * cell)
{
	ScenarioClass const * const scenario = ScenarioClass::Instance;
	if (scenario == nullptr || house->ArrayIndex < 0) {
		return false;
	}
	int place = -1;
	for (int k = 0; k < 16; ++k) {
		if (scenario->HouseIndices[k] == house->ArrayIndex) {
			place = k;
		}
	}
	if (place < 0) {
		return false;
	}
	int seen = 0;
	for (int i = 0; i < ScenarioClass::WaypointCount; ++i) {
		CellStruct const & waypoint = scenario->Waypoints[i];
		if (waypoint.X == UndefinedWaypointCell.X && waypoint.Y == UndefinedWaypointCell.Y) {
			continue;
		}
		if (seen == place) {
			*cell = waypoint;
			return true;
		}
		++seen;
	}
	return false;
}

bool Wall_Type(BuildingTypeClass const * type)
{
	return type != nullptr && type->Wall && !type->FirestormWall;
}

} // namespace

void Read_AI_Base_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	autoDeployMCV = ini->ReadBool("AI", "AIAutoDeployMCV", autoDeployMCV);
	setBaseCenter = ini->ReadBool("AI", "AISetBaseCenter", setBaseCenter);
	biasSpawnCell = ini->ReadBool("AI", "AIBiasSpawnCell", biasSpawnCell);
	forbidConYard = ini->ReadBool("AI", "AIForbidConYard", forbidConYard);
	nodeWallsOnly = ini->ReadBool("AI", "AINodeWallsOnly", nodeWallsOnly);
	cleanWallNode = ini->ReadBool("AI", "AICleanWallNode", cleanWallNode);
}

bool MCV_Deploys(UnitClass const * unit)
{
	if (!In_Series() || autoDeployMCV || unit == nullptr) {
		return true;
	}
	HouseClass const * const owner = unit->Owner;
	return !Computer(owner) || owner->ConYards.Count == 0;
}

BuildingClass * Base_Yard(HouseClass const * house, BuildingClass * chosen)
{
	if (!In_Series() || !biasSpawnCell || !Computer(house) || chosen == nullptr
		|| SessionClass::Instance.GameMode == 0 || house->ConYards.Count <= 1) {
		return chosen;
	}
	CellStruct start;
	if (!Start_Cell(house, &start)) {
		return chosen;
	}
	BuildingClass * best = nullptr;
	long long bestDistance = 0;
	for (int i = 0; i < house->ConYards.Count; ++i) {
		BuildingClass * const yard = house->ConYards.Items[i];
		if (yard == nullptr || yard->InLimbo) {
			continue;
		}
		CellStruct const at = Cell_Of(yard->Location);
		long long const dx = at.X - start.X;
		long long const dy = at.Y - start.Y;
		long long const distance = dx * dx + dy * dy;
		if (best == nullptr || distance < bestDistance) {
			best = yard;
			bestDistance = distance;
		}
	}
	return best != nullptr ? best : chosen;
}

BuildingClass * Deployed_Base_Yard(BuildingClass * yard)
{
	if (!In_Series() || yard == nullptr) {
		return yard;
	}
	HouseClass const * const house = yard->Owner;
	// The new yard is in ConYards already (BuildingClass::Unlimbo).
	if (!setBaseCenter && house != nullptr && house->ConYards.Count > 1) {
		return nullptr;
	}
	return Base_Yard(house, yard);
}

bool Yard_Refused(HouseClass const * house, BuildingTypeClass const * type)
{
	return In_Series() && forbidConYard && type != nullptr && type->ConstructionYard && Computer(house);
}

bool Wall_Refused(HouseClass const * house, BuildingTypeClass const * type, CellStruct const & cell)
{
	if (!In_Series() || !cleanWallNode || !Wall_Type(type) || !Computer(house)) {
		return false;
	}
	for (int dy = -2; dy <= 2; ++dy) {
		for (int dx = -2; dx <= 2; ++dx) {
			CellStruct const near{static_cast<short>(cell.X + dx), static_cast<short>(cell.Y + dy)};
			ObjectClass * const object = MapClass::Instance.GetCellAt(near)->GetBuilding();
			BuildingClass const * const building = static_cast<BuildingClass const *>(object);
			if (building != nullptr && building->Owner == house && building->Type != nullptr
				&& building->Type->ProtectWithWall) {
				return false;
			}
		}
	}
	return true;
}

bool Wall_Piece_Allowed(HouseClass const * house, BuildingTypeClass const * type, CellStruct const & cell)
{
	if (!In_Series() || !nodeWallsOnly || !Wall_Type(type) || !Computer(house)) {
		return true;
	}
	DynamicVectorClass<BaseNodeClass> const & nodes = house->Base.BaseNodes;
	for (int i = 0; i < nodes.Count; ++i) {
		BaseNodeClass const & node = nodes.Items[i];
		if (node.MapCoords.X != cell.X || node.MapCoords.Y != cell.Y) {
			continue;
		}
		int const index = node.BuildingTypeIndex;
		if (index >= 0 && index < BuildingTypeClass::Array.Count && BuildingTypeClass::Array.Items[index]->Wall) {
			return true;
		}
	}
	return false;
}

void Reset_AI_Base()
{
	autoDeployMCV = true;
	setBaseCenter = true;
	biasSpawnCell = false;
	forbidConYard = false;
	nodeWallsOnly = false;
	cleanWallNode = false;
}

} // namespace Delta6
} // namespace Library
