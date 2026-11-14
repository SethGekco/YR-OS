// Map position helpers and a house's production hold (wave 11b, middle
// range).
// VERIFIES 0x565520 (MapClass::GetVisibleCoordsFromCell(Point2D *, Point2D const *) const)
// VERIFIES 0x565660 (MapClass::GetVisibleCoordsFromCell(CellStruct *, CellStruct const *) const)
// VERIFIES 0x578640 (MapClass::IsWithinRect)
// VERIFIES 0x578D80 (MapClass::IsCliffTile)
// VERIFIES 0x584030 (MapClass::IsAllWater)
// VERIFIES 0x5862C0 (MapClass::AnyObjectNear)
// VERIFIES 0x4FA910 (HouseClass::Suspend_Production)
//
// Expected values by hand from the disassembly (each worked out in the
// comment above its check). FactoryClass::Suspend, the sidebar's
// GetObjectTabIdx / RepaintSidebar and GetCellFromVisibleCoords are
// separately verified.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "factory/factoryclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "sidebar/sidebarclass.h"

#include <cstdint>
#include <memory>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

bool Same(Point2D const & a, int x, int y)
{
	return a.X == x && a.Y == y;
}

bool Same(CellStruct const & a, int x, int y)
{
	return a.X == x && a.Y == y;
}

// --- 0x565520, 0x565660 -----------------------------------------------------

void TestVisibleCoords()
{
	MapClass & map = MapClass::Instance;
	RectangleStruct const savedMap = map.MapRect;
	RectangleStruct const savedVisible = map.VisibleRect;
	map.VisibleRect = RectangleStruct{-10, -2, 30, 30};
	Point2D out{};
	Point2D in{};

	// Width 4: (5, 3) has diagonal 2, half 1, plus 4 / 2, less -10: 13;
	// row 3 - 4 + 5 + 2 = 6.
	map.MapRect.Width = 4;
	in = Point2D{5, 3};
	Check("visible: (5, 3)", map.GetVisibleCoordsFromCell(&out, &in) == &out && Same(out, 13, 6));
	// (2, 7): diagonal -5, shifted -3 (floor); 9 and 7.
	in = Point2D{2, 7};
	map.GetVisibleCoordsFromCell(&out, &in);
	Check("visible: a negative diagonal is floored", Same(out, 9, 7));
	// And back (GetCellFromVisibleCoords).
	Point2D back{};
	map.GetCellFromVisibleCoords(&back, &out);
	Check("visible: back to the cell", Same(back, 2, 7));
	in = Point2D{5, 3};
	map.GetVisibleCoordsFromCell(&out, &in);
	map.GetCellFromVisibleCoords(&back, &out);
	Check("visible: (5, 3) back", Same(back, 5, 3));

	// Width 5 (odd): (2, 7) has diagonal -4, -2; 5 / 2 = 2; 10 and
	// 7 - 5 + 2 + 2 = 6.
	map.MapRect.Width = 5;
	in = Point2D{2, 7};
	map.GetVisibleCoordsFromCell(&out, &in);
	Check("visible: an odd width adds one to the diagonal", Same(out, 10, 6));
	// Width -3 (odd, negative): (5, 3) diagonal 3, 1; -3 / 2 = -1
	// (truncated); 10 and 3 + 3 + 5 + 2 = 13.
	map.MapRect.Width = -3;
	in = Point2D{5, 3};
	map.GetVisibleCoordsFromCell(&out, &in);
	Check("visible: the width halved toward zero", Same(out, 10, 13));

	// The cell version: the same values, cut to shorts.
	map.MapRect.Width = 4;
	CellStruct cellOut{};
	CellStruct const cellIn{5, 3};
	Check("visible cell: (5, 3)", map.GetVisibleCoordsFromCell(&cellOut, &cellIn) == &cellOut
		&& Same(cellOut, 13, 6));
	CellStruct const negative{2, 7};
	map.GetVisibleCoordsFromCell(&cellOut, &negative);
	Check("visible cell: (2, 7)", Same(cellOut, 9, 7));
	// Row 3 - 4 + 5 + 40000 = 40004, which as a short is -25532.
	map.VisibleRect.Y = -40000;
	map.GetVisibleCoordsFromCell(&cellOut, &cellIn);
	Check("visible cell: the row cut to a short", Same(cellOut, 13, -25532));
	map.GetVisibleCoordsFromCell(&out, &in);
	Check("visible: the point keeps it", Same(out, 13, 40004));

	map.MapRect = savedMap;
	map.VisibleRect = savedVisible;
}

// --- 0x578640 ---------------------------------------------------------------

void TestWithinRect()
{
	world.Reset();
	MapClass & map = MapClass::Instance;
	// Width 4, rect {1, 2, 3, 2}: x + y above 8 + level and at most
	// 14 + level, x - y below 4 and above -2.
	RectangleStruct const rect{1, 2, 3, 2};
	auto inside = [&](int x, int y, bool level) {
		return map.IsWithinRect(rect, CellStruct{static_cast<short>(x), static_cast<short>(y)}, level);
	};
	Check("rect: (5, 5)", inside(5, 5, false));
	Check("rect: (4, 4), the sum 8 is too low", !inside(4, 4, false));
	Check("rect: (7, 7), the sum 14 still in", inside(7, 7, false));
	Check("rect: (8, 7), 15 is out", !inside(8, 7, false));
	Check("rect: (7, 4), x - y 3 in", inside(7, 4, false));
	Check("rect: (8, 4), x - y 4 out", !inside(8, 4, false));
	Check("rect: (5, 6), y - x 1 in", inside(5, 6, false));
	Check("rect: (4, 6), y - x 2 out", !inside(4, 6, false));

	// Level 2 at (5, 5): 10 is not above 10.
	world.At(5, 5).Level = 2;
	Check("rect: a level counts with the check", !inside(5, 5, true) && inside(5, 5, false));
	// (6, 5) at level 2: 11 above 10, in; on a slope (11 below
	// 4 + 4 + 4 + 2 = 14) the level is 3, and 11 is not above 11.
	world.At(6, 5).Level = 2;
	Check("rect: level 2 on flat ground", inside(6, 5, true));
	world.At(6, 5).SlopeIndex = 3;
	Check("rect: one more on a slope near the top", !inside(6, 5, true));
	// Off the map the level comes from InvalidCell, which gets the place.
	MapClass::InvalidCell.Level = 0;
	MapClass::InvalidCell.SlopeIndex = 0;
	Check("rect: off the map", !inside(-1, 300, true) && Same(MapClass::InvalidCell.MapCoords, -1, 300));
	world.Reset();
}

// --- 0x578D80 ---------------------------------------------------------------

void TestCliffTile()
{
	int const saved[6] = {IsometricTileTypeClass::CliffSet, IsometricTileTypeClass::WaterfallEast,
		IsometricTileTypeClass::WaterfallWest, IsometricTileTypeClass::WaterfallSouth,
		IsometricTileTypeClass::WaterfallNorth, IsometricTileTypeClass::CliffRamps};
	IsometricTileTypeClass::CliffSet = 100;
	IsometricTileTypeClass::WaterfallEast = 200;
	IsometricTileTypeClass::WaterfallWest = 210;
	IsometricTileTypeClass::WaterfallSouth = 220;
	IsometricTileTypeClass::WaterfallNorth = 230;
	IsometricTileTypeClass::CliffRamps = 300;
	Check("cliff: the cliff set's 40 tiles", MapClass::IsCliffTile(100, 0) && MapClass::IsCliffTile(139, 2)
		&& !MapClass::IsCliffTile(140, 0) && !MapClass::IsCliffTile(99, 0));
	Check("cliff: a waterfall's middle tiles on every side", MapClass::IsCliffTile(201, 0)
		&& MapClass::IsCliffTile(202, 4) && MapClass::IsCliffTile(231, 2));
	Check("cliff: east ends open on 0 and 4", !MapClass::IsCliffTile(200, 0) && !MapClass::IsCliffTile(203, 4)
		&& MapClass::IsCliffTile(200, 1) && MapClass::IsCliffTile(203, 2) && !MapClass::IsCliffTile(204, 1));
	Check("cliff: west ends open on 1 and 3", !MapClass::IsCliffTile(210, 1) && !MapClass::IsCliffTile(213, 3)
		&& MapClass::IsCliffTile(210, 0) && MapClass::IsCliffTile(213, 4));
	Check("cliff: south ends open on 0 and 1", !MapClass::IsCliffTile(220, 0) && !MapClass::IsCliffTile(223, 1)
		&& MapClass::IsCliffTile(220, 2));
	Check("cliff: north ends open on 2 and 3", !MapClass::IsCliffTile(230, 2) && !MapClass::IsCliffTile(233, 3)
		&& MapClass::IsCliffTile(233, 4) && MapClass::IsCliffTile(230, 0));
	Check("cliff: the 20 ramps", MapClass::IsCliffTile(300, 0) && MapClass::IsCliffTile(319, 3)
		&& !MapClass::IsCliffTile(320, 0) && !MapClass::IsCliffTile(299, 0));
	IsometricTileTypeClass::CliffSet = saved[0];
	IsometricTileTypeClass::WaterfallEast = saved[1];
	IsometricTileTypeClass::WaterfallWest = saved[2];
	IsometricTileTypeClass::WaterfallSouth = saved[3];
	IsometricTileTypeClass::WaterfallNorth = saved[4];
	IsometricTileTypeClass::CliffRamps = saved[5];
}

// --- 0x584030 ---------------------------------------------------------------

void TestAllWater()
{
	world.Reset();
	// Cells x 2..4, y 2..3.
	RectangleStruct const rect{2, 2, 3, 2};
	for (int y = 2; y <= 3; ++y) {
		for (int x = 2; x <= 4; ++x) {
			world.At(x, y).Passability = (x + y) % 2 == 0 ? 4 : 3;
		}
	}
	Check("water: water and beach", MapClass::IsAllWater(rect));
	world.At(4, 3).Passability = 5;
	Check("water: one cell of something else", !MapClass::IsAllWater(rect));
	world.At(4, 3).Passability = 4;
	world.At(5, 3).Passability = 0; // just outside
	Check("water: the cell past the rectangle does not count", MapClass::IsAllWater(rect));
	Check("water: an empty rectangle", MapClass::IsAllWater(RectangleStruct{2, 2, 0, 5})
		&& MapClass::IsAllWater(RectangleStruct{2, 2, 5, 0}));
	// Off the map: InvalidCell's passability, and it gets the place.
	MapClass::InvalidCell.Passability = 4;
	Check("water: off the map is InvalidCell", MapClass::IsAllWater(RectangleStruct{3, -1, 1, 1})
		&& Same(MapClass::InvalidCell.MapCoords, 3, -1));
	MapClass::InvalidCell.Passability = 0;
	Check("water: InvalidCell of other ground", !MapClass::IsAllWater(RectangleStruct{3, -1, 1, 1}));
	world.Reset();
}

// --- 0x5862C0 ---------------------------------------------------------------

void TestObjectNear()
{
	world.Reset();
	ObjectClass * const something = reinterpret_cast<ObjectClass *>(static_cast<std::uintptr_t>(0x1000));
	world.At(7, 5).FirstObject = something;
	CellStruct const center{5, 5};
	Check("near: none within one", !MapClass::AnyObjectNear(center, 1));
	Check("near: one within two", MapClass::AnyObjectNear(center, 2));
	Check("near: radius 0 is the cell itself", MapClass::AnyObjectNear(CellStruct{7, 5}, 0)
		&& !MapClass::AnyObjectNear(center, 0));
	Check("near: a negative radius looks at nothing", !MapClass::AnyObjectNear(CellStruct{7, 5}, -1));
	// Around (0, 0): row -1 and the first column are off the map; the last
	// off-map cell looked at is (-1, 1).
	MapClass::InvalidCell.FirstObject = nullptr;
	Check("near: off the map is InvalidCell", !MapClass::AnyObjectNear(CellStruct{0, 0}, 1)
		&& Same(MapClass::InvalidCell.MapCoords, -1, 1));
	world.At(7, 5).FirstObject = nullptr;
}

// --- 0x4FA910 ---------------------------------------------------------------

void TestSuspendProduction()
{
	world.Reset();
	HouseTypeClass country;
	auto owned = std::make_unique<HouseClass>();
	HouseClass & house = *owned;
	house.Type = &country;
	FactoryClass * const lines[6] = {new FactoryClass, new FactoryClass, new FactoryClass, new FactoryClass,
		new FactoryClass, new FactoryClass};
	house.Primary_ForVehicles = lines[0];
	house.Primary_ForShips = lines[1];
	house.Primary_ForAircraft = lines[2];
	house.Primary_ForInfantry = lines[3];
	house.Primary_ForBuildings = lines[4];
	house.Primary_ForDefenses = lines[5];
	BuildingTypeClass plain;
	BuildingTypeClass defense;
	defense.BuildCat = 5;
	BuildingTypeClass * types[2] = {&plain, &defense};
	LentArray<BuildingTypeClass *> lent(BuildingTypeClass::Array, types, 2);
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = nullptr;

	auto held = [&](int i) { return lines[i]->IsSuspended && lines[i]->IsManual; };
	auto none = [&](int except) {
		bool clear = true;
		for (int i = 0; i < 6; ++i) {
			clear = clear && (i == except || !lines[i]->IsSuspended);
		}
		return clear;
	};
	auto release = [&]() {
		for (FactoryClass * line : lines) {
			line->IsSuspended = false;
			line->IsManual = false;
		}
	};

	// Only a building's index is looked up here (the unit, aircraft and
	// infantry arrays are empty and GetByTypeAndIndex does not bound it), so
	// the other kinds go without one.
	Check("hold: a vehicle", house.Suspend_Production(AbstractType::Unit, -1, false) == 0 && held(0) && none(0));
	release();
	Check("hold: a ship", house.Suspend_Production(AbstractType::UnitType, -1, true) == 0 && held(1) && none(1));
	release();
	Check("hold: an aircraft", house.Suspend_Production(AbstractType::Aircraft, -1, false) == 0 && held(2) && none(2));
	release();
	Check("hold: infantry", house.Suspend_Production(AbstractType::InfantryType, -1, true) == 0 && held(3) && none(3));
	release();
	Check("hold: a building", house.Suspend_Production(AbstractType::BuildingType, 0, false) == 0 && held(4)
		&& none(4));
	release();
	Check("hold: a defense (BuildCat 5)", house.Suspend_Production(AbstractType::Building, 1, false) == 0
		&& held(5) && none(5));
	release();
	Check("hold: no index is no defense", house.Suspend_Production(AbstractType::BuildingType, -1, false) == 0
		&& held(4) && none(4));
	release();
	Check("hold: another kind, 3", house.Suspend_Production(AbstractType::Special, 0, false) == 3 && none(-1));

	// A line already on hold: Suspend refuses, the answer is still 0.
	lines[0]->IsSuspended = true;
	lines[0]->IsManual = false;
	Check("hold: already held, still 0", house.Suspend_Production(AbstractType::Unit, -1, false) == 0
		&& lines[0]->IsSuspended && !lines[0]->IsManual);
	release();
	// No line: 3.
	house.Primary_ForVehicles = nullptr;
	Check("hold: no line, 3", house.Suspend_Production(AbstractType::Unit, -1, false) == 3 && none(-1));
	house.Primary_ForVehicles = lines[0];

	// The player's sidebar: the type's tab (3 for vehicles) is repainted;
	// another house's is not.
	TabClass::Instance.ActiveTabIndex = 3;
	TabClass::Instance.SidebarNeedsRedraw = false;
	TabClass::Instance.Tabs[3].NeedsRedraw = false;
	house.Suspend_Production(AbstractType::Unit, -1, false);
	Check("hold: another house's sidebar left alone", !TabClass::Instance.SidebarNeedsRedraw);
	release();
	HouseClass::CurrentPlayer = &house;
	house.Suspend_Production(AbstractType::Unit, -1, false);
	Check("hold: the player's tab repainted", TabClass::Instance.SidebarNeedsRedraw && TabClass::Instance.Tabs[3].NeedsRedraw);
	TabClass::Instance.SidebarNeedsRedraw = false;
	TabClass::Instance.Tabs[3].NeedsRedraw = false;
	HouseClass::CurrentPlayer = nullptr;
	Check("hold: no line, no repaint", house.Suspend_Production(AbstractType::Special, 0, false) == 3
		&& !TabClass::Instance.SidebarNeedsRedraw);

	HouseClass::CurrentPlayer = savedPlayer;
	house.Primary_ForVehicles = house.Primary_ForShips = house.Primary_ForAircraft = nullptr;
	house.Primary_ForInfantry = house.Primary_ForBuildings = house.Primary_ForDefenses = nullptr;
	for (FactoryClass * line : lines) {
		line->IsSuspended = false;
		delete line;
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	TestVisibleCoords();
	TestWithinRect();
	TestCliffTile();
	TestAllWater();
	TestObjectNear();
	TestSuspendProduction();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
