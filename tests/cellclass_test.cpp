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
// (Tile_Is_Green) and VERIFIES 0x40DD70 (AbstractClass::AsTechno).
// Expected values worked out by hand from the pseudocode's ranges. The tile
// set indices are globals; the test sets them.
#include "cell/cellclass.h"

#include "game/globals.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "object/objectclass.h"
#include "tube/tubeclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

class TestObject : public ObjectClass
{
public:
	explicit TestObject(AbstractType kind) : Kind(kind) {}
	AbstractType WhatAmI() const override { return Kind; }
	HouseClass * GetOwningHouse() const override { return nullptr; }
	AbstractType Kind;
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
	{
		CellClass cell;
		cell.IsoTileTypeIndex = 601; // middle of the east waterfall
		Check("waterfall middle is cliff", cell.Tile_Is_Cliff());
		cell.IsoTileTypeIndex = 600; // first tile: cliff unless at height 0 or 4
		cell.Height = 0;
		Check("waterfall east end at height 0", !cell.Tile_Is_Cliff());
		cell.Height = 4;
		Check("waterfall east end at height 4", !cell.Tile_Is_Cliff());
		cell.Height = 2;
		Check("waterfall east end at height 2", cell.Tile_Is_Cliff());
		cell.IsoTileTypeIndex = 603;
		cell.Height = 4;
		Check("waterfall east last at height 4", !cell.Tile_Is_Cliff());
		cell.IsoTileTypeIndex = 613; // west: heights 1 and 3
		cell.Height = 1;
		Check("waterfall west end at height 1", !cell.Tile_Is_Cliff());
		cell.Height = 2;
		Check("waterfall west end at height 2", cell.Tile_Is_Cliff());
		cell.IsoTileTypeIndex = 620; // north: heights 2 and 3
		cell.Height = 3;
		Check("waterfall north end at height 3", !cell.Tile_Is_Cliff());
		cell.Height = 0;
		Check("waterfall north end at height 0", cell.Tile_Is_Cliff());
		cell.IsoTileTypeIndex = 630; // south: heights 0 and 1
		cell.Height = 1;
		Check("waterfall south end at height 1", !cell.Tile_Is_Cliff());
		cell.Height = 5;
		Check("waterfall south end at height 5", cell.Tile_Is_Cliff());
	}
	Sets::CliffSet = -1;
	Check("cliff: no cliff set", !Tile(-1, &CellClass::Tile_Is_Cliff));

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
