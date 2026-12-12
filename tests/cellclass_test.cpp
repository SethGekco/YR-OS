// VERIFIES 0x47C520 (CellClass::GetBuilding), VERIFIES 0x4870D0
// (CellClass::IsSensedByHouse), VERIFIES 0x484AB0 (Tile_Is_Tunnel),
// VERIFIES 0x485060 (Tile_Is_Water), VERIFIES 0x486380 (Tile_Is_Blank),
// VERIFIES 0x4863A0 (Tile_Is_Ramp), VERIFIES 0x4863D0 (Tile_Is_Cliff),
// VERIFIES 0x4865B0 (Tile_Is_Shore), VERIFIES 0x4865D0 (Tile_Is_Wet),
// VERIFIES 0x486650 (Tile_Is_MiscPave), VERIFIES 0x486670 (Tile_Is_Pave),
// VERIFIES 0x4866D0 (Tile_Is_PavedRoad), VERIFIES 0x4866F0
// (Tile_Is_PavedRoadEnd), VERIFIES 0x486730 (Tile_Is_Median),
// VERIFIES 0x486750 (Tile_Is_Bridge), VERIFIES 0x486770 (Tile_Is_WoodBridge),
// VERIFIES 0x486790 (Tile_Is_ClearToSandLAT), VERIFIES 0x4867B0
// (Tile_Is_Green), VERIFIES 0x486900 (Tile_Is_DestroyableCliff),
// VERIFIES 0x40DD70 (AbstractClass::AsTechno), VERIFIES 0x47C4D0
// (FindObjectOfType), VERIFIES 0x47C550 (GetTerrain), VERIFIES 0x47EBA0
// (GetUnit), VERIFIES 0x47EBF0 (GetAircraft), VERIFIES 0x47EC40
// (GetInfantry), VERIFIES 0x481810 (GetNeighbourCell), VERIFIES 0x487690
// (IncreaseShroudCounter), VERIFIES 0x487630 (ReduceShroudCounter),
// VERIFIES 0x4876F0 (Unshroud), VERIFIES 0x487CE0 (RadLevel_Increase),
// VERIFIES 0x487D00 (RadLevel_Decrease), VERIFIES 0x485240 (SetMapCoords),
// VERIFIES 0x487C90 (IsRadiated), VERIFIES 0x487CB0 (GetRadLevel),
// VERIFIES 0x47C3D0 (FindTechnoNearestTo), VERIFIES 0x484F20 (GetTunnel),
// VERIFIES 0x486800 (DrawObjectsCloaked), VERIFIES 0x480510
// (ConnectsToOverlay), VERIFIES 0x486690 (Tile_Is_DirtRoad), VERIFIES 0x486710
// (Tile_Is_PavedRoadSlope) and VERIFIES 0x4867E0 (Tile_Is_NotWater).
// Expected values worked out by hand from the pseudocode's ranges and
// branches. The tile set indices are globals; the test sets them.
#include "alpha2_rail.h"
#include "cell/cellclass.h"
#include "w12a_typerules.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "rules/rulesclass.h"
#include "tube/tubeclass.h"

#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

class TestObject : public FakeTechno
{
public:
	explicit TestObject(AbstractType kind) : Kind(kind) {}
	AbstractType WhatAmI() const override { return Kind; }
	HouseClass * GetOwningHouse() const override { return nullptr; }
	ObjectTypeClass * GetType() const override { return nullptr; }
	AbstractType Kind;
};

// An object with a position and a type, as the techno searches need.
class Placed : public FakeTechno
{
public:
	Placed(AbstractType kind, CoordStruct coords, ObjectTypeClass * type = nullptr)
		: Kind(kind), Coords(coords), Type(type)
	{
		if (kind == AbstractType::Building || kind == AbstractType::Unit || kind == AbstractType::Infantry
			|| kind == AbstractType::Aircraft) {
			AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Techno);
		} else {
			// The double derives from TechnoClass, whose constructor sets
			// the flag; a kind that is no techno (a tree) must not carry it.
			AbstractFlags &= static_cast<unsigned char>(~static_cast<unsigned char>(AbstractFlag::Techno));
		}
	}
	AbstractType WhatAmI() const override { return Kind; }
	HouseClass * GetOwningHouse() const override { return nullptr; }
	ObjectTypeClass * GetType() const override { return Type; }
	CoordStruct * GetCoords(CoordStruct * out) const override
	{
		*out = Coords;
		return out;
	}
	AbstractType Kind;
	CoordStruct Coords;
	ObjectTypeClass * Type;
};

bool Tile(int index, bool (CellClass::*test)() const)
{
	CellClass cell;
	cell.IsoTileTypeIndex = index;
	return (cell.*test)();
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	using Sets = IsometricTileTypeClass;

	// GetBuilding
	{
		TestObject infantry(AbstractType::Infantry);
		TestObject building(AbstractType::Building);
		TestObject unit(AbstractType::Unit);
		infantry.NextObject = &building;
		building.NextObject = &unit;
		CellClass cell;
		cell.FirstObject = &infantry;
		Game::IsActive = true;
		Check("building found down the chain", cell.GetBuilding() == &building);
		cell.FirstObject = &unit;
		Check("no building", cell.GetBuilding() == nullptr);
		cell.FirstObject = &infantry;
		Game::IsActive = false;
		Check("nothing outside a game", cell.GetBuilding() == nullptr);
		Game::IsActive = true;
		cell.FirstObject = nullptr;
		Check("empty cell", cell.GetBuilding() == nullptr);
	}

	// FindObjectOfType and the typed getters, on both chains
	{
		TestObject infantry(AbstractType::Infantry);
		TestObject terrain(AbstractType::Terrain);
		TestObject unit(AbstractType::Unit);
		TestObject aircraft(AbstractType::Aircraft);
		infantry.NextObject = &terrain;
		terrain.NextObject = &unit;
		CellClass cell;
		cell.FirstObject = &infantry;
		cell.AltObject = &aircraft;
		Game::IsActive = true;
		Check("find terrain", cell.FindObjectOfType(AbstractType::Terrain, false) == &terrain);
		Check("find on the bridge", cell.FindObjectOfType(AbstractType::Aircraft, true) == &aircraft);
		Check("find: wrong chain", cell.FindObjectOfType(AbstractType::Aircraft, false) == nullptr);
		Check("GetTerrain", cell.GetTerrain(false) == &terrain);
		Check("GetUnit", cell.GetUnit(false) == &unit);
		Check("GetInfantry", cell.GetInfantry(false) == &infantry);
		Check("GetAircraft on the bridge", cell.GetAircraft(true) == &aircraft);
		Check("GetAircraft on the ground", cell.GetAircraft(false) == nullptr);
		Check("GetUnit on the bridge", cell.GetUnit(true) == nullptr);
		Game::IsActive = false;
		Check("GetTerrain outside a game", cell.GetTerrain(false) == nullptr);
		Game::IsActive = true;
	}

	// GetNeighbourCell: a 512-wide cell array with a few cells placed
	{
		std::vector<CellClass *> cells(0x40000, nullptr);
		MapClass::Instance.Cells.Items = cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
		CellClass centre;
		centre.MapCoords = CellStruct{10, 10};
		CellClass north;
		north.MapCoords = CellStruct{10, 9};
		CellClass southWest;
		southWest.MapCoords = CellStruct{9, 11};
		cells[10 * 0x200 + 10] = &centre;
		cells[9 * 0x200 + 10] = &north;
		cells[11 * 0x200 + 9] = &southWest;
		Check("neighbour north", centre.GetNeighbourCell(FacingType::North) == &north);
		Check("neighbour south-west", centre.GetNeighbourCell(FacingType::SouthWest) == &southWest);
		Check("neighbour missing is InvalidCell", centre.GetNeighbourCell(FacingType::East) == &MapClass::InvalidCell
			&& MapClass::InvalidCell.MapCoords == CellStruct{11, 10});
		Check("quirk: facing 8 gives the cell itself", centre.GetNeighbourCell(FacingType::Count) == &centre);
		Check("quirk: facing None gives the cell itself", centre.GetNeighbourCell(FacingType::None) == &centre);
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}

	// AsTechno
	{
		TestObject unit(AbstractType::Unit);
		TestObject aircraft(AbstractType::Aircraft);
		TestObject building(AbstractType::Building);
		TestObject infantry(AbstractType::Infantry);
		TestObject none(AbstractType::None);
		Check("unit is a techno", AbstractClass::AsTechno(&unit) == &unit);
		Check("aircraft is a techno", AbstractClass::AsTechno(&aircraft) == &aircraft);
		Check("building is a techno", AbstractClass::AsTechno(&building) == &building);
		Check("infantry is a techno", AbstractClass::AsTechno(&infantry) == &infantry);
		Check("other kinds are not", AbstractClass::AsTechno(&none) == nullptr);
		Check("null in, null out", AbstractClass::AsTechno(nullptr) == nullptr);
	}

	// IsSensedByHouse
	{
		CellClass cell;
		cell.SensorsOfHouses[3] = 2;
		Check("sensed", cell.IsSensedByHouse(3));
		Check("not sensed", !cell.IsSensedByHouse(4));
	}

	// Shroud counters
	{
		unsigned const toShroud = static_cast<unsigned>(CellFlag::FlagToShroud);
		unsigned const clear = static_cast<unsigned>(AltCellFlag::Mapped) | static_cast<unsigned>(AltCellFlag::NoFog);
		CellClass cell;
		cell.ShroudCounter = -1;
		cell.GapsCoveringThisCell = 2;
		cell.IncreaseShroudCounter();
		Check("increase from -1 gives 1", cell.ShroudCounter == 1);
		Check("first generator sets FlagToShroud", (cell.Flags & toShroud) != 0);
		cell.Flags = 0;
		cell.IncreaseShroudCounter();
		Check("increase to 2", cell.ShroudCounter == 2 && cell.Flags == 0);
		cell.IncreaseShroudCounter();
		Check("held at the ceiling", cell.ShroudCounter == 2);
		cell.ShroudCounter = 0;
		cell.GapsCoveringThisCell = 0;
		cell.IncreaseShroudCounter();
		Check("ceiling 0 keeps the counter at 0 and sets no flag", cell.ShroudCounter == 0 && cell.Flags == 0);

		cell.ShroudCounter = 3;
		cell.AltFlags = 0;
		cell.ReduceShroudCounter();
		Check("reduce 3 to 2, still covered: no clearing", cell.ShroudCounter == 2 && cell.AltFlags == 0);
		cell.ShroudCounter = 1;
		cell.ReduceShroudCounter();
		Check("quirk: reduce from 1 lands on -1", cell.ShroudCounter == -1);
		Check("last generator clears a cell that was not clear", cell.AltFlags == clear);
		cell.ShroudCounter = 1;
		cell.Flags = toShroud;
		cell.ReduceShroudCounter();
		Check("last generator on a clear cell drops FlagToShroud", cell.Flags == 0 && cell.AltFlags == clear);
		cell.ShroudCounter = 2;
		cell.Flags = toShroud;
		cell.ReduceShroudCounter();
		Check("still covered: FlagToShroud stays", cell.Flags == toShroud);

		cell.AltFlags = 0;
		cell.Flags = 0;
		cell.ShroudCounter = 0;
		cell.Unshroud();
		Check("unshroud clears the cell", cell.AltFlags == clear && cell.Flags == 0);
		cell.ShroudCounter = 1;
		cell.Unshroud();
		Check("unshroud of a covered cell marks it to shroud", (cell.Flags & toShroud) != 0);
	}

	// Radiation
	{
		CellClass cell;
		cell.RadLevel_Increase(2.5);
		cell.RadLevel_Increase(1.25);
		Check("rad level adds", cell.RadLevel == 3.75);
		cell.RadLevel_Decrease(1.0);
		Check("rad level subtracts", cell.RadLevel == 2.75);
		cell.RadLevel_Decrease(10.0);
		Check("rad level stops at zero", cell.RadLevel == 0.0);

		// IsRadiated and GetRadLevel: the cap comes from the rules.
		static RulesClass rules;
		rules.RadLevelMax = 500;
		RulesClass::Instance = &rules;
		Check("not radiated at zero", !cell.IsRadiated());
		cell.RadLevel = 1.0;
		Check("one unit is not radiated", !cell.IsRadiated());
		cell.RadLevel = 1.0001;
		Check("above one is radiated", cell.IsRadiated());
		cell.RadLevel = 123.9;
		Check("rad level truncates", cell.GetRadLevel() == 123);
		cell.RadLevel = 500.0;
		Check("rad level at the cap", cell.GetRadLevel() == 500);
		cell.RadLevel = 7000.5;
		Check("rad level capped", cell.GetRadLevel() == 500);
		cell.RadLevel = -3.7;
		Check("negative rad level truncates toward zero", cell.GetRadLevel() == -3);
		cell.RadLevel = 0.0;
	}

	// SetMapCoords: one dword copied
	{
		CellClass cell;
		cell.SetMapCoords(CoordStruct{0x00050003, 77, 88});
		Check("quirk: X's halves become X and Y", cell.MapCoords == CellStruct{3, 5});
		cell.SetMapCoords(CoordStruct{-1, 0, 0});
		Check("all bits set", cell.MapCoords == CellStruct{-1, -1});
	}

	// Tunnel
	{
		CellClass cell;
		TubeClass::ArrayCount = 3;
		cell.TubeIndex = 2;
		cell.Land = LandType::Tunnel;
		Check("tunnel", cell.Tile_Is_Tunnel());
		cell.TubeIndex = 3;
		Check("tube index past the array", !cell.Tile_Is_Tunnel());
		cell.TubeIndex = -1;
		Check("no tube", !cell.Tile_Is_Tunnel());
		cell.TubeIndex = 0;
		cell.Land = LandType::Clear;
		Check("tube but not tunnel land", !cell.Tile_Is_Tunnel());
	}

	Check("blank 0", Tile(0, &CellClass::Tile_Is_Blank));
	Check("blank 0xFFFF", Tile(0xFFFF, &CellClass::Tile_Is_Blank));
	Check("not blank", !Tile(5, &CellClass::Tile_Is_Blank));

	Sets::WaterSet = 100;
	Check("water first", Tile(100, &CellClass::Tile_Is_Water));
	Check("water last", Tile(113, &CellClass::Tile_Is_Water));
	Check("water before", !Tile(99, &CellClass::Tile_Is_Water));
	Check("water after", !Tile(114, &CellClass::Tile_Is_Water));
	Sets::WaterSet = -1;
	Check("quirk: no water set makes low tiles water", Tile(5, &CellClass::Tile_Is_Water));
	Check("quirk: but only up to 12", !Tile(13, &CellClass::Tile_Is_Water));
	Sets::WaterSet = 100;

	Sets::RampBase = 200;
	Sets::RampSmooth = 300;
	Check("ramp base last", Tile(219, &CellClass::Tile_Is_Ramp));
	Check("ramp base after", !Tile(220, &CellClass::Tile_Is_Ramp));
	Check("ramp smooth last", Tile(311, &CellClass::Tile_Is_Ramp));
	Check("ramp smooth after", !Tile(312, &CellClass::Tile_Is_Ramp));

	Sets::BridgeSet = -1;
	Check("bridge: no set", !Tile(-1, &CellClass::Tile_Is_Bridge));
	Sets::BridgeSet = 400;
	Check("bridge last", Tile(415, &CellClass::Tile_Is_Bridge));
	Check("bridge after", !Tile(416, &CellClass::Tile_Is_Bridge));
	Sets::WoodBridgeSet = -1;
	Check("wood bridge: no set", !Tile(-1, &CellClass::Tile_Is_WoodBridge));
	Sets::WoodBridgeSet = 420;
	Check("wood bridge last", Tile(435, &CellClass::Tile_Is_WoodBridge));
	Check("wood bridge after", !Tile(436, &CellClass::Tile_Is_WoodBridge));

	Sets::ShorePieces = 500;
	Check("shore last", Tile(541, &CellClass::Tile_Is_Shore));
	Check("shore after", !Tile(542, &CellClass::Tile_Is_Shore));

	Sets::WaterfallEast = 600;
	Sets::WaterfallWest = 610;
	Sets::WaterfallNorth = 620;
	Sets::WaterfallSouth = 630;
	Check("wet: shore", Tile(541, &CellClass::Tile_Is_Wet));
	Check("wet: water", Tile(113, &CellClass::Tile_Is_Wet));
	Check("wet: waterfall east", Tile(603, &CellClass::Tile_Is_Wet));
	Check("wet: waterfall west", Tile(610, &CellClass::Tile_Is_Wet));
	Check("wet: waterfall north", Tile(623, &CellClass::Tile_Is_Wet));
	Check("wet: waterfall south", Tile(630, &CellClass::Tile_Is_Wet));
	Check("wet: past a waterfall", !Tile(604, &CellClass::Tile_Is_Wet));
	Check("wet: dry", !Tile(50, &CellClass::Tile_Is_Wet));

	Sets::MiscPaveTile = 700;
	Check("misc pave last", Tile(713, &CellClass::Tile_Is_MiscPave));
	Check("misc pave after", !Tile(714, &CellClass::Tile_Is_MiscPave));
	Sets::PaveTile = 720;
	Check("pave last", Tile(735, &CellClass::Tile_Is_Pave));
	Check("pave after", !Tile(736, &CellClass::Tile_Is_Pave));
	Sets::PavedRoads = 800;
	Check("paved road last", Tile(814, &CellClass::Tile_Is_PavedRoad));
	Check("paved road after", !Tile(815, &CellClass::Tile_Is_PavedRoad));
	Sets::PavedRoadEnds = 820;
	Check("paved road end last", Tile(823, &CellClass::Tile_Is_PavedRoadEnd));
	Check("paved road end after", !Tile(824, &CellClass::Tile_Is_PavedRoadEnd));
	Sets::Medians = 840;
	Check("median last", Tile(853, &CellClass::Tile_Is_Median));
	Check("median after", !Tile(854, &CellClass::Tile_Is_Median));
	Sets::ClearToSandLat = 900;
	Check("clear to sand last", Tile(915, &CellClass::Tile_Is_ClearToSandLAT));
	Check("clear to sand after", !Tile(916, &CellClass::Tile_Is_ClearToSandLAT));
	Sets::GreenTile = 950;
	Sets::ClearToGreenLat = 960;
	Check("green tile", Tile(950, &CellClass::Tile_Is_Green));
	Check("green lat last", Tile(975, &CellClass::Tile_Is_Green));
	Check("green lat after", !Tile(976, &CellClass::Tile_Is_Green));
	Check("not green", !Tile(949, &CellClass::Tile_Is_Green));

	// Cliff
	Sets::CliffSet = 1000;
	Sets::CliffRamps = 1100;
	Sets::WaterCaves = 1200;
	Sets::DestroyableCliffs = 1300;
	Sets::WaterCliffs = 1400;
	Check("cliff last", Tile(1039, &CellClass::Tile_Is_Cliff));
	Check("cliff after", !Tile(1040, &CellClass::Tile_Is_Cliff));
	Check("cliff ramps last", Tile(1119, &CellClass::Tile_Is_Cliff));
	Check("cliff: water caves", Tile(1203, &CellClass::Tile_Is_Cliff));
	Check("cliff: bridge set", Tile(415, &CellClass::Tile_Is_Cliff));
	Check("cliff: wood bridge set", Tile(435, &CellClass::Tile_Is_Cliff));
	Check("cliff: destroyable last", Tile(1301, &CellClass::Tile_Is_Cliff));
	Check("cliff: destroyable after", !Tile(1302, &CellClass::Tile_Is_Cliff));
	Check("cliff: water cliffs last", Tile(1427, &CellClass::Tile_Is_Cliff));
	Check("cliff: water cliffs after", !Tile(1428, &CellClass::Tile_Is_Cliff));
	Check("cliff: plain tile", !Tile(5, &CellClass::Tile_Is_Cliff));
	// Library Alpha 2 (RockPatch 1.05, TrainBridgeSet): the rail bridge
	// set (here at 1500) is a cliff as the other bridge sets are.
	Check("cliff: a rail tile without the library", !Tile(1505, &CellClass::Tile_Is_Cliff));
	Alpha2Rail::Choose(1500);
	Check("cliff alpha2: the rail set first", Tile(1500, &CellClass::Tile_Is_Cliff));
	Check("cliff alpha2: the rail set last", Tile(1515, &CellClass::Tile_Is_Cliff));
	Check("cliff alpha2: after the rail set", !Tile(1516, &CellClass::Tile_Is_Cliff));
	Alpha2Rail::Choose(-1);
	Check("cliff alpha2: no rail set", !Tile(1505, &CellClass::Tile_Is_Cliff));
	Library::Clear();
	Check("destroyable cliff first", Tile(1300, &CellClass::Tile_Is_DestroyableCliff));
	Check("destroyable cliff second", Tile(1301, &CellClass::Tile_Is_DestroyableCliff));
	Check("destroyable cliff third is not", !Tile(1302, &CellClass::Tile_Is_DestroyableCliff));
	Sets::DestroyableCliffs = -2;
	// Quirk: with no set (-2) nothing tests for it, so a tile index of -1
	// (set + 1) passes.
	Check("destroyable cliff: no set", !Tile(0, &CellClass::Tile_Is_DestroyableCliff) && Tile(-1, &CellClass::Tile_Is_DestroyableCliff));
	Sets::DestroyableCliffs = 1300;
	{
		CellClass cell;
		cell.IsoTileTypeIndex = 601; // middle of the east waterfall
		Check("waterfall middle is cliff", cell.Tile_Is_Cliff());
		cell.IsoTileTypeIndex = 600; // first tile: cliff unless at height 0 or 4
		cell.SubTileIndex = 0;
		Check("waterfall east end at height 0", !cell.Tile_Is_Cliff());
		cell.SubTileIndex = 4;
		Check("waterfall east end at height 4", !cell.Tile_Is_Cliff());
		cell.SubTileIndex = 2;
		Check("waterfall east end at height 2", cell.Tile_Is_Cliff());
		cell.IsoTileTypeIndex = 603;
		cell.SubTileIndex = 4;
		Check("waterfall east last at height 4", !cell.Tile_Is_Cliff());
		cell.IsoTileTypeIndex = 613; // west: heights 1 and 3
		cell.SubTileIndex = 1;
		Check("waterfall west end at height 1", !cell.Tile_Is_Cliff());
		cell.SubTileIndex = 2;
		Check("waterfall west end at height 2", cell.Tile_Is_Cliff());
		cell.IsoTileTypeIndex = 620; // north: heights 2 and 3
		cell.SubTileIndex = 3;
		Check("waterfall north end at height 3", !cell.Tile_Is_Cliff());
		cell.SubTileIndex = 0;
		Check("waterfall north end at height 0", cell.Tile_Is_Cliff());
		cell.IsoTileTypeIndex = 630; // south: heights 0 and 1
		cell.SubTileIndex = 1;
		Check("waterfall south end at height 1", !cell.Tile_Is_Cliff());
		cell.SubTileIndex = 5;
		Check("waterfall south end at height 5", cell.Tile_Is_Cliff());
	}
	Sets::CliffSet = -1;
	Check("cliff: no cliff set", !Tile(-1, &CellClass::Tile_Is_Cliff));

	// Dirt roads, paved road slopes, not-water
	Sets::DirtRoadJunction = 2000;
	Sets::DirtRoadCurve = 2100;
	Sets::DirtRoadStraight = 2200;
	Check("dirt road junction last", Tile(2010, &CellClass::Tile_Is_DirtRoad));
	Check("dirt road junction after", !Tile(2011, &CellClass::Tile_Is_DirtRoad));
	Check("dirt road curve last", Tile(2123, &CellClass::Tile_Is_DirtRoad));
	Check("dirt road curve after", !Tile(2124, &CellClass::Tile_Is_DirtRoad));
	Check("dirt road straight first", Tile(2200, &CellClass::Tile_Is_DirtRoad));
	Check("dirt road straight last", Tile(2265, &CellClass::Tile_Is_DirtRoad));
	Check("dirt road straight after", !Tile(2266, &CellClass::Tile_Is_DirtRoad));
	Sets::PavedRoadSlopes = 2300;
	Check("paved road slope last", Tile(2303, &CellClass::Tile_Is_PavedRoadSlope));
	Check("paved road slope after", !Tile(2304, &CellClass::Tile_Is_PavedRoadSlope));
	Check("paved road slope before", !Tile(2299, &CellClass::Tile_Is_PavedRoadSlope));
	Sets::WaterSet = 100;
	Check("not water: dry tile", Tile(99, &CellClass::Tile_Is_NotWater));
	Check("not water: water tile", !Tile(113, &CellClass::Tile_Is_NotWater));
	Check("not water: past the set", Tile(114, &CellClass::Tile_Is_NotWater));
	// Slot 20 of a cell is 0x4867E0: asked through AbstractClass (as
	// TechnoClass::InRange asks its target), a dry cell is on the floor and
	// a water cell is not.
	{
		CellClass cell;
		AbstractClass const & abstract = cell;
		cell.IsoTileTypeIndex = 99;
		Check("on the floor: dry cell through AbstractClass", abstract.IsOnFloor());
		cell.IsoTileTypeIndex = 113;
		Check("on the floor: water cell through AbstractClass", !abstract.IsOnFloor());
	}

	// GetTunnel
	{
		TubeClass * tubes[3] = {reinterpret_cast<TubeClass *>(0x10), reinterpret_cast<TubeClass *>(0x20), reinterpret_cast<TubeClass *>(0x30)};
		TubeClass::ArrayItems = tubes;
		TubeClass::ArrayCount = 3;
		CellClass cell;
		cell.TubeIndex = 1;
		Check("tunnel found", cell.GetTunnel() == tubes[1]);
		cell.TubeIndex = 3;
		Check("tunnel index past the array", cell.GetTunnel() == nullptr);
		cell.TubeIndex = -1;
		Check("no tunnel", cell.GetTunnel() == nullptr);
		TubeClass::ArrayItems = nullptr;
		TubeClass::ArrayCount = 0;
	}

	// DrawObjectsCloaked
	{
		CellClass cell;
		HouseClass::CurrentPlayer = nullptr;
		cell.CloakedByHouses = 1u << 3;
		Check("cloaked: no player", !cell.DrawObjectsCloaked(3));
		HouseClass player;
		player.ArrayIndex = 2;
		HouseClass::CurrentPlayer = &player;
		Check("cloaked: house 3's cloak, player 2 has no sensor", cell.DrawObjectsCloaked(3));
		Check("cloaked: house 1 has no cloak here", !cell.DrawObjectsCloaked(1));
		cell.SensorsOfHouses[2] = 1;
		Check("cloaked: player's sensor sees through", !cell.DrawObjectsCloaked(3));
		cell.CloakedByHouses |= 1u << 2;
		Check("cloaked: the player's own cloak always", cell.DrawObjectsCloaked(2));
		Check("cloaked: house 34 with a sensor here is seen", !cell.DrawObjectsCloaked(34));
		cell.SensorsOfHouses[2] = 0;
		Check("cloaked: the house bit is taken modulo 32 (34 is bit 2)", cell.DrawObjectsCloaked(34));
		HouseClass::CurrentPlayer = nullptr;
	}

	// ConnectsToOverlay
	{
		static RulesClass rules;
		RulesClass::Instance = &rules;
		BuildingTypeClass gateOne;
		BuildingTypeClass gateTwo;
		BuildingTypeClass nodGateOne;
		BuildingTypeClass nodGateTwo;
		BuildingTypeClass tower;
		BuildingTypeClass other;
		rules.GDIGateOne = &gateOne;
		rules.GDIGateTwo = &gateTwo;
		rules.NodGateOne = &nodGateOne;
		rules.NodGateTwo = &nodGateTwo;
		rules.WallTower = &tower;

		CellClass cell;
		cell.OverlayTypeIndex = 5;
		Check("same overlay connects", cell.ConnectsToOverlay(5, 0));
		Check("other overlay does not", !cell.ConnectsToOverlay(6, 0));
		cell.OverlayTypeIndex = -1;
		Check("no overlay on either side", !cell.ConnectsToOverlay(-1, 0));
		cell.OverlayTypeIndex = 0x1A;
		Check("-1 asks for a known wall: 26", cell.ConnectsToOverlay(-1, 0));
		cell.OverlayTypeIndex = 0xF3;
		Check("-1 asks for a known wall: 243", cell.ConnectsToOverlay(-1, 0));
		cell.OverlayTypeIndex = 2;
		Check("-1 asks for a known wall: 2", cell.ConnectsToOverlay(-1, 0));
		cell.OverlayTypeIndex = 7;
		Check("-1 with another overlay", !cell.ConnectsToOverlay(-1, 0));

		Placed gate(AbstractType::Building, CoordStruct{0, 0, 0}, &gateOne);
		gate.Health = 100;
		cell.OverlayTypeIndex = -1;
		cell.FirstObject = &gate;
		Check("gate one joins wall 2 from the east", cell.ConnectsToOverlay(2, 2));
		Check("gate one joins wall 0 from the west", cell.ConnectsToOverlay(0, 6));
		Check("gate one does not join from the north", !cell.ConnectsToOverlay(2, 0));
		Check("gate one does not join wall 26", !cell.ConnectsToOverlay(0x1A, 2));
		gate.Health = 0;
		Check("a dead gate joins nothing", !cell.ConnectsToOverlay(2, 2));
		gate.Health = 1;
		gate.Type = &gateTwo;
		Check("gate two joins from the north", cell.ConnectsToOverlay(2, 0));
		Check("gate two joins from the south", cell.ConnectsToOverlay(0, 4));
		Check("gate two does not join from the east", !cell.ConnectsToOverlay(2, 2));
		gate.Type = &tower;
		Check("wall tower joins from any side", cell.ConnectsToOverlay(2, 1) && cell.ConnectsToOverlay(0, 7));
		Check("wall tower does not join wall 26", !cell.ConnectsToOverlay(0x1A, 2));
		gate.Type = &nodGateOne;
		Check("nod gate one joins wall 26 from the east", cell.ConnectsToOverlay(0x1A, 2));
		Check("nod gate one does not join wall 2", !cell.ConnectsToOverlay(2, 2));
		gate.Type = &nodGateTwo;
		Check("nod gate two joins wall 26 from the south", cell.ConnectsToOverlay(0x1A, 4));
		Check("nod gate two does not join from the east", !cell.ConnectsToOverlay(0x1A, 2));
		gate.Type = &other;
		Check("another building joins nothing", !cell.ConnectsToOverlay(2, 2) && !cell.ConnectsToOverlay(0x1A, 4));
		Placed unit(AbstractType::Unit, CoordStruct{0, 0, 0}, &gateOne);
		unit.Health = 5;
		cell.FirstObject = &unit;
		Check("only buildings count", !cell.ConnectsToOverlay(2, 2));
		Check("wall 5 looks at no buildings", !cell.ConnectsToOverlay(5, 2));
		cell.FirstObject = nullptr;
	}

	// FindTechnoNearestTo: distances between the low coordinate bytes and
	// seven times the point. Point (10, 10) stands for (70, 70).
	{
		Placed near(AbstractType::Unit, CoordStruct{0x100 + 80, 0x200 + 70, 0});   // (80, 70): distance 10
		Placed far(AbstractType::Infantry, CoordStruct{0x300 + 10, 0x100 + 10, 0}); // (10, 10): distance 84
		Placed tree(AbstractType::Terrain, CoordStruct{70, 70, 0});                 // not a techno
		Placed onTop(AbstractType::Aircraft, CoordStruct{70, 71, 0});               // distance 1
		far.NextObject = &tree;
		tree.NextObject = &near;
		near.NextObject = &onTop;
		CellClass cell;
		cell.FirstObject = &far;
		Check("nearest techno", cell.FindTechnoNearestTo(Point2D{10, 10}, false, nullptr) == &onTop);
		Check("nearest techno, one excluded", cell.FindTechnoNearestTo(Point2D{10, 10}, false, &onTop) == &near);
		Check("nothing on the bridge", cell.FindTechnoNearestTo(Point2D{10, 10}, true, nullptr) == nullptr);
		Placed stone(AbstractType::Terrain, CoordStruct{70, 70, 0});
		Placed soldier(AbstractType::Infantry, CoordStruct{72, 70, 0});
		stone.NextObject = &soldier;
		cell.AltObject = &stone;
		Check("a terrain object is not a techno", cell.FindTechnoNearestTo(Point2D{10, 10}, true, nullptr) == &soldier);
		stone.NextObject = nullptr;
		Check("a lone terrain object: nothing", cell.FindTechnoNearestTo(Point2D{10, 10}, true, nullptr) == nullptr);
		// A tie keeps the earlier object (the later must be strictly nearer).
		Placed twinA(AbstractType::Unit, CoordStruct{75, 70, 0});
		Placed twinB(AbstractType::Unit, CoordStruct{65, 70, 0});
		twinA.NextObject = &twinB;
		cell.FirstObject = &twinA;
		Check("a tie keeps the first", cell.FindTechnoNearestTo(Point2D{10, 10}, false, nullptr) == &twinA);
		cell.FirstObject = nullptr;
		cell.AltObject = nullptr;
		Check("empty cell", cell.FindTechnoNearestTo(Point2D{0, 0}, false, nullptr) == nullptr);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
