// VERIFIES 0x4F9370 (HouseClass::Update_Super_Cameos)
// VERIFIES 0x4F9670 (HouseClass::Find_Storage_With_Room)
// VERIFIES 0x4FA210 (HouseClass::Suggested_Teams)
// VERIFIES 0x4FBD00 (HouseClass::Enemy_Has_Building)
// VERIFIES 0x4FD040 (HouseClass::Producing_Building_Type)
// VERIFIES 0x4FD120 (HouseClass::Zero_Coords)
// VERIFIES 0x4FD940 (HouseClass::Check_Fire_Sale)
// VERIFIES 0x4FDCE0 (HouseClass::AI_Fire_Sale)
// VERIFIES 0x4FFD50 (HouseClass::Which_Zone of an object)
// VERIFIES 0x4FFD90 (HouseClass::Which_Zone of a cell)
// VERIFIES 0x501750 (HouseClass::Adjust_Power_Output)
// VERIFIES 0x501AA0 (HouseClass::Zero_Cell)
// VERIFIES 0x5022F0 (HouseClass::Cell_Free_Of_Other_Paths)
// VERIFIES 0x502160 (HouseClass::Add_Planning_Waypoint)
// VERIFIES 0x506CD0 (HouseClass::Clamp_To_Rect)
// VERIFIES 0x5093C0 (HouseClass::Forgive_House)
// VERIFIES 0x509C10 (HouseClass::Fire_Ion_Cannon)
// VERIFIES 0x509EC0 (HouseClass::Fire_Force_Shield)
// VERIFIES 0x50A350 (HouseClass::Fire_At_Enemy_Building)
// VERIFIES 0x50C160 (HouseClass::Get_Income_Multiplier)
// VERIFIES 0x50DA40 (HouseClass::Set_Preferred_Defensive_Cell2)
// VERIFIES 0x50E1C0 (HouseClass::Deactivate_Powered_Units)
// VERIFIES 0x50E280 (HouseClass::Reactivate_Powered_Units)
// VERIFIES 0x510D10 (HouseClass::Fill_Player_Slot_Combo)
// VERIFIES 0x50FF40 (DistributionObject<BuildingTypeClass *>'s destructor)
// VERIFIES 0x509CC0 (HouseClass::Fire_Nothing)
// The exit routines of FindBuildLocation's step tables (a lone `ret`: a
// CellStruct has nothing to destroy), pinned by a CellStruct's
// destruction leaving it as it was:
// VERIFIES 0x506B70
// VERIFIES 0x506B80
//
// Wave 25b, middle range: the HouseClass functions found between the
// functions (src/house/housegaps.cpp). Expected values by hand from the
// pseudocode and the disassembly. A superweapon fired goes through
// HouseClass::Fire_SW to SuperClass::Launch, seen by its radar event (the
// weapons are psychic dominators, as in w14m_housetargets_test.cpp).
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w15a_launchprobe.h"

#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "map/waypointpathclass.h"
#include "platform/window.h"
#include "runtime/discretedistributionclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "team/teamtypeclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// Three houses lent to HouseClass's array: 0 the house asking, 1 its
// enemy, 2 its ally.
struct Houses
{
	Houses()
	{
		for (int i = 0; i < 3; ++i) {
			House[i].Type = &Country[i];
			House[i].ArrayIndex = i;
			Items[i] = &House[i];
		}
		House[0].Allies = 1u << 2;
		SavedItems = HouseClass::ArrayItems;
		SavedCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = Items;
		HouseClass::ArrayCount = 3;
		HouseClass::CurrentPlayer = nullptr;
	}
	~Houses()
	{
		HouseClass::ArrayItems = SavedItems;
		HouseClass::ArrayCount = SavedCount;
		HouseClass::CurrentPlayer = nullptr;
		for (HouseClass & house : House) {
			house.Supers.Clear();
			house.Buildings.Clear();
		}
	}
	HouseTypeClass Country[3];
	HouseClass House[3];
	HouseClass * Items[3];
	HouseClass ** SavedItems;
	int SavedCount;
};

void Charge(SuperClass & super)
{
	super.IsPresent = true;
	super.IsReady = true;
	super.RechargeTimer.StartTime = 0;
	super.RechargeTimer.TimeLeft = 0;
}

// The house's two weapons, dominators; the second is the one fired.
struct Weapons
{
	explicit Weapons(HouseClass & house)
	{
		for (int i = 0; i < 2; ++i) {
			Type[i].RechargeTime = 900;
			Type[i].Type = 7;
			Super[i].Type = &Type[i];
			Super[i].Owner = &house;
			Super[i].CustomChargeTime = -1;
			house.Supers.AddItem(&Super[i]);
		}
	}
	SuperWeaponTypeClass Type[2];
	SuperClass Super[2]{};
};

std::size_t Launches(W15aLaunch::Radar const & radar)
{
	return radar.Cells().size();
}

bool LastAt(W15aLaunch::Radar const & radar, std::size_t count, int x, int y)
{
	std::vector<CellStruct> const cells = radar.Cells();
	return cells.size() == count && cells.back().X == x && cells.back().Y == y;
}

// A building of `type` for `owner` at cell (x, y), standing on the map.
FakeBuilding & Stand(FakeBuilding & building, BuildingTypeClass * type, HouseClass * owner, int x, int y)
{
	building.Type = type;
	building.Owner = owner;
	building.Location = CoordStruct{x * 256, y * 256, 0};
	building.IsOnMap = true;
	building.IsAlive = true;
	building.InLimbo = false;
	return building;
}

// --- 0x4F9370 ---------------------------------------------------------------

void TestSuperCameos()
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	SuperWeaponTypeClass type;
	SuperClass super{};
	super.Type = &type;
	super.Owner = &house;
	super.SpecialSoundDuration = -1;
	super.IsPresent = true;
	super.IsReady = false;
	super.RechargeTimer.StartTime = -1;
	super.CameoChargeState = 3;
	house.Supers.AddItem(&super);
	int const tab = SidebarClass::GetObjectTabIdx(AbstractType::Super, 0, 0);
	int const active = TabClass::Instance.ActiveTabIndex;
	TabClass::Instance.ActiveTabIndex = tab;

	// Not the player: the charge is still looked at (the cameo state is
	// set), the sidebar is left alone.
	TabClass::Instance.SidebarNeedsRedraw = false;
	house.Update_Super_Cameos();
	Check("cameos: another house's charge looked at", super.CameoChargeState == -1);
	Check("cameos: another house's sidebar untouched", !TabClass::Instance.SidebarNeedsRedraw);

	// The player: a changed charge repaints the weapons' tab.
	HouseClass::CurrentPlayer = &house;
	super.CameoChargeState = 3;
	house.Update_Super_Cameos();
	Check("cameos: the player's changed charge repaints the tab", super.CameoChargeState == -1
		&& TabClass::Instance.SidebarNeedsRedraw);

	// Unchanged: nothing repainted.
	TabClass::Instance.SidebarNeedsRedraw = false;
	house.Update_Super_Cameos();
	Check("cameos: no change, no repaint", !TabClass::Instance.SidebarNeedsRedraw);

	TabClass::Instance.ActiveTabIndex = active;
	TabClass::Instance.SidebarNeedsRedraw = false;
}

// --- 0x4F9670 ---------------------------------------------------------------

void TestStorage()
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	static BuildingTypeClass silo;
	silo.Storage = 100;
	static BuildingTypeClass refinery;
	refinery.Storage = 200;
	static BuildingTypeClass barracks;
	barracks.Storage = 0;

	FakeBuilding a, b, c, off, none;
	Stand(a, &silo, &house, 2, 2).Tiberium.AddAmount(30.0f, 0);       // room 70
	Stand(b, &refinery, &house, 4, 4).Tiberium.AddAmount(150.0f, 1);  // room 50
	Stand(c, &silo, &house, 6, 6).Tiberium.AddAmount(30.0f, 2);       // room 70, later
	Stand(off, &refinery, &house, 8, 8).IsOnMap = false;               // room 200, not on the map
	Stand(none, &barracks, &house, 9, 9);                              // no storage
	for (BuildingClass * building : {static_cast<BuildingClass *>(&off), static_cast<BuildingClass *>(&none),
		static_cast<BuildingClass *>(&a), static_cast<BuildingClass *>(&b), static_cast<BuildingClass *>(&c)}) {
		house.Buildings.AddItem(building);
	}
	Check("storage: the most room, the first of equals", house.Find_Storage_With_Room() == &a);
	a.Tiberium.AddAmount(60.0f, 0); // room 10
	Check("storage: the next most room", house.Find_Storage_With_Room() == &c);
	house.Buildings.Clear();
	house.Buildings.AddItem(&none);
	house.Buildings.AddItem(&off);
	Check("storage: none on the map with storage", house.Find_Storage_With_Room() == nullptr);
	// A full one is still the first found (its room, 0, is kept).
	house.Buildings.AddItem(&b);
	b.Tiberium.AddAmount(50.0f, 1);
	Check("storage: a full one is found", house.Find_Storage_With_Room() == &b);
	house.Buildings.Clear();
	for (FakeBuilding * building : {&a, &b, &c, &off, &none}) {
		Retire(*building);
	}
}

// --- 0x4FA210 ---------------------------------------------------------------

void TestSuggestedTeams()
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	house.AITriggersActive = false;
	Randomizer const saved = ScenarioClass::Instance->Random;
	DynamicVectorClass<TeamTypeClass *> expected;
	TeamTypeClass::SuggestedTeams(&expected, &house, false);
	Randomizer const after = ScenarioClass::Instance->Random;
	ScenarioClass::Instance->Random = saved;
	DynamicVectorClass<TeamTypeClass *> const teams = house.Suggested_Teams(true);
	Check("suggested: the same list as SuggestedTeams", teams.Count == expected.Count);
	Check("suggested: the same draws", std::memcmp(&ScenarioClass::Instance->Random, &after, sizeof(after)) == 0);
}

// --- 0x4FBD00 ---------------------------------------------------------------

void TestEnemyHasBuilding()
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	Check("enemy building: nobody has one", !house.Enemy_Has_Building(5));
	houses.House[2].ActiveBuildingTypes.Increment(5);
	Check("enemy building: an ally's does not count", !house.Enemy_Has_Building(5));
	house.ActiveBuildingTypes.Increment(5);
	Check("enemy building: its own does not count", !house.Enemy_Has_Building(5));
	houses.House[1].ActiveBuildingTypes.Increment(5);
	Check("enemy building: the enemy's", house.Enemy_Has_Building(5));
	Check("enemy building: another type", !house.Enemy_Has_Building(6));
	// A house with the same array index is passed over.
	houses.House[1].ArrayIndex = 0;
	Check("enemy building: the same index is passed over", !house.Enemy_Has_Building(5));
	houses.House[1].ArrayIndex = 1;
	houses.House[1].ActiveBuildingTypes.Decrement(5);
	Check("enemy building: counted down again", !house.Enemy_Has_Building(5));
}

// --- 0x4FD040, 0x4FD120, 0x501AA0, 0x50C160, 0x50DA40 -------------------------

void TestSmall()
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	static BuildingTypeClass first;
	static BuildingTypeClass second;
	BuildingTypeClass * items[] = {&first, &second};
	LentArray<BuildingTypeClass *> lent(BuildingTypeClass::Array, items, 2);
	house.ProducingBuildingTypeIndex = -1;
	Check("producing: none", house.Producing_Building_Type() == nullptr);
	house.ProducingBuildingTypeIndex = 1;
	Check("producing: the type at the index", house.Producing_Building_Type() == &second);
	house.ProducingBuildingTypeIndex = -1;

	CoordStruct coords{5, 6, 7};
	Check("zero coords", house.Zero_Coords(&coords, 9) == &coords && coords.X == 0 && coords.Y == 0 && coords.Z == 0);
	CellStruct cell{5, 6};
	Check("zero cell", HouseClass::Zero_Cell(&cell, 1, 2) == &cell && cell.X == 0 && cell.Y == 0);

	houses.Country[0].IncomeMult = 1.25f;
	Check("income multiplier: the country's", house.Get_Income_Multiplier() == 1.25f);

	house.Set_Preferred_Defensive_Cell2(CellStruct{7, 9});
	Check("defensive cell 2 set", house.PreferredDefensiveCell2.X == 7 && house.PreferredDefensiveCell2.Y == 9);
	house.PreferredDefensiveCell2 = CellStruct{0, 0};
}

// --- 0x4FD940, 0x4FDCE0 -------------------------------------------------------

void TestFireSale()
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	static BuildingTypeClass factory;
	factory.Factory = AbstractType::UnitType;
	static BuildingTypeClass wall;
	wall.Factory = AbstractType::None;

	Check("fire sale: nothing left, urgency 4", house.Check_Fire_Sale() == 4);
	FakeBuilding plain, works;
	Stand(plain, &wall, &house, 2, 2);
	Stand(works, &factory, &house, 4, 4);
	house.Buildings.AddItem(&plain);
	Check("fire sale: no factory, urgency 4", house.Check_Fire_Sale() == 4);
	house.Buildings.AddItem(&works);
	Check("fire sale: a factory standing, none", house.Check_Fire_Sale() == 0);
	works.InLimbo = true;
	Check("fire sale: a factory in limbo does not count", house.Check_Fire_Sale() == 4);
	works.InLimbo = false;
	works.IsAlive = false;
	Check("fire sale: a dead factory does not count", house.Check_Fire_Sale() == 4);
	works.IsAlive = true;
	house.AIMode = 3;
	Check("fire sale: already selling, none", house.Check_Fire_Sale() == 0);
	house.AIMode = 0;
	house.Buildings.Clear();
	Retire(plain);
	Retire(works);

	Check("AI fire sale: urgency 3, nothing", !house.AI_Fire_Sale(3) && house.AIMode == 0);
	Check("AI fire sale: urgency 4, sold", house.AI_Fire_Sale(4));
}

// --- 0x4FFD50, 0x4FFD90 -------------------------------------------------------

void TestWhichZone()
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	house.BaseCenter = CellStruct{8, 8};
	Check("zone: no object", house.Which_Zone(static_cast<ObjectClass const *>(nullptr)) == -1);
	for (int y = 0; y < World::Side; y += 3) {
		for (int x = 0; x < World::Side; x += 3) {
			CoordStruct const coords{x * 256 + 128, y * 256 + 128, 0};
			FakeObject object;
			object.Location = coords;
			CellStruct const cell{static_cast<short>(x), static_cast<short>(y)};
			int const zone = house.WhichZone(coords);
			if (house.Which_Zone(&object) != zone || house.Which_Zone(cell) != zone) {
				Check("zone: as WhichZone at the cell's centre", false);
			}
		}
	}
}

// --- 0x501750 ---------------------------------------------------------------

void TestPowerOutput()
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	house.PowerOutput = 100;
	house.PowerDrain = 50;
	Game::IsActive = false;
	house.Adjust_Power_Output(30);
	Check("power output: no game, unchanged", house.PowerOutput == 100);
	Game::IsActive = true;
	house.Adjust_Power_Output(30);
	Check("power output: added", house.PowerOutput == 130);
	house.Adjust_Power_Output(-200);
	Check("power output: taken away (now low)", house.PowerOutput == -70);
	Game::IsActive = false;
}

// --- 0x5022F0 ---------------------------------------------------------------

void TestPaths()
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	int const before = WaypointPathClass::Array.Count;
	CellStruct const cell{3, 4};
	Check("paths: none made, free", house.Cell_Free_Of_Other_Paths(&cell));
	bool made = true;
	for (WaypointPathClass * path : house.PlanningPaths) {
		made = made && path != nullptr;
	}
	Check("paths: all twelve made on demand", made);
	// A waypoint of path 2 in the cell (leptons toward zero).
	house.PlanningPaths[2]->Waypoints.AddItem(WaypointClass{3 * 256 + 255, 4 * 256 + 1, 0});
	house.SelectedPathIndex = 0;
	Check("paths: another path's waypoint there", !house.Cell_Free_Of_Other_Paths(&cell));
	house.SelectedPathIndex = 2;
	Check("paths: the selected path's own waypoint does not count", house.Cell_Free_Of_Other_Paths(&cell));
	CellStruct const next{4, 4};
	house.SelectedPathIndex = 0;
	Check("paths: a cell beside it is free", house.Cell_Free_Of_Other_Paths(&next));
	for (WaypointPathClass *& path : house.PlanningPaths) {
		delete path;
		path = nullptr;
	}
	Check("paths: given back", WaypointPathClass::Array.Count == before);
}

// --- 0x502160 ---------------------------------------------------------------

void TestAddWaypoint()
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	int const before = WaypointPathClass::Array.Count;
	house.SelectedPathIndex = 3;
	WaypointClass const first{2 * 256 + 7, 5 * 256 + 200, 9};
	house.Add_Planning_Waypoint(&first);
	bool made = true;
	for (WaypointPathClass * path : house.PlanningPaths) {
		made = made && path != nullptr;
	}
	Check("add waypoint: all twelve made on demand", made);
	WaypointPathClass * const selected = house.PlanningPaths[3];
	Check("add waypoint: at the centre of its cell", selected->Waypoints.Count == 1
		&& selected->Waypoints.Items[0].X == 2 * 256 + 0x80 && selected->Waypoints.Items[0].Y == 5 * 256 + 0x80
		&& selected->Waypoints.Items[0].Unknown_08 == 9);
	// The selected path's own waypoint in the cell does not stop it.
	house.Add_Planning_Waypoint(&first);
	Check("add waypoint: the selected path's own cell again", selected->Waypoints.Count == 2);
	// Another path's waypoint in the cell does.
	house.PlanningPaths[7]->Waypoints.AddItem(WaypointClass{8 * 256 + 1, 1 * 256 + 255, 0});
	WaypointClass const blocked{8 * 256 + 128, 1 * 256 + 3, 0};
	house.Add_Planning_Waypoint(&blocked);
	Check("add waypoint: another path holds the cell", selected->Waypoints.Count == 2);
	WaypointClass const beside{9 * 256, 1 * 256, 0};
	house.Add_Planning_Waypoint(&beside);
	Check("add waypoint: the cell beside it", selected->Waypoints.Count == 3
		&& selected->Waypoints.Items[2].X == 9 * 256 + 0x80);
	// A closed path (a loop index set) takes nothing.
	selected->CurrentWaypointIndex = 0;
	WaypointClass const later{12 * 256, 12 * 256, 0};
	house.Add_Planning_Waypoint(&later);
	Check("add waypoint: a closed path takes nothing", selected->Waypoints.Count == 3);
	for (WaypointPathClass *& path : house.PlanningPaths) {
		delete path;
		path = nullptr;
	}
	Check("add waypoint: given back", WaypointPathClass::Array.Count == before);
}

// --- 0x506CD0 ---------------------------------------------------------------

void TestClamp()
{
	RectangleStruct const rect{10, 20, 5, 4}; // x 10..14, y 20..23
	auto clamp = [&](short x, short y, short ex, short ey) {
		CellStruct const cell{x, y};
		CellStruct result{-1, -1};
		return HouseClass::Clamp_To_Rect(&result, &rect, &cell) == &result && result.X == ex && result.Y == ey;
	};
	Check("clamp: inside", clamp(12, 21, 12, 21));
	Check("clamp: left and above", clamp(3, 5, 10, 20));
	Check("clamp: right and below, the last cell", clamp(15, 24, 14, 23));
	Check("clamp: far right and below", clamp(400, 300, 14, 23));
	Check("clamp: the edges kept", clamp(14, 20, 14, 20));
}

// --- 0x5093C0 ---------------------------------------------------------------

void TestForgive()
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	HouseClass * const enemy = &houses.House[1];
	HouseClass * const other = &houses.House[2];
	house.AngerNodes.AddItem(AngerStruct{enemy, 40});
	house.AngerNodes.AddItem(AngerStruct{other, 10});
	house.Forgive_House(enemy);
	Check("forgive: its anger gone", house.AngerNodes.Items[0].AngerLevel == 0);
	Check("forgive: the other's kept", house.AngerNodes.Items[1].AngerLevel == 10);
	house.Forgive_House(nullptr);
	Check("forgive: nobody, nothing", house.AngerNodes.Items[0].AngerLevel == 0
		&& house.AngerNodes.Items[1].AngerLevel == 10);
	house.AngerNodes.Clear();
}

// --- 0x509C10 ---------------------------------------------------------------

void TestIonCannon()
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	Weapons weapons(house);
	W15aLaunch::Radar radar;

	house.EnemyHouseIndex = -1;
	house.PreferredTargetCell = CellStruct{6, 7};
	Charge(weapons.Super[1]);
	house.Fire_Ion_Cannon(&weapons.Super[1]);
	Check("ion: no enemy, nothing", Launches(radar) == 0 && weapons.Super[1].IsReady);

	house.EnemyHouseIndex = 1;
	house.Fire_Ion_Cannon(&weapons.Super[1]);
	Check("ion: at the preferred cell", LastAt(radar, 1, 6, 7) && W15aLaunch::Spent(weapons.Super[1]));

	// No preferred cell and nothing to pick (no team, no techno): the
	// zero cell, nothing fired.
	house.PreferredTargetCell = CellStruct{0, 0};
	house.PreferredTargetType = 2;
	Charge(weapons.Super[1]);
	house.Fire_Ion_Cannon(&weapons.Super[1]);
	Check("ion: nothing found, nothing fired", Launches(radar) == 1 && weapons.Super[1].IsReady);
	house.PreferredTargetType = 1;
	house.Fire_Ion_Cannon(&weapons.Super[1]);
	Check("ion: no ion target found, nothing fired", Launches(radar) == 1 && weapons.Super[1].IsReady);
}

// --- 0x509EC0 ---------------------------------------------------------------

void TestForceShield()
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	Weapons weapons(house);
	W15aLaunch::Radar radar;
	world.Rules.AISuperDefenseFrames = 100;
	int const frame = Unsorted::CurrentFrame;

	Charge(weapons.Super[1]);
	house.Fire_Force_Shield(&weapons.Super[1]);
	Check("shield: no cell, nothing", Launches(radar) == 0);

	house.PreferredDefensiveCell2 = CellStruct{5, 9};
	house.PreferredDefensiveCell = CellStruct{2, 3};
	house.Fire_Force_Shield(&weapons.Super[1]);
	Check("shield: the second cell first", LastAt(radar, 1, 5, 9));

	house.PreferredDefensiveCell2 = CellStruct{0, 0};
	house.PreferredDefensiveCellStartTime = 500;
	Unsorted::CurrentFrame = 599;
	Charge(weapons.Super[1]);
	house.Fire_Force_Shield(&weapons.Super[1]);
	Check("shield: the defensive cell while fresh", LastAt(radar, 2, 2, 3));
	Unsorted::CurrentFrame = 600;
	Charge(weapons.Super[1]);
	house.Fire_Force_Shield(&weapons.Super[1]);
	Check("shield: stale, nothing", Launches(radar) == 2 && weapons.Super[1].IsReady);
	Unsorted::CurrentFrame = frame;
	house.PreferredDefensiveCell = CellStruct{0, 0};
}

// --- 0x50A350 ---------------------------------------------------------------

void TestEnemyBuilding()
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	HouseClass * const enemy = &houses.House[1];
	Weapons weapons(house);
	W15aLaunch::Radar radar;
	static BuildingTypeClass hut;

	FakeBuilding mine, low, high, later;
	Stand(mine, &hut, &house, 2, 2);
	Stand(low, &hut, enemy, 5, 5);
	Stand(high, &hut, enemy, 9, 9);
	Stand(later, &hut, enemy, 13, 13);
	auto cellOf = [](BuildingClass const & building) {
		CoordStruct coords;
		building.GetCoords(&coords);
		return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
	};
	auto threat = [&](BuildingClass const & building) -> unsigned & {
		CellStruct const cell = cellOf(building);
		return house.ThreatPosedEstimates[cell.Y / 4 + 1][cell.X / 4 + 1];
	};
	threat(mine) = 900;
	threat(low) = 10;
	threat(high) = 30;
	threat(later) = 30; // looked at first (the walk is from the end): it keeps the tie
	BuildingClass * items[] = {&mine, &low, &high, &later};
	LentArray<BuildingClass *> lent(BuildingClass::Array, items, 4);

	house.EnemyHouseIndex = -1;
	Charge(weapons.Super[1]);
	house.Fire_At_Enemy_Building(&weapons.Super[1]);
	Check("enemy building: no enemy, nothing", Launches(radar) == 0);

	house.EnemyHouseIndex = 1;
	house.Fire_At_Enemy_Building(&weapons.Super[1]);
	CellStruct const at = cellOf(later);
	Check("enemy building: the most threat, the last of equals", LastAt(radar, 1, at.X, at.Y));

	threat(later) = 20;
	Charge(weapons.Super[1]);
	house.Fire_At_Enemy_Building(&weapons.Super[1]);
	CellStruct const best = cellOf(high);
	Check("enemy building: the most threat", LastAt(radar, 2, best.X, best.Y));

	// A translucent one weighs a random 0..100 instead.
	low.Translucency = 0xF;
	Randomizer copy = ScenarioClass::Instance->Random;
	int const drawn = copy.RandomRanged(0, 100);
	Charge(weapons.Super[1]);
	house.Fire_At_Enemy_Building(&weapons.Super[1]);
	CellStruct const pick = drawn > 30 ? cellOf(low) : cellOf(high);
	Check("enemy building: a translucent one by a random draw", LastAt(radar, 3, pick.X, pick.Y));
	low.Translucency = 0;

	// No enemy building: nothing.
	LentArray<BuildingClass *> mineOnly(BuildingClass::Array, items, 1);
	Charge(weapons.Super[1]);
	house.Fire_At_Enemy_Building(&weapons.Super[1]);
	Check("enemy building: none, nothing", Launches(radar) == 3 && weapons.Super[1].IsReady);

	for (FakeBuilding * building : {&mine, &low, &high, &later}) {
		Retire(*building);
	}
}

// --- 0x50E1C0, 0x50E280 -------------------------------------------------------

class PlainTechnoType : public TechnoTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

void TestPowered()
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	static PlainTechnoType robot;
	static PlainTechnoType tank;
	VocClass::VoicesEnabled = false;
	FakeTechno a, b, other, theirs, limbo;
	for (FakeTechno * techno : {&a, &b, &other, &theirs, &limbo}) {
		techno->TypePtr = &robot;
		techno->Owner = &house;
		techno->Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
		techno->IsSelected = false;
		techno->InLimbo = false;
	}
	other.TypePtr = &tank;
	theirs.Owner = &houses.House[1];
	limbo.InLimbo = true;
	TechnoClass * items[] = {&a, &b, &other, &theirs, &limbo};
	LentArray<TechnoClass *> lent(TechnoClass::Array, items, 5);

	house.Deactivate_Powered_Units(nullptr);
	Check("powered off: no type, nothing", !a.Deactivated && !b.Deactivated);
	house.Deactivate_Powered_Units(&robot);
	Check("powered off: the house's of the type", a.Deactivated && b.Deactivated);
	Check("powered off: not another type, house or one in limbo", !other.Deactivated && !theirs.Deactivated
		&& !limbo.Deactivated);
	house.Reactivate_Powered_Units(nullptr);
	Check("powered on: no type, nothing", a.Deactivated && b.Deactivated);
	theirs.Deactivated = true;
	house.Reactivate_Powered_Units(&robot);
	Check("powered on: the house's of the type", !a.Deactivated && !b.Deactivated && theirs.Deactivated);
}

// --- 0x510D10 ---------------------------------------------------------------

struct Sent
{
	unsigned Message;
	std::uintptr_t WParam;
	std::string Text;
	std::intptr_t LParam;
};
std::vector<Sent> sent;
int combo = 0;

std::intptr_t Record(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (window != &combo) {
		return -1;
	}
	if (message == 0x143) {
		sent.push_back(Sent{message, wParam, reinterpret_cast<char const *>(lParam), 0});
		return static_cast<std::intptr_t>(sent.size()) + 20;
	}
	sent.push_back(Sent{message, wParam, std::string(), lParam});
	return 0;
}

void TestPlayerCombo()
{
	auto const saved = Platform::SendMessageHandler;
	Platform::SendMessageHandler = &Record;
	HouseClass::Fill_Player_Slot_Combo(&combo);
	Platform::SendMessageHandler = saved;
	bool ok = sent.size() == 16;
	for (int i = 0; ok && i < 8; ++i) {
		Sent const & add = sent[static_cast<std::size_t>(i * 2)];
		Sent const & data = sent[static_cast<std::size_t>(i * 2 + 1)];
		char name[16];
		std::snprintf(name, sizeof(name), "<Player @ %c>", 'A' + i);
		ok = add.Message == 0x143 && add.WParam == 0 && add.Text == name
			&& data.Message == 0x151 && data.WParam == static_cast<std::uintptr_t>(i * 2 + 1 + 20)
			&& data.LParam == 0x117B + i;
	}
	Check("player combo: eight names, each with its house id", ok);
}

// --- 0x50FF40 ---------------------------------------------------------------

void TestDistributionObject()
{
	using Object = DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>;
	alignas(Object) unsigned char storage[sizeof(Object)];
	Object * const object = new (storage) Object();
	static BuildingTypeClass type;
	object->Value = &type;
	object->Weight = 7;
	object->~Object();
	Object const * const left = reinterpret_cast<Object const *>(storage);
	Check("distribution object: the destructor leaves it as it was", left->Value == &type && left->Weight == 7);
}

// --- 0x509CC0, 0x506B70, 0x506B80 ------------------------------------------

void TestNothing()
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	Weapons weapons(house);
	W15aLaunch::Radar radar;
	Charge(weapons.Super[1]);
	bool const ready = weapons.Super[1].IsReady;
	house.Fire_Nothing(&weapons.Super[1]);
	Check("fire nothing: nothing launched, the charge kept", Launches(radar) == 0
		&& weapons.Super[1].IsReady == ready);

	// The storage's bytes, read as bytes, are the same once the element
	// is destroyed.
	alignas(CellStruct) unsigned char storage[sizeof(CellStruct)];
	CellStruct * const cell = new (storage) CellStruct{-1, 1};
	unsigned char before[sizeof(CellStruct)];
	std::memcpy(before, storage, sizeof(before));
	cell->~CellStruct();
	Check("step tables: a CellStruct's destruction changes nothing", std::memcmp(before, storage, sizeof(before)) == 0);
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World theWorld;
	worldPointer = &theWorld;
	TestSuperCameos();
	TestStorage();
	TestSuggestedTeams();
	TestEnemyHasBuilding();
	TestSmall();
	TestFireSale();
	TestWhichZone();
	TestPowerOutput();
	TestPaths();
	TestAddWaypoint();
	TestClamp();
	TestForgive();
	TestIonCannon();
	TestForceShield();
	TestEnemyBuilding();
	TestPowered();
	TestPlayerCombo();
	TestDistributionObject();
	TestNothing();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
