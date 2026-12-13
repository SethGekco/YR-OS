// HouseClass: the AI's base plan (wave 18b, middle range): the building pick
// (AI_BaseConstructionUpdate), the defence planner and its scorers, the
// build-location search, the wall ring and the walls round a building, on
// the wave 10a world (16 x 16 clear cells, the visible area widened here so
// every cell is usable). Expected values by hand from the disassembly; the
// defence grids, facings and scores (FPU work: sqrt, atan2, divisions) from
// a small Python model of the same arithmetic (Python's doubles round to
// nearest, the game chops; every value used is at least 0.1 from an integer
// boundary or exact). Random picks are replayed on a copy of the scenario's
// Randomizer. Not covered: the naval search (NearByLocation needs the path
// finder's water zones).
// VERIFIES 0x505F80
// VERIFIES 0x505FD0
// VERIFIES 0x5060B0
// VERIFIES 0x506D50
// VERIFIES 0x506EF0
// VERIFIES 0x507B80
// VERIFIES 0x507D70
// VERIFIES 0x507F60
// VERIFIES 0x5082C0
// VERIFIES 0x50C340
// VERIFIES 0x4FE3E0
#include "alpha3_side.h"
#include "w10a_world.h"
#include "ini/cciniclass.h"
#include "library/alpha2.h"
#include "library/alpha8.h"
#include "library/library.h"
#include "w12a_typerules.h"

#include "base/baseclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "side/sideclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// A country lent to HouseTypeClass's array and a computer house of it
// (ArrayIndex 0: base-spacer bit 1, the country's owner bit 1).
struct Country
{
	Country()
	{
		std::strcpy(Type.ID, "Alpha");
		std::strcpy(Type.Name, "Alpha");
		std::strcpy(Type.ParentCountry, "Alpha");
		Type.ArrayIndex = 0;
		Type.SideIndex = 0;
		Items[0] = &Type;
		SavedItems = HouseTypeClass::ArrayItems;
		SavedCount = HouseTypeClass::ArrayCount;
		HouseTypeClass::ArrayItems = Items;
		HouseTypeClass::ArrayCount = 1;
		House.Type = &Type;
		House.ArrayIndex = 0;
		House.AIDifficulty = 1;
		House.TechLevel = 1;
		House.EnemyHouseIndex = -1;
		House.Base.Owner = &House;
	}
	~Country()
	{
		HouseTypeClass::ArrayItems = SavedItems;
		HouseTypeClass::ArrayCount = SavedCount;
	}
	HouseTypeClass Type;
	HouseTypeClass * Items[1];
	HouseTypeClass ** SavedItems;
	int SavedCount;
	HouseClass House;
};

// A building type the country may build, 1x1, placeable anywhere.
BuildingTypeClass * NewType(int index)
{
	BuildingTypeClass * const type = new BuildingTypeClass; // kept: types outlive the arrays they are lent to
	type->OwnerFlags = 1u;
	type->RequiredHouses = 0xFFFFFFFFu;
	type->ForbiddenHouses = 0xFFFFFFFFu;
	type->AIBasePlanningSide = -1;
	type->TechLevel = 0;
	type->ArrayIndex = index;
	type->PlaceAnywhere = true;
	type->Shape = Foundation::_1x1;
	return type;
}

// The widened visible area (every cell of the world usable), the world's
// cells cleared, a campaign; put back at the end.
struct Usable
{
	Usable() : Saved(MapClass::Instance.VisibleRect), Mode(SessionClass::Instance.GameMode)
	{
		MapClass::Instance.VisibleRect = RectangleStruct{-10, -10, 40, 40};
		SessionClass::Instance.GameMode = 0;
		world.Reset();
		for (int y = 0; y < World::Side; ++y) {
			for (int x = 0; x < World::Side; ++x) {
				world.At(x, y).BaseSpacerOfHouses = 0;
			}
		}
	}
	~Usable()
	{
		MapClass::Instance.VisibleRect = Saved;
		SessionClass::Instance.GameMode = Mode;
		world.Reset();
	}
	RectangleStruct Saved;
	int Mode;
};

CellStruct C(int x, int y)
{
	return CellStruct{static_cast<short>(x), static_cast<short>(y)};
}

bool Same(CellStruct const & a, CellStruct const & b)
{
	return a.X == b.X && a.Y == b.Y;
}

bool NodeIs(BaseNodeClass const & node, int type, int x, int y)
{
	return node.BuildingTypeIndex == type && node.MapCoords.X == x && node.MapCoords.Y == y;
}

// Whether two generators give the same next draws.
bool SameGenerator(Randomizer a, Randomizer b)
{
	for (int i = 0; i < 4; ++i) {
		if (a.Random() != b.Random()) {
			return false;
		}
	}
	return true;
}

CoordStruct CentreOf(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

// ---- the scorers -------------------------------------------------------------------------

void TestScorers()
{
	Country country;
	HouseClass & house = country.House;
	house.Base.Center = C(6, 6);

	// 0x505F80: index plus 1000 per cell of the larger axis distance.
	Check("distance: 3 east, 2 north, index 3", house.ScoreByDistance(C(9, 4), 3, 0) == 3003);
	Check("distance: the centre", house.ScoreByDistance(C(6, 6), 0, 5) == 0);
	Check("distance: 4 west, 2 south, index 7, the direction not read",
		house.ScoreByDistance(C(2, 8), 7, -1) == 4007 && house.ScoreByDistance(C(2, 8), 7, 3) == 4007);

	// 0x505FD0 over a 6 x 5 area at (4, 4): cell (8, 5) is grid[10].
	int grid[30] = {};
	grid[10] = 3;
	house.Base.BaseAreaX = 4;
	house.Base.BaseAreaY = 4;
	house.Base.BaseAreaWidth = 6;
	house.Base.BaseAreaHeight = 5;
	house.PlanningGrid = grid;
	// (8, 5) is 2 east and 1 north of the centre: atan2(1, 2) gives the
	// facing 11547 (model), 45 in 256 steps.
	Check("defence: no direction", house.ScoreByDefense(C(8, 5), 2, -1) == 384002);
	Check("defence: north, 45 steps off", house.ScoreByDefense(C(8, 5), 2, 0) == 429002);
	Check("defence: east, 19 steps off", house.ScoreByDefense(C(8, 5), 2, 2) == 403002);
	// West (192): 147 steps, past half a turn: 255 - 147 = 108 (the true
	// gap is 109).
	Check("defence: west, the 255 quirk", house.ScoreByDefense(C(8, 5), 2, 6) == 492002);
	Check("defence: grid[0] at the area's corner", (grid[0] = 1, house.ScoreByDefense(C(4, 4), 0, -1) == 128000));
	house.PlanningGrid = nullptr;
}

// ---- AddDefenseValue -----------------------------------------------------------------------

void TestDefenseValue()
{
	BaseClass base;
	base.BaseAreaX = 0;
	base.BaseAreaY = 0;
	base.BaseAreaWidth = 16;
	base.BaseAreaHeight = 16;
	static int grid[256];
	std::memset(grid, 0, sizeof(grid));
	FakeBuilding building;
	building.Location = CentreOf(8, 8);
	HouseClass::AddDefenseValue(&building, 100, grid, base);
	// 100 / (1 + (distance - 1) / 10), the distance at least 1, below 6
	// (model).
	auto at = [](int x, int y) { return grid[y * 16 + x]; };
	Check("value: the cell itself", at(8, 8) == 100);
	Check("value: a cell away", at(9, 8) == 100 && at(8, 7) == 100);
	Check("value: two cells away (100 / 1.1)", at(10, 8) == 90);
	Check("value: a diagonal (100 / 1.0414)", at(9, 9) == 96);
	Check("value: three cells (100 / 1.2)", at(11, 8) == 83);
	Check("value: five cells (100 / 1.4)", at(13, 8) == 71 && at(8, 3) == 71);
	Check("value: 5.66 cells", at(12, 12) == 68);
	Check("value: 5.83 cells", at(13, 11) == 67);
	Check("value: six cells is out", at(14, 8) == 0 && at(8, 2) == 0);
	int touched = 0;
	for (int value : grid) {
		touched += value != 0 ? 1 : 0;
	}
	Check("value: 109 cells within six", touched == 109);

	// Clipped to a 6 x 5 area at (6, 6); a value of 0 counts 1; the grid's
	// value is added to.
	base.BaseAreaX = 6;
	base.BaseAreaY = 6;
	base.BaseAreaWidth = 6;
	base.BaseAreaHeight = 5;
	int small[30] = {};
	small[0] = 7;
	building.Location = CentreOf(6, 6);
	HouseClass::AddDefenseValue(&building, 0, small, base);
	Check("value: 0 counts 1, added to 7", small[0] == 8);
	Check("value: a cell away 1, two away 0 (1 / 1.1)", small[1] == 1 && small[6] == 1 && small[2] == 0 && small[7] == 0);
}

// ---- the defence lists ---------------------------------------------------------------------

void TestDefenseLists()
{
	Country country;
	HouseClass & house = country.House;
	RulesClass & rules = world.Rules;
	BuildingTypeClass * const a = NewType(0); // air 5, infantry 2
	a->AntiAirValue = 5;
	a->AntiInfantryValue = 2;
	BuildingTypeClass * const b = NewType(1); // armor 3, not the country's
	b->AntiArmorValue = 3;
	b->OwnerFlags = 2u;
	BuildingTypeClass * const c = NewType(2); // air 4, above the tech level
	c->AntiAirValue = 4;
	c->TechLevel = 5;
	BuildingTypeClass * const d = NewType(3); // air 1, armor 2, needs e
	d->AntiAirValue = 1;
	d->AntiArmorValue = 2;
	d->Prerequisite.AddItem(4);
	BuildingTypeClass * const e = NewType(4); // infantry 3
	e->AntiInfantryValue = 3;
	BuildingTypeClass * types[5] = {a, b, c, d, e};
	LentArray<BuildingTypeClass *> lent(BuildingTypeClass::Array, types, 5);
	rules.AlliedBaseDefenses.Clear();
	for (BuildingTypeClass * type : types) {
		rules.AlliedBaseDefenses.AddItem(type);
	}
	rules.SovietBaseDefenses.Clear();
	rules.SovietBaseDefenses.AddItem(e);
	rules.ThirdBaseDefenses.Clear();
	rules.ThirdBaseDefenses.AddItem(a);

	DynamicVectorClass<BuildingTypeClass *> none;
	DynamicVectorClass<BuildingTypeClass *> withE;
	withE.AddItem(e);
	auto is = [](DynamicVectorClass<BuildingTypeClass *> const & list, std::initializer_list<BuildingTypeClass *> expected) {
		if (list.Count != static_cast<int>(expected.size())) {
			return false;
		}
		int i = 0;
		for (BuildingTypeClass * type : expected) {
			if (list.Items[i++] != type) {
				return false;
			}
		}
		return true;
	};
	Check("anti-air: only a (b not owned, c too advanced, d's prerequisite missing)", is(house.AntiAirDefenses(none), {a}));
	Check("anti-air: with e owned, d too, last first", is(house.AntiAirDefenses(withE), {d, a}));
	Check("anti-armor: with e owned, d (b not the country's)", is(house.AntiArmorDefenses(withE), {d}));
	Check("anti-infantry: e and a, last first", is(house.AntiInfantryDefenses(none), {e, a}));
	country.Type.SideIndex = 1;
	Check("side 1: the Soviet list", is(house.AntiInfantryDefenses(none), {e}));
	country.Type.SideIndex = 2;
	Check("side 2: the third list", is(house.AntiInfantryDefenses(none), {a}) && is(house.AntiArmorDefenses(withE), {}));
	country.Type.SideIndex = 7;
	Check("side 7: the third list too", is(house.AntiAirDefenses(none), {a}));

	// LIBRARY Alpha3 FourthBaseDefenses (1.06): side 3's own list (names
	// that make no type passed over), taken the same way; another side, or
	// no key, as before.
	std::strcpy(a->ID, "DA");
	std::strcpy(b->ID, "DB");
	std::strcpy(c->ID, "DC");
	std::strcpy(d->ID, "DD");
	std::strcpy(e->ID, "DE");
	country.Type.SideIndex = 3;
	Alpha3Side::Choose(nullptr, nullptr, nullptr, "DA,DD,NOSUCH,DE");
	Check("alpha3, side 3: its list, last first", is(house.AntiAirDefenses(none), {a})
		&& is(house.AntiAirDefenses(withE), {d, a}) && is(house.AntiInfantryDefenses(none), {e, a}));
	Alpha3Side::Choose(nullptr, nullptr, nullptr, "DE,DB,DC");
	Check("alpha3, side 3: the country, tech level and value kept", is(house.AntiInfantryDefenses(none), {e})
		&& is(house.AntiAirDefenses(none), {}) && is(house.AntiArmorDefenses(withE), {}));
	country.Type.SideIndex = 2;
	Check("alpha3, side 2: the third list", is(house.AntiInfantryDefenses(none), {a}));
	country.Type.SideIndex = 3;
	Alpha3Side::Choose(nullptr, nullptr, nullptr, nullptr);
	Check("alpha3 without the key, side 3: the third list", is(house.AntiInfantryDefenses(none), {a}));
	Library::Clear();
	rules.AlliedBaseDefenses.Clear();
	rules.SovietBaseDefenses.Clear();
	rules.ThirdBaseDefenses.Clear();
}

// ---- FindBuildLocation ---------------------------------------------------------------------

void TestFindBuildLocation()
{
	Usable usable;
	Country country;
	HouseClass & house = country.House;
	RulesClass & rules = world.Rules;
	rules.AIBaseSpacing = 1;
	BuildingTypeClass * const type = NewType(0);
	CellStruct found;

	Check("no type: the zero cell", Same(*house.FindBuildLocation(&found, nullptr, &HouseClass::ScoreByDistance, 0), C(0, 0)));
	house.BaseCenter = C(6, 10);
	house.BaseSpawnCell = C(3, 3);
	Check("no base centre yet: BaseCenter", Same(*house.FindBuildLocation(&found, type, &HouseClass::ScoreByDistance, 0), C(6, 10)));
	house.BaseCenter = C(0, 0);
	Check("no base centre, no BaseCenter: the spawn cell",
		Same(*house.FindBuildLocation(&found, type, &HouseClass::ScoreByDistance, 0), C(3, 3)));

	house.Base.Center = C(6, 6);
	Check("no rim cells: the zero cell", Same(*house.FindBuildLocation(&found, type, &HouseClass::ScoreByDistance, 0), C(0, 0)));
	// Two rim cells; (8, 6) has the house's spacer to its west (7, 6), so
	// the building goes east (facing of (1, 0): eighth 2): one step north
	// of (9, 6), the spacing (1) around it free.
	house.Base.Cells_24.AddItem(C(8, 6));
	house.Base.Cells_24.AddItem(C(6, 9));
	world.At(7, 6).BaseSpacerOfHouses = 1u;
	Check("east of the spacer", Same(*house.FindBuildLocation(&found, type, &HouseClass::ScoreByDistance, 0), C(9, 5)));
	world.At(7, 6).BaseSpacerOfHouses = 2u;
	Check("another house's spacer does not count", Same(*house.FindBuildLocation(&found, type, &HouseClass::ScoreByDistance, 0), C(0, 0)));
	world.At(7, 6).BaseSpacerOfHouses = 1u;
	// An overlay at (10, 5) blocks the first two places' areas; the third
	// (two steps south) is free.
	world.At(10, 5).OverlayTypeIndex = 0;
	Check("blocked: the third place", Same(*house.FindBuildLocation(&found, type, &HouseClass::ScoreByDistance, 0), C(9, 7)));
	// One at (10, 8) too: the second pass, a step back west (8, 5) without
	// the spacing.
	world.At(10, 8).OverlayTypeIndex = 0;
	Check("second pass: a step back, no spacing", Same(*house.FindBuildLocation(&found, type, &HouseClass::ScoreByDistance, 0), C(8, 5)));
	// Three levels above the base centre's cell is too high; then (8, 6).
	world.At(8, 5).Level = 3;
	Check("too high: the next place", Same(*house.FindBuildLocation(&found, type, &HouseClass::ScoreByDistance, 0), C(8, 6)));
	world.At(8, 5).Level = 2;
	Check("two levels: fine", Same(*house.FindBuildLocation(&found, type, &HouseClass::ScoreByDistance, 0), C(8, 5)));
	world.At(8, 5).Level = 0;
	world.At(10, 5).OverlayTypeIndex = -1;
	world.At(10, 8).OverlayTypeIndex = -1;

	// The cell ranked first is tried first: (6, 9), with a spacer west of it
	// at (5, 9), goes first when the scorer ranks it lower.
	world.At(5, 9).BaseSpacerOfHouses = 1u;
	Check("ranked by distance: (8, 6) first", Same(*house.FindBuildLocation(&found, type, &HouseClass::ScoreByDistance, 0), C(9, 5)));
	// A cloak generator: by the distance from the base centre (BaseCenter
	// (6, 10)): (6, 9) is 256 leptons away, (8, 6) 1144.
	house.BaseCenter = C(6, 10);
	type->CloakGenerator = true;
	Check("a cloak generator: nearest the base centre", Same(*house.FindBuildLocation(&found, type, &HouseClass::ScoreByDistance, 0), C(7, 8)));
	type->CloakGenerator = false;
	// A wider building (2 x 2) with ProtectWithWall: two cells of spacing.
	world.At(5, 9).BaseSpacerOfHouses = 0;
	type->Shape = Foundation::_2x2;
	type->ProtectWithWall = true;
	// East: (8 + 2, 6) one step north: (10, 5), the area (8, 3) 6 x 6.
	Check("2 x 2, ProtectWithWall: two cells off", Same(*house.FindBuildLocation(&found, type, &HouseClass::ScoreByDistance, 0), C(10, 5)));
	type->ProtectWithWall = false;
	type->Shape = Foundation::_1x1;
	world.At(7, 6).BaseSpacerOfHouses = 0;
	house.Base.Cells_24.Clear();
}

// ---- PlanBaseDefense -----------------------------------------------------------------------

struct DefenceWorld
{
	DefenceWorld(HouseClass & house)
	{
		house.Base.Center = C(6, 6);
		house.Base.BaseAreaX = 0;
		house.Base.BaseAreaY = 0;
		house.Base.BaseAreaWidth = 16;
		house.Base.BaseAreaHeight = 16;
		// Base defences with armor 10 north, east and west of the centre; the
		// south has air 1 and infantry 2 (3 in all): the weak quarter, armor
		// its biggest shortfall (0.33 against 0, 0.33 - 1/3, 0.33 - 2/3).
		north->AntiArmorValue = 10;
		east->AntiArmorValue = 10;
		west->AntiArmorValue = 10;
		south->AntiAirValue = 1;
		south->AntiInfantryValue = 2;
		BuildingTypeClass * const defences[4] = {north, east, west, south};
		int const cells[4][2] = {{6, 2}, {11, 6}, {1, 6}, {6, 10}};
		for (int i = 0; i < 4; ++i) {
			defences[i]->IsBaseDefense = true;
			Buildings[i].Type = defences[i];
			Buildings[i].Location = CentreOf(cells[i][0], cells[i][1]);
			house.Buildings.AddItem(&Buildings[i]);
		}
		armor1->AntiArmorValue = 3;
		armor2->AntiArmorValue = 6;
		air->AntiAirValue = 5;
	}
	BuildingTypeClass * north = NewType(0);
	BuildingTypeClass * east = NewType(1);
	BuildingTypeClass * west = NewType(2);
	BuildingTypeClass * south = NewType(3);
	BuildingTypeClass * armor1 = NewType(4);
	BuildingTypeClass * armor2 = NewType(5);
	BuildingTypeClass * air = NewType(6);
	BuildingTypeClass * tower = NewType(7);
	BuildingTypeClass * wall = NewType(8);
	BuildingTypeClass * types[9] = {north, east, west, south, armor1, armor2, air, tower, wall};
	LentArray<BuildingTypeClass *> lent{BuildingTypeClass::Array, types, 9};
	FakeBuilding Buildings[4];
};

void TestPlanBaseDefense()
{
	Usable usable;
	Country country;
	HouseClass & house = country.House;
	RulesClass & rules = world.Rules;
	DefenceWorld defences(house);

	// The armor list, last first: armor2 (6), armor1 (3); one draw of 1 .. 9.
	rules.AlliedBaseDefenses.Clear();
	rules.AlliedBaseDefenses.AddItem(defences.armor1);
	rules.AlliedBaseDefenses.AddItem(defences.armor2);
	Randomizer replay = world.Scenario.Random;
	BuildingTypeClass * const expected = replay.RandomRanged(1, 9) <= 6 ? defences.armor2 : defences.armor1;

	// With cells: the south ones are (4, 11) and (8, 9); on the armor grid
	// (model) they hold 6 and 7, so (4, 11) (score 768000 against 896001).
	DynamicVectorClass<CellStruct> cells;
	cells.AddItem(C(6, 1));
	cells.AddItem(C(4, 11));
	cells.AddItem(C(8, 9));
	house.Base.BaseNodes.AddItem(BaseNodeClass{-1, C(0, 0), false, 0});
	Check("defence: planned", house.PlanBaseDefense(0, &cells));
	Check("defence: the node is the pick at the least defended south cell",
		NodeIs(house.Base.BaseNodes.Items[0], expected->ArrayIndex, 4, 11));
	Check("defence: one draw", SameGenerator(replay, world.Scenario.Random));
	Check("defence: the cell left the list", cells.Count == 2 && Same(cells.Items[0], C(6, 1)) && Same(cells.Items[1], C(8, 9)));
	Check("defence: no grid afterwards", house.PlanningGrid == nullptr);
	Check("defence: the predictions (no enemy)", house.PredictionEnemyAir == 0.33f && house.PredictionEnemyArmor == 0.33f);

	// A wall tower node: it keeps its type and takes the cell, the pick goes
	// in the next node (a -1), and the wall planned at the cell leaves.
	rules.ConcreteWalls.Clear();
	rules.ConcreteWalls.AddItem(defences.wall);
	house.Base.BaseNodes.Clear();
	house.Base.BaseNodes.AddItem(BaseNodeClass{7, C(0, 0), false, 0});
	house.Base.BaseNodes.AddItem(BaseNodeClass{-1, C(0, 0), false, 0});
	house.Base.BaseNodes.AddItem(BaseNodeClass{8, C(4, 11), false, 0});
	house.Base.BaseNodes.AddItem(BaseNodeClass{8, C(9, 9), false, 0});
	cells.Clear();
	cells.AddItem(C(4, 11));
	cells.AddItem(C(8, 9));
	replay = world.Scenario.Random;
	BuildingTypeClass * const second = replay.RandomRanged(1, 9) <= 6 ? defences.armor2 : defences.armor1;
	Check("tower: planned", house.PlanBaseDefense(0, &cells));
	Check("tower: the tower at the cell, the pick after it, the wall there gone",
		house.Base.BaseNodes.Count == 3 && NodeIs(house.Base.BaseNodes.Items[0], 7, 4, 11)
			&& NodeIs(house.Base.BaseNodes.Items[1], second->ArrayIndex, 4, 11)
			&& NodeIs(house.Base.BaseNodes.Items[2], 8, 9, 9));
	// The next node not a -1: only the tower moves.
	house.Base.BaseNodes.Clear();
	house.Base.BaseNodes.AddItem(BaseNodeClass{7, C(0, 0), false, 0});
	house.Base.BaseNodes.AddItem(BaseNodeClass{3, C(0, 0), false, 0});
	house.Base.BaseNodes.AddItem(BaseNodeClass{8, C(4, 11), false, 0});
	cells.Clear();
	cells.AddItem(C(4, 11));
	Check("tower, next node taken: planned", house.PlanBaseDefense(0, &cells));
	Check("tower, next node taken: only the tower moves",
		house.Base.BaseNodes.Count == 3 && NodeIs(house.Base.BaseNodes.Items[0], 7, 4, 11)
			&& NodeIs(house.Base.BaseNodes.Items[1], 3, 0, 0) && NodeIs(house.Base.BaseNodes.Items[2], 8, 4, 11));

	// No armor type: armor, infantry, then air: the air type, alone, no draw;
	// on the air grid both south cells hold 0, so the first.
	rules.AlliedBaseDefenses.Clear();
	rules.AlliedBaseDefenses.AddItem(defences.air);
	house.Base.BaseNodes.Clear();
	house.Base.BaseNodes.AddItem(BaseNodeClass{-1, C(0, 0), false, 0});
	cells.Clear();
	cells.AddItem(C(4, 11));
	cells.AddItem(C(8, 9));
	replay = world.Scenario.Random;
	Check("fallback: planned", house.PlanBaseDefense(0, &cells));
	Check("fallback: the air type at the first south cell, no draw",
		NodeIs(house.Base.BaseNodes.Items[0], 6, 4, 11) && SameGenerator(replay, world.Scenario.Random));

	// Without cells: FindBuildLocation by ScoreByDefense toward the south;
	// the one rim cell (8, 9) has a spacer west of it: (9, 8).
	house.Base.Cells_24.AddItem(C(8, 9));
	world.At(7, 9).BaseSpacerOfHouses = 1u;
	house.Base.BaseNodes.Items[0] = BaseNodeClass{-1, C(0, 0), false, 0};
	Check("no cells: planned", house.PlanBaseDefense(0, nullptr));
	Check("no cells: the build location", NodeIs(house.Base.BaseNodes.Items[0], 6, 9, 8));
	// Nowhere to build: false, the node unchanged.
	house.Base.Cells_24.Clear();
	house.Base.BaseNodes.Items[0] = BaseNodeClass{-1, C(0, 0), false, 0};
	Check("no location: not planned", !house.PlanBaseDefense(0, nullptr) && NodeIs(house.Base.BaseNodes.Items[0], -1, 0, 0));

	// No defence type at all: false, nothing changed.
	rules.AlliedBaseDefenses.Clear();
	cells.Clear();
	cells.AddItem(C(4, 11));
	Check("no types: not planned", !house.PlanBaseDefense(0, &cells));
	Check("no types: node and cells as they were", NodeIs(house.Base.BaseNodes.Items[0], -1, 0, 0) && cells.Count == 1
		&& house.PlanningGrid == nullptr);
	rules.ConcreteWalls.Clear();
	house.Buildings.Clear();
	house.Base.BaseNodes.Clear();
}

// ---- PlanBaseWalls -------------------------------------------------------------------------

void TestPlanBaseWalls()
{
	Usable usable;
	Country country;
	HouseClass & house = country.House;
	RulesClass & rules = world.Rules;
	BuildingTypeClass * const wall = NewType(1);
	BuildingTypeClass * const eastWest = NewType(2);
	BuildingTypeClass * const northSouth = NewType(3);
	rules.ConcreteWalls.Clear();
	rules.ConcreteWalls.AddItem(wall);
	rules.EWGates.Clear();
	rules.EWGates.AddItem(eastWest);
	rules.NSGates.Clear();
	rules.NSGates.AddItem(northSouth);

	// The area (4, 4) 6 x 5 grows to (3, 3) 8 x 7: top row y 3 and bottom
	// row y 9 for x 3 .. 10, left column x 3 and right column x 10 for y
	// 4 .. 8.
	house.Base.Center = C(6, 6);
	house.Base.BaseAreaX = 4;
	house.Base.BaseAreaY = 4;
	house.Base.BaseAreaWidth = 6;
	house.Base.BaseAreaHeight = 5;
	house.Base.BaseNodes.AddItem(BaseNodeClass{0, C(6, 6), false, 0});
	// Bottom: an overlay at (5, 9) (covered): the run before it walled
	// without a gate, the run after it (five cells) with one. Left: water
	// outside (2, 6): both runs too short, nothing. Right: a slope at
	// (10, 5) (covered) and a cell three levels up at (10, 7) (bad, after
	// covered ones): two one-cell walls.
	world.At(5, 9).OverlayTypeIndex = 0;
	world.At(2, 6).Land = LandType::Water;
	world.At(10, 5).SlopeIndex = 1;
	world.At(10, 7).Level = 3;
	house.PlanBaseWalls();

	struct Expected
	{
		int Type, X, Y;
	};
	Expected const expected[] = {
		// Top, eight cells: the gate at the 4th (three cells).
		{1, 3, 3}, {1, 4, 3}, {1, 5, 3}, {1, 9, 3}, {1, 10, 3},
		// Bottom.
		{1, 3, 9}, {1, 4, 9}, {1, 6, 9}, {1, 10, 9},
		// Right.
		{1, 10, 4}, {1, 10, 6},
		// The gates.
		{2, 6, 3}, {2, 7, 9},
	};
	bool all = house.Base.BaseNodes.Count == 14 && NodeIs(house.Base.BaseNodes.Items[0], 0, 6, 6);
	for (int i = 0; all && i < 13; ++i) {
		all = NodeIs(house.Base.BaseNodes.Items[i + 1], expected[i].Type, expected[i].X, expected[i].Y);
	}
	Check("walls: the walls, then the gates, after the plan", all);
	Check("walls: the base area grown", house.Base.BaseAreaX == 3 && house.Base.BaseAreaY == 3
		&& house.Base.BaseAreaWidth == 8 && house.Base.BaseAreaHeight == 7);
	Check("walls: kept as the wall area (+0x5764)", house.Base.WallAreaX == 3 && house.Base.WallAreaY == 3
		&& house.Base.WallAreaWidth == 8 && house.Base.WallAreaHeight == 7);

	// Columns get north-south gates; a column of five clear cells.
	world.Reset();
	house.Base.BaseNodes.Clear();
	house.Base.BaseAreaX = 4;
	house.Base.BaseAreaY = 4;
	house.Base.BaseAreaWidth = 6;
	house.Base.BaseAreaHeight = 5;
	// Water outside the top and bottom rows' every cell: no runs there.
	for (int x = 3; x <= 10; ++x) {
		world.At(x, 2).Land = LandType::Water;
		world.At(x, 10).Land = LandType::Water;
	}
	house.PlanBaseWalls();
	// Left (3, 4 .. 8): 5 cells, the gate at the 2nd: wall (3, 4), gate
	// (3, 5), wall (3, 8); right likewise at x 10.
	Check("walls: columns, north-south gates",
		house.Base.BaseNodes.Count == 6 && NodeIs(house.Base.BaseNodes.Items[0], 1, 3, 4)
			&& NodeIs(house.Base.BaseNodes.Items[1], 1, 3, 8) && NodeIs(house.Base.BaseNodes.Items[2], 1, 10, 4)
			&& NodeIs(house.Base.BaseNodes.Items[3], 1, 10, 8) && NodeIs(house.Base.BaseNodes.Items[4], 3, 3, 5)
			&& NodeIs(house.Base.BaseNodes.Items[5], 3, 10, 5));

	// No wall or gate type buildable: the executable reads the null type's
	// index; with the fix no nodes, the area still grows.
	rules.ConcreteWalls.Clear();
	rules.EWGates.Clear();
	rules.NSGates.Clear();
	if constexpr (Fixes::Enabled) {
		world.Reset();
		house.Base.BaseNodes.Clear();
		house.PlanBaseWalls();
		Check("walls: no types, no nodes (fix)", house.Base.BaseNodes.Count == 0 && house.Base.BaseAreaWidth == 10);
	}
}

// ---- PlanWallAroundBuilding ----------------------------------------------------------------

// A building of `type` standing at (x, y), owned by `house`, on the map.
struct Standing
{
	Standing(HouseClass & house, BuildingTypeClass * type, int x, int y) : Cell(world.At(x, y))
	{
		Building.Type = type;
		Building.Owner = &house;
		Building.Location = CentreOf(x, y);
		Building.NextObject = nullptr;
		Cell.FirstObject = &Building;
	}
	~Standing() { Cell.FirstObject = nullptr; }
	CellClass & Cell;
	FakeBuilding Building;
};

void TestPlanWallAroundBuilding()
{
	Usable usable;
	Country country;
	HouseClass & house = country.House;
	RulesClass & rules = world.Rules;
	bool const active = Game::IsActive;
	Game::IsActive = true; // CellClass::GetBuilding looks only in a running game
	BuildingTypeClass * const plant = NewType(0);
	plant->ProtectWithWall = true;
	BuildingTypeClass * const sovietWall = NewType(1);
	sovietWall->AIBasePlanningSide = 1;
	BuildingTypeClass * const wall = NewType(2);
	BuildingTypeClass * types[3] = {plant, sovietWall, wall};
	LentArray<BuildingTypeClass *> lent(BuildingTypeClass::Array, types, 3);
	rules.ConcreteWalls.Clear();
	rules.ConcreteWalls.AddItem(sovietWall); // another side's: passed over
	rules.ConcreteWalls.AddItem(wall);

	Standing standing(house, plant, 6, 6);
	house.Base.BaseNodes.AddItem(BaseNodeClass{0, C(6, 6), false, 0});
	house.Base.BaseNodes.AddItem(BaseNodeClass{-1, C(0, 0), false, 0});
	Check("ring: planned", house.PlanWallAroundBuilding(1));
	// Each put in right after the building: the reverse of the order made
	// ((6, 5), (6, 7), (5, 6), (7, 6), then the corners).
	int const ring[8][2] = {{7, 7}, {5, 7}, {7, 5}, {5, 5}, {7, 6}, {5, 6}, {6, 7}, {6, 5}};
	bool all = house.Base.BaseNodes.Count == 10 && NodeIs(house.Base.BaseNodes.Items[0], 0, 6, 6)
		&& NodeIs(house.Base.BaseNodes.Items[9], -1, 0, 0);
	for (int i = 0; all && i < 8; ++i) {
		all = NodeIs(house.Base.BaseNodes.Items[i + 1], 2, ring[i][0], ring[i][1]);
	}
	Check("ring: eight walls of the side-less type round the 1 x 1 building", all);
	Check("ring: already walled (a wall node after it): not again", !house.PlanWallAroundBuilding(9));

	// Not ProtectWithWall, or not built (no building at the node's cell), or
	// the first node: nothing.
	house.Base.BaseNodes.Clear();
	house.Base.BaseNodes.AddItem(BaseNodeClass{0, C(6, 6), false, 0});
	house.Base.BaseNodes.AddItem(BaseNodeClass{-1, C(0, 0), false, 0});
	plant->ProtectWithWall = false;
	Check("ring: no ProtectWithWall", !house.PlanWallAroundBuilding(1) && house.Base.BaseNodes.Count == 2);
	plant->ProtectWithWall = true;
	house.Base.BaseNodes.Items[0].MapCoords = C(7, 7);
	Check("ring: not built", !house.PlanWallAroundBuilding(1) && house.Base.BaseNodes.Count == 2);
	house.Base.BaseNodes.Items[0].MapCoords = C(6, 6);
	Check("ring: no node before", !house.PlanWallAroundBuilding(0) && house.Base.BaseNodes.Count == 2);

	// A 2 x 2 building: 4 + 4 + 4 corners = 12 walls, the corners last
	// made, so first.
	plant->Shape = Foundation::_2x2;
	Check("ring: 2 x 2 planned", house.PlanWallAroundBuilding(1) && house.Base.BaseNodes.Count == 14);
	Check("ring: 2 x 2 corners (5, 5) .. (8, 8)", NodeIs(house.Base.BaseNodes.Items[1], 2, 8, 8)
		&& NodeIs(house.Base.BaseNodes.Items[2], 2, 5, 8) && NodeIs(house.Base.BaseNodes.Items[3], 2, 8, 5)
		&& NodeIs(house.Base.BaseNodes.Items[4], 2, 5, 5) && NodeIs(house.Base.BaseNodes.Items[12], 2, 6, 5)
		&& NodeIs(house.Base.BaseNodes.Items[13], -1, 0, 0));
	plant->Shape = Foundation::_1x1;
	rules.ConcreteWalls.Clear();
	house.Base.BaseNodes.Clear();
	Game::IsActive = active;
}

// ---- AI_BaseConstructionUpdate -------------------------------------------------------------

void TestBuildingPick()
{
	Usable usable;
	Country country;
	HouseClass & house = country.House;
	RulesClass & rules = world.Rules;
	bool const active = Game::IsActive;
	Game::IsActive = true;
	BuildingTypeClass * const gdiPlant = NewType(0);
	BuildingTypeClass * const nodPlant = NewType(1);
	BuildingTypeClass * const nodAdvanced = NewType(2);
	BuildingTypeClass * const factory = NewType(3);
	std::strcpy(factory->ID, "FACT");
	factory->Drain = 5;
	BuildingTypeClass * const ship = NewType(4);
	ship->Naval = true;
	BuildingTypeClass * const upgrade = NewType(5);
	upgrade->PowersUpToLevel = -1;
	std::strcpy(upgrade->PowersUpBuilding, "FACT");
	BuildingTypeClass * const thirdPlant = NewType(6);
	BuildingTypeClass * const tower = NewType(7);
	BuildingTypeClass * types[8] = {gdiPlant, nodPlant, nodAdvanced, factory, ship, upgrade, thirdPlant, tower};
	LentArray<BuildingTypeClass *> lent(BuildingTypeClass::Array, types, 8);
	rules.GDIPowerPlant = gdiPlant;
	rules.NodRegularPower = nodPlant;
	rules.NodAdvancedPower = nodAdvanced;
	rules.ThirdPowerPlant = thirdPlant;
	rules.WallTower = tower;
	rules.BuildConst.Clear();
	rules.AIPickWallDefensePercent.Clear();
	for (int i = 0; i < 3; ++i) {
		rules.AIPickWallDefensePercent.AddItem(0);
	}
	FakeBuilding yard;
	house.PowerOutput = 100;
	house.PowerDrain = 0;
	auto plan = [&](std::initializer_list<BaseNodeClass> nodes) {
		house.Base.BaseNodes.Clear();
		for (BaseNodeClass const & node : nodes) {
			house.Base.BaseNodes.AddItem(node);
		}
		house.ProducingBuildingTypeIndex = -1;
	};

	plan({{3, C(0, 0), false, 0}});
	Check("no construction yard: 15, nothing", house.AI_BaseConstructionUpdate() == 15 && house.ProducingBuildingTypeIndex == -1);
	house.ConYards.AddItem(&yard);
	house.ProducingBuildingTypeIndex = 4;
	Check("a building being made: 15, kept", house.AI_BaseConstructionUpdate() == 15 && house.ProducingBuildingTypeIndex == 4);
	plan({});
	Check("an empty plan: 15", house.AI_BaseConstructionUpdate() == 15 && house.ProducingBuildingTypeIndex == -1);
	plan({{3, C(0, 0), false, 0}});
	Check("the first node: chosen, 15", house.AI_BaseConstructionUpdate() == 15 && house.ProducingBuildingTypeIndex == 3
		&& house.Base.BaseNodes.Count == 1);

	// A naval node leaves the plan unless NodeLogic_1F0 keeps it.
	plan({{4, C(0, 0), false, 0}, {3, C(0, 0), false, 0}});
	Check("naval: dropped, the next chosen", house.AI_BaseConstructionUpdate() == 15
		&& house.ProducingBuildingTypeIndex == 3 && house.Base.BaseNodes.Count == 1);
	plan({{4, C(0, 0), false, 0}});
	Check("naval, alone: dropped, 15, nothing", house.AI_BaseConstructionUpdate() == 15
		&& house.ProducingBuildingTypeIndex == -1 && house.Base.BaseNodes.Count == 0);
	house.NodeLogic_1F0 = true;
	plan({{4, C(0, 0), false, 0}, {3, C(0, 0), false, 0}});
	Check("naval kept by NodeLogic_1F0", house.AI_BaseConstructionUpdate() == 15
		&& house.ProducingBuildingTypeIndex == 4 && house.Base.BaseNodes.Count == 2);
	house.NodeLogic_1F0 = false;

	// -3: the wall ring (no wall types: only the area grows), 1.
	house.Base.Center = C(6, 6);
	house.Base.BaseAreaX = 4;
	house.Base.BaseAreaY = 4;
	house.Base.BaseAreaWidth = 6;
	house.Base.BaseAreaHeight = 5;
	// (No wall type buildable: the executable reads the null type's index,
	// and it reads the type array at -2 for a -2 node.)
	if constexpr (Fixes::Enabled) {
		plan({{-3, C(0, 0), false, 0}, {3, C(0, 0), false, 0}});
		Check("-3: the walls planned, 1 (fix)", house.AI_BaseConstructionUpdate() == 1
			&& house.ProducingBuildingTypeIndex == -1 && house.Base.BaseNodes.Count == 1
			&& NodeIs(house.Base.BaseNodes.Items[0], 3, 0, 0) && house.Base.BaseAreaWidth == 8);
		// -2: 15, nothing chosen.
		plan({{-2, C(0, 0), false, 0}});
		Check("-2: 15, nothing (fix)", house.AI_BaseConstructionUpdate() == 15
			&& house.ProducingBuildingTypeIndex == -1 && house.Base.BaseNodes.Count == 1);
	}

	// Short of power: the side's plant before the node, 1.
	house.PowerOutput = 10;
	house.PowerDrain = 8;
	plan({{3, C(0, 0), false, 0}});
	Check("short of power: the GDI plant first, 1", house.AI_BaseConstructionUpdate() == 1
		&& house.ProducingBuildingTypeIndex == -1 && house.Base.BaseNodes.Count == 2
		&& NodeIs(house.Base.BaseNodes.Items[0], 0, 0, 0) && NodeIs(house.Base.BaseNodes.Items[1], 3, 0, 0));
	house.SideIndex = 2;
	plan({{3, C(0, 0), false, 0}});
	Check("side 2: the third plant", house.AI_BaseConstructionUpdate() == 1 && NodeIs(house.Base.BaseNodes.Items[0], 6, 0, 0));
	house.SideIndex = 1;
	plan({{3, C(0, 0), false, 0}});
	Check("side 1, the advanced plant needs nothing: it", house.AI_BaseConstructionUpdate() == 1
		&& NodeIs(house.Base.BaseNodes.Items[0], 2, 0, 0));
	// Library Alpha 2 (RockPatch 1.05): side 3 takes [General]
	// FourthPowerPlant= when given; the Soviet choice without it, for
	// another side, or without the library.
	std::strcpy(thirdPlant->ID, "W18MFOUR");
	house.SideIndex = 3;
	plan({{3, C(0, 0), false, 0}});
	Check("side 3: the Soviet choice", house.AI_BaseConstructionUpdate() == 1 && NodeIs(house.Base.BaseNodes.Items[0], 2, 0, 0));
	{
		CCINIClass ini;
		ini.WriteString("General", "FourthPowerPlant", "W18MFOUR");
		Library::Select(Library::Id::Alpha2);
		Library::Alpha2::Read_General(&ini);
		plan({{3, C(0, 0), false, 0}});
		Check("alpha2 side 3: FourthPowerPlant", house.AI_BaseConstructionUpdate() == 1
			&& NodeIs(house.Base.BaseNodes.Items[0], 6, 0, 0));
		house.SideIndex = 1;
		plan({{3, C(0, 0), false, 0}});
		Check("alpha2 side 1: the Soviet choice", house.AI_BaseConstructionUpdate() == 1
			&& NodeIs(house.Base.BaseNodes.Items[0], 2, 0, 0));
		Library::Clear();
	}
	{
		// Library Alpha 8 (RockPatch 1.10): side sections' PowerPlant= and
		// PowerPlants= (Using_the_new_AI_PS.htm); a side past the third
		// takes ThirdPowerPlant, FourthPowerPlant no longer.
		SideClass * const sides[4] = {new SideClass("W18MS0"), new SideClass("W18MS1"),
			new SideClass("W18MS2"), new SideClass("W18MS3")};
		std::strcpy(gdiPlant->ID, "W18MGDI");
		std::strcpy(nodAdvanced->ID, "W18MADV");
		std::strcpy(tower->ID, "W18MTOWR");
		CCINIClass ini;
		ini.WriteString("General", "FourthPowerPlant", "W18MTOWR");
		ini.WriteString("W18MS3", "Hunter", "W18MHUNT");
		Library::Select(Library::Id::Alpha8);
		Library::Read_General(&ini);
		house.SideIndex = 3;
		plan({{3, C(0, 0), false, 0}});
		Check("alpha8 side 3, no keys: ThirdPowerPlant, FourthPowerPlant ignored",
			house.AI_BaseConstructionUpdate() == 1 && NodeIs(house.Base.BaseNodes.Items[0], 6, 0, 0));
		house.SideIndex = 1;
		plan({{3, C(0, 0), false, 0}});
		Check("alpha8 side 1, no keys: the Soviet choice", house.AI_BaseConstructionUpdate() == 1
			&& NodeIs(house.Base.BaseNodes.Items[0], 2, 0, 0));
		Check("alpha8 Hunter=: its side's", std::strcmp(Library::Alpha8::Hunter_Name(3), "W18MHUNT") == 0
			&& Library::Alpha8::Hunter_Name(1)[0] == '\0' && Library::Alpha8::Hunter_Name(9)[0] == '\0');

		CCINIClass own;
		own.WriteString("W18MS1", "PowerPlant", "W18MGDI");
		Library::Read_General(&own);
		plan({{3, C(0, 0), false, 0}});
		Check("alpha8 side 1 PowerPlant=: over the Soviet choice", house.AI_BaseConstructionUpdate() == 1
			&& NodeIs(house.Base.BaseNodes.Items[0], 0, 0, 0));
		Check("alpha8 a read without the key keeps Hunter=",
			std::strcmp(Library::Alpha8::Hunter_Name(3), "W18MHUNT") == 0);

		CCINIClass list;
		list.WriteString("W18MS1", "PowerPlants", "W18MADV, W18MNONE");
		Library::Read_General(&list);
		plan({{3, C(0, 0), false, 0}});
		Check("alpha8 PowerPlants=: the one the house can build", house.AI_BaseConstructionUpdate() == 1
			&& NodeIs(house.Base.BaseNodes.Items[0], 2, 0, 0));
		nodAdvanced->TechLevel = -1;
		plan({{3, C(0, 0), false, 0}});
		Check("alpha8 PowerPlants= none buildable: PowerPlant=", house.AI_BaseConstructionUpdate() == 1
			&& NodeIs(house.Base.BaseNodes.Items[0], 0, 0, 0));
		nodAdvanced->TechLevel = 0;

		CCINIClass two;
		two.WriteString("W18MS1", "PowerPlants", "W18MADV,W18MTOWR");
		Library::Read_General(&two);
		bool advanced = false;
		bool towered = false;
		for (int round = 0; round < 40; ++round) {
			plan({{3, C(0, 0), false, 0}});
			house.AI_BaseConstructionUpdate();
			int const picked = house.Base.BaseNodes.Items[0].BuildingTypeIndex;
			advanced = advanced || picked == 2;
			towered = towered || picked == 7;
		}
		Check("alpha8 PowerPlants= of two: either, by chance", advanced && towered);

		house.SideIndex = 0;
		plan({{3, C(0, 0), false, 0}});
		Check("alpha8 another side's keys: gamemd's choice", house.AI_BaseConstructionUpdate() == 1
			&& NodeIs(house.Base.BaseNodes.Items[0], 0, 0, 0));
		house.SideIndex = 3;
		Library::Clear();
		Library::Select(Library::Id::Alpha7);
		Library::Read_General(&ini);
		Library::Read_General(&own);
		plan({{3, C(0, 0), false, 0}});
		Check("alpha7: FourthPowerPlant still, no side keys", house.AI_BaseConstructionUpdate() == 1
			&& NodeIs(house.Base.BaseNodes.Items[0], 7, 0, 0) && Library::Alpha8::Hunter_Name(3)[0] == '\0');
		house.SideIndex = 1;
		plan({{3, C(0, 0), false, 0}});
		Check("alpha7 side 1: PowerPlant= not read", house.AI_BaseConstructionUpdate() == 1
			&& NodeIs(house.Base.BaseNodes.Items[0], 2, 0, 0));
		// Library Beta 1 (NPatch 1.00): the second side's default is
		// NodRegularPower, gamemd's NodAdvancedPower test gone.
		Library::Clear();
		Library::Select(Library::Id::Beta1);
		Library::Read_General(&ini);
		plan({{3, C(0, 0), false, 0}});
		Check("beta1 side 1, no keys: NodRegularPower", house.AI_BaseConstructionUpdate() == 1
			&& NodeIs(house.Base.BaseNodes.Items[0], 1, 0, 0));
		Library::Read_General(&own);
		plan({{3, C(0, 0), false, 0}});
		Check("beta1 side 1 PowerPlant=: over the default", house.AI_BaseConstructionUpdate() == 1
			&& NodeIs(house.Base.BaseNodes.Items[0], 0, 0, 0));
		house.SideIndex = 3;
		plan({{3, C(0, 0), false, 0}});
		Check("beta1 side 3: ThirdPowerPlant, as Alpha 8", house.AI_BaseConstructionUpdate() == 1
			&& NodeIs(house.Base.BaseNodes.Items[0], 6, 0, 0));
		house.SideIndex = 1;
		Library::Clear();
		gdiPlant->ID[0] = '\0';
		nodAdvanced->ID[0] = '\0';
		tower->ID[0] = '\0';
		for (SideClass * side : sides) {
			delete side;
		}
	}
	thirdPlant->ID[0] = '\0';
	house.SideIndex = 1;
	// The advanced plant needs the factory, which the house has up. Quirk:
	// the list checked holds the buildings, not their types, so the regular
	// plant (a type list would have met it).
	nodAdvanced->Prerequisite.AddItem(3);
	FakeBuilding owned;
	owned.Type = factory;
	house.Buildings.AddItem(&owned);
	plan({{3, C(0, 0), false, 0}});
	Check("side 1, the quirk: the regular plant", house.AI_BaseConstructionUpdate() == 1
		&& NodeIs(house.Base.BaseNodes.Items[0], 1, 0, 0));
	DynamicVectorClass<BuildingTypeClass *> asTypes;
	asTypes.AddItem(factory);
	Check("side 1: with the types the prerequisite is met", house.AllPrerequisitesAvailable(nodAdvanced, asTypes, 1));
	house.Buildings.Clear();
	nodAdvanced->Prerequisite.Clear();
	house.SideIndex = 0;
	// Power left over (PowerSurplus taken off the output): 13 against 20 - 10.
	house.PowerOutput = 20;
	house.PowerSurplus = 10;
	plan({{3, C(0, 0), false, 0}});
	Check("surplus taken off: short", house.AI_BaseConstructionUpdate() == 1 && house.Base.BaseNodes.Count == 2);
	house.PowerSurplus = 0;
	plan({{3, C(0, 0), false, 0}});
	Check("enough power: chosen", house.AI_BaseConstructionUpdate() == 15 && house.ProducingBuildingTypeIndex == 3);
	house.PowerOutput = 10;
	house.IsBeingDrained = true;
	plan({{3, C(0, 0), false, 0}});
	Check("being drained: chosen anyway", house.AI_BaseConstructionUpdate() == 15 && house.ProducingBuildingTypeIndex == 3);
	house.IsBeingDrained = false;
	rules.BuildConst.AddItem(factory);
	plan({{3, C(0, 0), false, 0}});
	Check("a BuildConst type: chosen anyway", house.AI_BaseConstructionUpdate() == 15 && house.ProducingBuildingTypeIndex == 3);
	rules.BuildConst.Clear();
	house.PowerBlackoutTimer.Start(50);
	plan({{3, C(0, 0), false, 0}});
	Check("a power blackout: chosen anyway", house.AI_BaseConstructionUpdate() == 15 && house.ProducingBuildingTypeIndex == 3);
	house.PowerBlackoutTimer = CDTimerClass{};
	house.PowerOutput = 100;

	// An upgrade node: its cell goes when no factory stands there or the
	// factory can take no more.
	plan({{5, C(5, 5), false, 0}});
	Check("upgrade, nothing there: the cell cleared, chosen", house.AI_BaseConstructionUpdate() == 15
		&& house.ProducingBuildingTypeIndex == 5 && NodeIs(house.Base.BaseNodes.Items[0], 5, 0, 0));
	{
		Standing standing(house, factory, 5, 5);
		plan({{5, C(5, 5), false, 0}});
		Check("upgrade, the factory there (PowersUpToLevel 0): kept", house.AI_BaseConstructionUpdate() == 15
			&& NodeIs(house.Base.BaseNodes.Items[0], 5, 5, 5));
		factory->PowersUpToLevel = -1;
		factory->Upgrades = 1;
		standing.Building.UpgradeLevel = 1;
		plan({{5, C(5, 5), false, 0}});
		Check("upgrade, the factory full: cleared", house.AI_BaseConstructionUpdate() == 15
			&& NodeIs(house.Base.BaseNodes.Items[0], 5, 0, 0));
		standing.Building.UpgradeLevel = 0;
		plan({{5, C(5, 5), false, 0}});
		Check("upgrade, room for one: kept", house.AI_BaseConstructionUpdate() == 15
			&& NodeIs(house.Base.BaseNodes.Items[0], 5, 5, 5));
		factory->PowersUpToLevel = 2;
		standing.Building.UpgradeLevel = 1;
		plan({{5, C(5, 5), false, 0}});
		Check("upgrade, a levelled factory already upgraded: cleared", house.AI_BaseConstructionUpdate() == 15
			&& NodeIs(house.Base.BaseNodes.Items[0], 5, 0, 0));
		factory->PowersUpToLevel = 0;
		factory->Upgrades = 0;
		standing.Building.Type = ship;
		plan({{5, C(5, 5), false, 0}});
		Check("upgrade, another type there: cleared", house.AI_BaseConstructionUpdate() == 15
			&& NodeIs(house.Base.BaseNodes.Items[0], 5, 0, 0));
	}

	// A defence gap (-1), 0 percent walls, nothing to plan (no defence
	// types): it leaves, 1; one draw for the wall chance.
	world.Rules.AlliedBaseDefenses.Clear();
	plan({{-1, C(0, 0), false, 0}, {3, C(0, 0), false, 0}});
	Randomizer replay = world.Scenario.Random;
	replay.RandomRanged(0, 99);
	Check("gap, nothing to plan: dropped, 1", house.AI_BaseConstructionUpdate() == 1
		&& house.Base.BaseNodes.Count == 1 && NodeIs(house.Base.BaseNodes.Items[0], 3, 0, 0)
		&& SameGenerator(replay, world.Scenario.Random));
	// A wall tower with no cell, nothing to plan: it and the node after it go.
	plan({{7, C(0, 0), false, 0}, {3, C(0, 0), false, 0}, {0, C(0, 0), false, 0}});
	Check("tower, nothing to plan: two nodes dropped", house.AI_BaseConstructionUpdate() == 1
		&& house.Base.BaseNodes.Count == 1 && NodeIs(house.Base.BaseNodes.Items[0], 0, 0, 0));
	// A wall tower with a cell is a plain building.
	plan({{7, C(4, 4), false, 0}});
	Check("tower with a cell: chosen", house.AI_BaseConstructionUpdate() == 15 && house.ProducingBuildingTypeIndex == 7);
	// A defence planned: it goes on as the chosen building.
	world.Rules.AlliedBaseDefenses.AddItem(tower);
	tower->AntiInfantryValue = 4;
	house.Base.Center = C(6, 6);
	house.Base.BaseAreaX = 0;
	house.Base.BaseAreaY = 0;
	house.Base.BaseAreaWidth = 16;
	house.Base.BaseAreaHeight = 16;
	house.Base.Cells_38.AddItem(C(6, 9));
	plan({{-1, C(0, 0), false, 0}});
	Check("gap planned: the defence chosen at the cell", house.AI_BaseConstructionUpdate() == 15
		&& house.ProducingBuildingTypeIndex == 7 && NodeIs(house.Base.BaseNodes.Items[0], 7, 6, 9)
		&& house.Base.Cells_38.Count == 0);
	tower->AntiInfantryValue = 0;
	world.Rules.AlliedBaseDefenses.Clear();

	// 100 percent walls: the last ProtectWithWall building before the gap
	// gets its ring and the gap leaves.
	for (int i = 0; i < 3; ++i) {
		rules.AIPickWallDefensePercent.Items[i] = 100;
	}
	rules.ConcreteWalls.Clear();
	rules.ConcreteWalls.AddItem(gdiPlant);
	factory->ProtectWithWall = true;
	{
		Standing standing(house, factory, 6, 6);
		plan({{3, C(6, 6), false, 0}, {-1, C(0, 0), false, 0}});
		Check("walls round the factory: 1", house.AI_BaseConstructionUpdate() == 1);
		Check("walls round the factory: eight walls, the gap gone", house.Base.BaseNodes.Count == 9
			&& NodeIs(house.Base.BaseNodes.Items[0], 3, 6, 6) && NodeIs(house.Base.BaseNodes.Items[8], 0, 6, 5));
	}
	factory->ProtectWithWall = false;
	rules.ConcreteWalls.Clear();
	rules.GDIPowerPlant = nullptr;
	rules.NodRegularPower = nullptr;
	rules.NodAdvancedPower = nullptr;
	rules.ThirdPowerPlant = nullptr;
	rules.WallTower = nullptr;
	house.ConYards.Clear();
	house.Base.BaseNodes.Clear();
	Game::IsActive = active;
}

} // namespace

int main()
{
	RulesToTheEnd(); // building types die announcing themselves to the rules
	static World theWorld;
	worldPointer = &theWorld;
	TestScorers();
	TestDefenseValue();
	TestDefenseLists();
	TestFindBuildLocation();
	TestPlanBaseDefense();
	TestPlanBaseWalls();
	TestPlanWallAroundBuilding();
	TestBuildingPick();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
