// VERIFIES 0x4D85D0
// FootClass::UpdatePosition (slot 99; wave 17b, lower range), run by its
// qualified name on the wave 10a ground with a unit. Expected values by
// hand from the disassembly. The tag events are not exercised (no tags);
// the row walk's quirk is seen through the laser fence it makes the body
// look for on another cell.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "map/waypointpathclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

// A unit whose weapon choice is 0 and whose leaving-the-map answer is
// scripted.
struct Walker : FakeUnit
{
	int SelectWeapon(AbstractClass * target) const override
	{
		(void)target;
		return 0;
	}
	bool IsLeavingMap() const override { return Leaving; }
	bool Leaving = false;
	// The fake's slot 315 with the cell kept apart (slot 314 comes after).
	void RemoveSensorsAt(CellStruct cell) override
	{
		LastRemovedCell = cell;
		FakeUnit::RemoveSensorsAt(cell);
	}
	CellStruct LastRemovedCell{-1, -1};
};

CellClass * CellAt(int x, int y)
{
	return MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
}

void Run()
{
	MapClass & map = MapClass::Instance;
	HouseTypeClass country;
	HouseClass house;
	house.Type = &country;
	house.ArrayIndex = 0;
	HouseClass enemy;
	enemy.Type = &country;
	enemy.ArrayIndex = 1;
	UnitTypeClass type("W17LWALK");
	UnitTypeClass seer("W17LSEER");
	WeaponTypeClass gun;
	gun.Range = 512;
	Walker unit;
	unit.Type = &type;
	unit.Owner = &house;
	Walker target;
	target.Type = &type;
	target.Owner = &enemy;
	FakeUnit spotter;
	spotter.Type = &seer;
	spotter.Owner = &enemy;
	static BuildingTypeClass fenceType;
	static FakeBuilding fence;
	fence.Type = &fenceType;
	fenceType.LaserFence = true;
	WarheadTypeClass c4;
	WarheadTypeClass * const savedC4 = RulesClass::Instance->C4Warhead;
	RulesClass::Instance->C4Warhead = &c4;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &house;
	LTRBStruct const savedBounds = map.MapCoordBounds;

	auto ready = [&](int x, int y) {
		Place(unit, Centre(x, y));
		unit.unknown_bool_6B0 = true;
		unit.unknown_bool_6B2 = true;
		unit.LastMapCoords = CellStruct{0, 0};
		unit.CloakState = 0;
		unit.Target = nullptr;
		unit.CurrentMission = Mission::Guard;
		unit.QueuedMission = Mission::None;
		unit.DestinationsSet = 0;
		unit.PathDirections[0] = 5;
		unit.Uncloaks = 0;
		unit.UnInits = 0;
		unit.DamagesReceived = 0;
		unit.IsSelected = false;
		unit.IsInPlayfield = false;
		unit.DiscoveredByCurrentPlayer = true; // TechnoClass's body discovers nothing
		unit.OnBridge = false;
		unit.Leaving = false;
		unit.PlanningPathIdx = -1;
		unit.CloseEnough = false;
		unit.CloseEnoughAsked = 0;
		unit.SensorsAdded = 0;
		unit.SensorsRemoved = 0;
		type.SensorsSight = 0;
		type.OpenTopped = false;
		type.Weapon[0].WeaponType = &gun;
		seer.Sensors = false;
		for (int i = 0; i < World::Side * World::Side; ++i) {
			CellClass * const cell = CellAt(i % World::Side, i / World::Side);
			cell->FirstObject = nullptr;
			cell->BlockedNeighbours = 0;
			cell->Flags = 0;
			cell->SensorsOfHouses[0] = 0;
		}
		fence.NextObject = nullptr;
		fence.LaserFenceFrame = 0;
		map.MapCoordBounds = LTRBStruct{1, 1, 14, 14};
	};

	// Any `how` but 2: the flags stay, TechnoClass's body does nothing.
	ready(5, 5);
	unit.FootClass::UpdatePosition(1);
	Check("how 1: flags kept", unit.unknown_bool_6B0 && unit.unknown_bool_6B2 && !unit.IsInPlayfield);

	// How 2 with no last cell: the flags drop, TechnoClass's body runs.
	ready(5, 5);
	unit.FootClass::UpdatePosition(2);
	Check("arrived: flags dropped", !unit.unknown_bool_6B0 && !unit.unknown_bool_6B2);
	Check("arrived: TechnoClass's body (in the playfield)", unit.IsInPlayfield);
	Check("arrived, no last cell: still none", unit.LastMapCoords.X == 0 && unit.LastMapCoords.Y == 0
		&& CellAt(6, 6)->BlockedNeighbours == 0);

	// From (3, 3) to (5, 5): the neighbours count one blocker less around
	// the last cell and one more around the new one ((4, 4) is both).
	ready(5, 5);
	unit.LastMapCoords = CellStruct{3, 3};
	unit.FootClass::UpdatePosition(2);
	Check("moved: the last cell is the new one", unit.LastMapCoords.X == 5 && unit.LastMapCoords.Y == 5);
	Check("moved: blockers around the old cell less", CellAt(2, 2)->BlockedNeighbours == 0xFF
		&& CellAt(3, 2)->BlockedNeighbours == 0xFF);
	Check("moved: blockers around the new cell more", CellAt(6, 6)->BlockedNeighbours == 1
		&& CellAt(5, 6)->BlockedNeighbours == 1);
	Check("moved: the shared neighbour unchanged", CellAt(4, 4)->BlockedNeighbours == 0);

	// Sensors: taken off around the last cell, put back with the zero cell
	// (which the sensor slots read as the foot's own cell).
	ready(5, 5);
	type.SensorsSight = 1;
	unit.LastMapCoords = CellStruct{3, 3};
	unit.FootClass::UpdatePosition(2);
	Check("sensors: off the last cell", unit.SensorsRemoved == 1 && unit.LastRemovedCell.X == 3
		&& unit.LastRemovedCell.Y == 3);
	Check("sensors: back with the zero cell", unit.SensorsAdded == 1 && unit.LastSensorsCell.X == 0
		&& unit.LastSensorsCell.Y == 0);
	ready(5, 5);
	unit.FootClass::UpdatePosition(2);
	Check("no sensors: neither slot", unit.SensorsAdded == 0 && unit.SensorsRemoved == 0);

	// Cloaked next to an enemy with Sensors: revealed.
	ready(5, 5);
	unit.CloakState = 2;
	Place(spotter, Centre(6, 5));
	CellAt(6, 5)->FirstObject = &spotter;
	unit.FootClass::UpdatePosition(2);
	Check("cloaked, the neighbour does not sense: hidden", unit.Uncloaks == 0);
	ready(5, 5);
	unit.CloakState = 2;
	seer.Sensors = true;
	CellAt(6, 5)->FirstObject = &spotter;
	unit.FootClass::UpdatePosition(2);
	Check("cloaked, a sensing enemy: revealed once", unit.Uncloaks == 1);
	ready(5, 5);
	unit.CloakState = 2;
	seer.Sensors = true;
	spotter.Owner = &house;
	CellAt(6, 5)->FirstObject = &spotter;
	unit.FootClass::UpdatePosition(2);
	Check("cloaked, a sensing friend: hidden", unit.Uncloaks == 0);
	spotter.Owner = &enemy;
	ready(5, 5);
	seer.Sensors = true;
	CellAt(6, 5)->FirstObject = &spotter;
	unit.FootClass::UpdatePosition(2);
	Check("not cloaked: nothing", unit.Uncloaks == 0);

	// A target in range while attacking: the destination and the path go.
	// Open-topped: the distance against the weapon's range.
	ready(5, 5);
	Place(target, Centre(6, 5));
	type.OpenTopped = true;
	unit.Target = &target;
	unit.CurrentMission = Mission::Attack;
	unit.FootClass::UpdatePosition(2);
	Check("open-topped, 256 of 512: dropped", unit.DestinationsSet == 1 && unit.LastDestinationSet == nullptr
		&& unit.PathDirections[0] == -1);
	ready(5, 5);
	Place(target, Centre(8, 5));
	type.OpenTopped = true;
	unit.Target = &target;
	unit.CurrentMission = Mission::Hunt;
	unit.FootClass::UpdatePosition(2);
	Check("open-topped, 768 of 512: kept", unit.DestinationsSet == 0 && unit.PathDirections[0] == 5);
	// Otherwise the close-enough question at the target's aim point.
	ready(5, 5);
	Place(target, Centre(7, 5));
	unit.Target = &target;
	unit.CurrentMission = Mission::Area_Guard;
	unit.CloseEnough = true;
	unit.FootClass::UpdatePosition(2);
	Check("close enough: asked at the target's cell", unit.CloseEnoughAsked == 1
		&& unit.LastCloseEnoughTarget == CellAt(7, 5) && unit.LastCloseEnoughWeapon == 0);
	Check("close enough: dropped", unit.DestinationsSet == 1 && unit.PathDirections[0] == -1);
	// Not one of the four missions, or a destination queued: kept.
	ready(5, 5);
	Place(target, Centre(7, 5));
	unit.Target = &target;
	unit.CurrentMission = Mission::Move;
	unit.CloseEnough = true;
	unit.FootClass::UpdatePosition(2);
	Check("moving: kept", unit.DestinationsSet == 0);
	ready(5, 5);
	Place(target, Centre(7, 5));
	unit.Target = &target;
	unit.CurrentMission = Mission::Rescue;
	unit.CloseEnough = true;
	AbstractClass * const queued = CellAt(9, 9);
	unit.unknown_abstract_array_588.AddItem(queued);
	unit.FootClass::UpdatePosition(2);
	Check("rescuing, a destination queued: kept", unit.DestinationsSet == 0);
	unit.unknown_abstract_array_588.Clear();
	// A target that is not a foot: not asked.
	ready(5, 5);
	unit.Target = CellAt(7, 5);
	unit.CurrentMission = Mission::Attack;
	unit.CloseEnough = true;
	unit.FootClass::UpdatePosition(2);
	Check("a cell target: not asked", unit.CloseEnoughAsked == 0 && unit.DestinationsSet == 0);

	// A laser fence that is up kills the unit: all its health, C4Warhead.
	// (The cell's building is found only while the game is active.)
	bool const savedActive = Game::IsActive;
	Game::IsActive = true;
	ready(5, 5);
	CellAt(5, 5)->FirstObject = &fence;
	unit.Health = 77;
	unit.FootClass::UpdatePosition(2);
	Check("fence: hit once", unit.DamagesReceived == 1 && unit.LastDamage == 77 && unit.LastDamageWarhead == &c4
		&& unit.LastDamageAttacker == &fence && unit.LastDamageIgnoredDefenses && unit.LastDamagePreventedEscape
		&& unit.LastDamageDistance == 0 && unit.LastDamageHouse == nullptr);
	ready(5, 5);
	CellAt(5, 5)->FirstObject = &fence;
	fence.LaserFenceFrame = 8;
	unit.FootClass::UpdatePosition(2);
	Check("fence down: no hit", unit.DamagesReceived == 0);
	ready(5, 5);
	CellAt(5, 5)->FirstObject = &fence;
	fenceType.LaserFence = false;
	unit.FootClass::UpdatePosition(2);
	Check("a plain building: no hit", unit.DamagesReceived == 0);
	fenceType.LaserFence = true;
	// The row walk (cell flag 0x100000) leaves the row's last cell
	// ((14, 5): Left 1 plus 14 cells) in place of the unit's.
	ready(5, 5);
	CellAt(5, 5)->Flags = 0x100000;
	CellAt(5, 5)->FirstObject = &fence;
	unit.FootClass::UpdatePosition(2);
	Check("row walk: the unit's own fence missed", unit.DamagesReceived == 0);
	ready(5, 5);
	CellAt(5, 5)->Flags = 0x100000;
	CellAt(14, 5)->FirstObject = &fence;
	unit.FootClass::UpdatePosition(2);
	Check("row walk: the fence at the row's end found", unit.DamagesReceived == 1 && unit.LastDamageAttacker == &fence);
	Game::IsActive = savedActive;

	// Dead: nothing after the checks, not even TechnoClass's body.
	ready(5, 5);
	unit.IsAlive = false;
	unit.FootClass::UpdatePosition(2);
	Check("dead: TechnoClass's body skipped", !unit.IsInPlayfield && unit.UnInits == 0);
	unit.IsAlive = true;

	// Outside the usable area ((0, 0) on this ground): removed when
	// leaving the map.
	ready(0, 0);
	unit.Leaving = true;
	unit.FootClass::UpdatePosition(2);
	Check("leaving outside: removed, nothing more", unit.UnInits == 1 && !unit.IsInPlayfield);
	ready(0, 0);
	unit.FootClass::UpdatePosition(2);
	Check("outside, not leaving: kept", unit.UnInits == 0);
	ready(5, 5);
	unit.Leaving = true;
	unit.FootClass::UpdatePosition(2);
	Check("leaving inside: kept", unit.UnInits == 0 && unit.IsInPlayfield);

	// Selected, not the player's, in shroud: deselected.
	ready(5, 5);
	unit.IsSelected = true;
	unit.FootClass::UpdatePosition(2);
	Check("selected in shroud: deselected", !unit.IsSelected);
	ready(5, 5);
	unit.IsSelected = true;
	CellAt(5, 5)->AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);
	unit.FootClass::UpdatePosition(2);
	Check("selected, mapped: kept", unit.IsSelected);
	CellAt(5, 5)->AltFlags = 0;
	ready(5, 5);
	unit.IsSelected = true;
	house.IsHumanPlayer = true;
	unit.FootClass::UpdatePosition(2);
	Check("selected, the player's: kept", unit.IsSelected);
	house.IsHumanPlayer = false;
	unit.IsSelected = false;

	// A planning path that is gone: the executable reads through it; FIX
	// FootPositionNoPath forgets it (any `how`).
	if constexpr (Fixes::Enabled) {
		ready(5, 5);
		unit.PlanningPathIdx = 3;
		unit.WaypointIndex = 2;
		unit.WaypointNearbyAccessibleCellDelta = CellStruct{1, 1};
		unit.WaypointCell = CellStruct{4, 4};
		house.PlanningPaths[3] = nullptr;
		unit.FootClass::UpdatePosition(0);
		Check("path gone: forgotten", unit.PlanningPathIdx == -1 && unit.WaypointIndex == 0
			&& unit.WaypointNearbyAccessibleCellDelta.X == 0 && unit.WaypointNearbyAccessibleCellDelta.Y == 0
			&& unit.WaypointCell.X == 0 && unit.WaypointCell.Y == 0);
	}

	map.MapCoordBounds = savedBounds;
	for (int i = 0; i < World::Side * World::Side; ++i) {
		CellClass * const cell = CellAt(i % World::Side, i / World::Side);
		cell->FirstObject = nullptr;
		cell->BlockedNeighbours = 0;
		cell->Flags = 0;
	}
	HouseClass::CurrentPlayer = savedPlayer;
	RulesClass::Instance->C4Warhead = savedC4;
	unit.Target = nullptr;
	unit.Type = nullptr;
	unit.Owner = nullptr;
	target.Type = nullptr;
	target.Owner = nullptr;
	spotter.Type = nullptr;
	spotter.Owner = nullptr;
	type.Weapon[0].WeaponType = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // the types die announcing themselves to the rules
	static World w;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0; // a campaign: the player's house is the human one
	Run();
	SessionClass::Instance.GameMode = savedMode;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
