// VERIFIES 0x47CA80 (CellClass::SetupLAT),
// VERIFIES 0x4818E0 (CellClass::AdjustTiberium),
// VERIFIES 0x4814F0 (CellClass::GetTileVariant),
// VERIFIES 0x487110 (CellClass::CloakGen_AddHouse),
// VERIFIES 0x487130 (CellClass::CloakGen_RemHouse),
// VERIFIES 0x487150 (CellClass::Sensors_AddOfHouse),
// VERIFIES 0x487160 (CellClass::Sensors_RemOfHouse),
// VERIFIES 0x487170 (CellClass::DisguiseSensors_AddOfHouse),
// VERIFIES 0x487180 (CellClass::DisguiseSensors_RemOfHouse),
// VERIFIES 0x455A80 (BuildingClass::DisguiseDetectorActivate),
// VERIFIES 0x455980 (BuildingClass::DisguiseDetectorDeactivate),
// VERIFIES 0x42F260 (BaseClass::MarkNodePlaced),
// VERIFIES 0x48B070 (VectorClass<DamageGroup *> constructor) and
// VERIFIES 0x42DD60 (VectorClass<unsigned short> constructor).
// Expected values worked out by hand from the pseudocode. The 8 x 8
// variant table is checked against the same drawing written out again
// here on a second generator with the same seed, and the random overlay
// against a second generator too.
#include "fakes.h"

#include "base/baseclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"
#include "types/tiberiumclass.h"
#include "unittype/unittypeclass.h"
#include "w12a_typerules.h"

#include <cstdint>
#include <cstdio>
#include <vector>

struct DamageGroup;

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::vector<CellClass *> cells(0x40000, nullptr);

CellClass * Put(CellClass & cell, int x, int y)
{
	cell.MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
	cells[y * 0x200 + x] = &cell;
	return &cell;
}

// A tile type that counts how often its file is asked for (slot 39).
class CountingTile : public IsometricTileTypeClass
{
public:
	SHPStruct * GetImage() const override
	{
		++Asked;
		return nullptr;
	}
	mutable int Asked = 0;
};

// The cell in the middle and its four neighbours: north, east, south, west.
CellClass centre, north, east, south, west;

bool Lat(int centreTile, int n, int e, int s, int w, int expected)
{
	centre.IsoTileTypeIndex = centreTile;
	north.IsoTileTypeIndex = n;
	east.IsoTileTypeIndex = e;
	south.IsoTileTypeIndex = s;
	west.IsoTileTypeIndex = w;
	bool const changed = centre.SetupLAT();
	return centre.IsoTileTypeIndex == expected && changed == (expected != centreTile);
}

bool Ramp(int slope, bool n, bool e, bool s, bool w, int expected)
{
	centre.IsoTileTypeIndex = 265;
	centre.SlopeIndex = static_cast<unsigned char>(slope);
	north.SlopeIndex = n ? 0 : 5;
	east.SlopeIndex = e ? 0 : 5;
	south.SlopeIndex = s ? 0 : 5;
	west.SlopeIndex = w ? 0 : 5;
	centre.SetupLAT();
	bool const ok = centre.IsoTileTypeIndex == expected;
	centre.SlopeIndex = 0;
	return ok;
}

void TestSetupLAT()
{
	using Tile = IsometricTileTypeClass;
	Tile::RoughTile = 10;
	Tile::ClearToRoughLat = 20; // .. 35
	Tile::SandTile = 40;
	Tile::ClearToSandLat = 50;  // .. 65
	Tile::GreenTile = 70;
	Tile::ClearToGreenLat = 80; // .. 95
	Tile::PaveTile = 100;
	Tile::ClearToPaveLat = 110; // .. 125
	Tile::ShorePieces = 130;    // .. 171
	Tile::WaterBridge = 180;    // .. 181
	Tile::MiscPaveTile = 190;   // .. 203
	Tile::Medians = 210;        // .. 223
	Tile::PavedRoads = 230;     // .. 250
	Tile::RampBase = 260;       // .. 279
	Tile::RampSmooth = 290;     // .. 301

	Put(centre, 50, 50);
	Put(north, 50, 49);
	Put(east, 51, 50);
	Put(south, 50, 51);
	Put(west, 49, 50);

	// Rough ground: bit 0 north, 1 east, 2 south, 3 west.
	Check("LAT: rough all around", Lat(10, 10, 10, 10, 10, 10));
	Check("LAT: transitions count as the kind", Lat(10, 20, 35, 27, 10, 10));
	Check("LAT: north and west differ", Lat(10, 0, 10, 10, 0, 20 + 9));
	Check("LAT: the tiles next to the set differ", Lat(10, 19, 36, 10, 10, 20 + 3));
	Check("LAT: a transition back to plain", Lat(29, 10, 10, 10, 10, 10));
	Check("LAT: a transition to another", Lat(29, 10, 10, 0, 10, 20 + 4));
	Check("LAT: all four differ", Lat(10, 1, 2, 3, 4, 20 + 15));
	Check("LAT: another tile is left alone", Lat(9, 0, 0, 0, 0, 9));

	// Sand, green and pavement the same way.
	Check("LAT: sand", Lat(40, 40, 0, 55, 40, 50 + 2));
	Check("LAT: green; shore and water bridge count as green", Lat(70, 150, 181, 85, 70, 70));
	Check("LAT: green; past the shore set", Lat(70, 172, 70, 70, 129, 80 + 9));
	Check("LAT: green; past the water bridge", Lat(70, 70, 182, 179, 70, 80 + 6));
	Check("LAT: pavement; the other paved sets count", Lat(100, 195, 215, 240, 115, 100));
	Check("LAT: pavement; past the paved roads", Lat(100, 251, 100, 100, 100, 110 + 1));
	Check("LAT: pavement; past the medians and misc pave", Lat(100, 100, 224, 204, 189, 110 + 14));

	// A theater without the transition set: sand, green and pavement are
	// skipped, rough is not.
	Tile::ClearToSandLat = -1;
	Check("LAT: no sand set, no change", Lat(40, 0, 0, 0, 0, 40));
	Tile::ClearToSandLat = 50;
	Tile::ClearToGreenLat = -1;
	Check("LAT: no green set, no change", Lat(70, 0, 0, 0, 0, 70));
	Tile::ClearToGreenLat = 80;
	Tile::ClearToPaveLat = -1;
	Check("LAT: no pavement set, no change", Lat(100, 0, 0, 0, 0, 100));
	Tile::ClearToPaveLat = 110;
	Tile::ClearToRoughLat = -1;
	Check("LAT: no rough set, still done", Lat(10, 0, 10, 10, 10, 1 + -1));
	Check("LAT: no rough set, a tile of -1 is taken for the set", Lat(-1, 10, 10, 10, 10, 10));
	Tile::ClearToRoughLat = 20;

	// Ramps: the smooth tile by the flat neighbours across the slope.
	Check("ramp 1: west flat", Ramp(1, false, false, false, true, 290));
	Check("ramp 1: east flat", Ramp(1, false, true, false, false, 291));
	Check("ramp 1: both", Ramp(1, false, true, false, true, 292));
	Check("ramp 1: neither", Ramp(1, true, false, true, false, 260));
	Check("ramp 2: north flat", Ramp(2, true, false, false, false, 293));
	Check("ramp 2: south flat", Ramp(2, false, false, true, false, 294));
	Check("ramp 2: both", Ramp(2, true, false, true, false, 295));
	Check("ramp 2: neither", Ramp(2, false, true, false, true, 261));
	Check("ramp 3: east flat", Ramp(3, false, true, false, false, 296));
	Check("ramp 3: west flat", Ramp(3, false, false, false, true, 297));
	Check("ramp 3: both", Ramp(3, false, true, false, true, 298));
	Check("ramp 3: neither", Ramp(3, true, false, true, false, 262));
	Check("ramp 4: south flat", Ramp(4, false, false, true, false, 299));
	Check("ramp 4: north flat", Ramp(4, true, false, false, false, 300));
	Check("ramp 4: both", Ramp(4, true, false, true, false, 301));
	Check("ramp 4: neither", Ramp(4, false, true, false, true, 263));
	Check("ramp: other slopes take the base tile", Ramp(7, true, true, true, true, 266));
	Check("ramp: a flat cell gets the tile before the set", Ramp(0, true, true, true, true, 259));
	centre.SlopeIndex = 2;
	north.SlopeIndex = 0;
	south.SlopeIndex = 5;
	centre.IsoTileTypeIndex = 301;
	centre.SetupLAT();
	Check("ramp: a smooth tile is fitted too", centre.IsoTileTypeIndex == 293);
	centre.IsoTileTypeIndex = 280;
	Check("ramp: the tile after the base set is not a ramp", !centre.SetupLAT() && centre.IsoTileTypeIndex == 280);
	centre.IsoTileTypeIndex = 302;
	Check("ramp: nor the one after the smooth set", !centre.SetupLAT() && centre.IsoTileTypeIndex == 302);
	centre.SlopeIndex = 0;
	north.SlopeIndex = 0;
	south.SlopeIndex = 0;
	east.SlopeIndex = 0;
	west.SlopeIndex = 0;

	// A tile that changed has its file asked for (slot 39).
	static CountingTile counting;
	static IsometricTileTypeClass plain;
	int const savedCount = Tile::Array.Count;
	while (Tile::Array.Count < 30) {
		Tile::Array.AddItem(&plain);
	}
	Tile::Array.Items[29] = &counting;
	Check("LAT: the new tile is asked for its file", Lat(10, 0, 10, 10, 0, 29) && counting.Asked == 1);
	Check("LAT: nothing changed, nothing asked", Lat(29, 0, 10, 10, 0, 29) && counting.Asked == 1);
	Tile::Array.Count = savedCount;
}

void TestTiberium()
{
	static OverlayTypeClass rock, ore1, ore2, ore3;
	int const savedOverlays = OverlayTypeClass::Array.Count;
	int const base = savedOverlays;
	rock.ArrayIndex = base;
	ore1.ArrayIndex = base + 1;
	ore2.ArrayIndex = base + 2;
	ore3.ArrayIndex = base + 3;
	ore1.Tiberium = ore2.Tiberium = ore3.Tiberium = true;
	for (OverlayTypeClass * type : {&rock, &ore1, &ore2, &ore3}) {
		OverlayTypeClass::Array.AddItem(type);
	}
	static TiberiumClass ore;
	ore.ArrayIndex = 0;
	ore.Value = 25;
	ore.Image = &ore1;
	ore.NumImages = 3;
	ore.NumSlopes = 0;
	ore.NumFrames = 12;
	static TiberiumClass * list[1] = {&ore};
	TiberiumClass ** const savedItems = TiberiumClass::Array.Items;
	int const savedCount = TiberiumClass::Array.Count;
	TiberiumClass::Array.Items = list;
	TiberiumClass::Array.Count = 1;

	static CellClass around[8];
	static CellClass middle;
	Put(middle, 100, 100);
	for (int i = 0; i < 8; ++i) {
		Put(around[i], 100 + Unsorted::AdjacentCell[i].X, 100 + Unsorted::AdjacentCell[i].Y);
		around[i].OverlayTypeIndex = -1;
	}

	middle.OverlayTypeIndex = -1;
	middle.OverlayData = 9;
	Check("AdjustTiberium: no overlay", middle.AdjustTiberium(false) == 0 && middle.OverlayData == 9);
	middle.OverlayTypeIndex = base;
	Check("AdjustTiberium: an overlay that is no ore", middle.AdjustTiberium(false) == 0 && middle.OverlayData == 9);
	middle.OverlayTypeIndex = base + 2;
	Check("AdjustTiberium: alone", middle.AdjustTiberium(false) == 25 && middle.OverlayData == 0);
	around[0].OverlayTypeIndex = base + 1;
	around[3].OverlayTypeIndex = base + 3;
	around[6].OverlayTypeIndex = base + 2;
	around[7].OverlayTypeIndex = base; // rock: not ore
	Check("AdjustTiberium: three neighbours", middle.AdjustTiberium(false) == 125 && middle.OverlayData == 4);
	for (CellClass & cell : around) {
		cell.OverlayTypeIndex = base + 1;
	}
	Check("AdjustTiberium: eight neighbours", middle.AdjustTiberium(false) == 300 && middle.OverlayData == 11);
	ore.NumFrames = 3; // 8 % 3 = 2 -> frame 3
	Check("AdjustTiberium: the count wraps at NumFrames", middle.AdjustTiberium(false) == 100 && middle.OverlayData == 3);
	ore.NumFrames = 12;

	// randomize: the overlay becomes a number drawn between two
	// addresses. One image: the address itself.
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	int const address = static_cast<int>(reinterpret_cast<std::uintptr_t>(&ore1));
	ore.NumImages = 1;
	scenario.Random = Randomizer(99u);
	Check("AdjustTiberium: randomize with one image", middle.AdjustTiberium(true) == 300 && middle.OverlayTypeIndex == address);
	middle.OverlayTypeIndex = base + 1;
	ore.NumImages = 3;
	scenario.Random = Randomizer(99u);
	Randomizer twin(99u);
	int const drawn = twin.RandomRanged(address, static_cast<int>(static_cast<unsigned>(address) + 1400u));
	Check("AdjustTiberium: randomize draws between the addresses", middle.AdjustTiberium(true) == 300
		&& middle.OverlayTypeIndex == drawn);
	ScenarioClass::Instance = savedScenario;

	TiberiumClass::Array.Items = savedItems;
	TiberiumClass::Array.Count = savedCount;
	OverlayTypeClass::Array.Count = savedOverlays;
}

struct HandFile
{
	IsoTileFile Header;
	IsoTileCellImage * Cells[6];
};

void TestVariant()
{
	CellClass cell;
	// Up to four variants: the fixed 4 x 4 table.
	cell.MapCoords = CellStruct{0, 0};
	Check("variant: 0,0", cell.GetTileVariant(0, 4) == 0);
	cell.MapCoords = CellStruct{5, 6};
	Check("variant: 5,6", cell.GetTileVariant(0, 4) == 3);
	cell.MapCoords = CellStruct{3, 1};
	Check("variant: 3,1", cell.GetTileVariant(0, 2) == 0);
	cell.MapCoords = CellStruct{2, 3};
	Check("variant: 2,3", cell.GetTileVariant(0, 1) == 3);
	cell.MapCoords = CellStruct{-1, -2};
	Check("variant: -1,-2", cell.GetTileVariant(0, 4) == 1); // (3, 2): row 2 is 2 3 0 1

	// More than four: the drawn table. The same drawing again here.
	Randomizer::Global = Randomizer(2026u);
	Randomizer twin(2026u);
	int expected[64];
	for (int & entry : expected) {
		entry = -1;
	}
	static int const around[8][2] = {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}};
	for (int i = 0; i < 64; ++i) {
		int value = 0;
		for (int tries = 0; tries < 64; ++tries) {
			value = twin.Random() & 7;
			bool taken = false;
			for (int const * step : around) {
				int at = i + step[1] * 8 + step[0];
				if (at < 0) {
					at += 64;
				}
				if (at >= 64) {
					at -= 64;
				}
				if (expected[at] == value) {
					taken = true;
					break;
				}
			}
			if (!taken) {
				break;
			}
		}
		expected[i] = value;
	}
	CellClass::VariantTableBuilt = false;
	bool same = true;
	bool inRange = true;
	for (int y = 0; y < 8; ++y) {
		for (int x = 0; x < 8; ++x) {
			cell.MapCoords = CellStruct{static_cast<short>(x + 16), static_cast<short>(y + 8)};
			int const got = cell.GetTileVariant(0, 5);
			if (got != expected[x + y * 8]) {
				same = false;
			}
			if (got < 0 || got > 7) {
				inRange = false;
			}
		}
	}
	Check("variant: the drawn table", same && inRange && CellClass::VariantTableBuilt);
	// Drawn once: a different generator state changes nothing.
	Randomizer::Global = Randomizer(7u);
	cell.MapCoords = CellStruct{3, 4};
	Check("variant: the table is drawn once", cell.GetTileVariant(0, 8) == expected[3 + 4 * 8]);

	// A cell that is not the first of its tile: the tile's first cell,
	// in whole tiles.
	static IsometricTileTypeClass tile;
	static HandFile file{};
	file.Header.CellsAcross = 2;
	file.Header.CellsDown = 3;
	int const savedTiles = IsometricTileTypeClass::Array.Count;
	IsometricTileTypeClass::Array.AddItem(&tile);
	int const index = savedTiles;
	cell.MapCoords = CellStruct{10, 20};
	cell.SubTileIndex = 3; // the cell's index within the tile
	Check("variant: no file", cell.GetTileVariant(index, 4) == 0);
	tile.Image = reinterpret_cast<SHPStruct *>(&file);
	// 3 = column 1, row 1: the first cell is (9, 19), tile (4, 6): row 2, column 0.
	Check("variant: within a tile", cell.GetTileVariant(index, 4) == 2);
	cell.MapCoords = CellStruct{-3, 5};
	cell.SubTileIndex = 1; // column 1, row 0: first cell (-4, 5), tile (-2, 1): row 1, column 2
	Check("variant: negative position", cell.GetTileVariant(index, 4) == 1);
	cell.MapCoords = CellStruct{10, 20};
	cell.SubTileIndex = 3;
	Check("variant: within a tile, drawn table", cell.GetTileVariant(index, 5) == expected[4 + 6 * 8]);
	tile.Image = nullptr;
	IsometricTileTypeClass::Array.Count = savedTiles;
}

void TestMarks()
{
	CellClass cell;
	cell.CloakGen_AddHouse(3);
	cell.CloakGen_AddHouse(31);
	Check("CloakGen_AddHouse", cell.CloakedByHouses == 0x80000008u);
	cell.CloakGen_AddHouse(35); // the shift takes the low five bits
	Check("CloakGen_AddHouse: the index wraps at 32", cell.CloakedByHouses == 0x80000008u);
	cell.CloakGen_RemHouse(3);
	Check("CloakGen_RemHouse", cell.CloakedByHouses == 0x80000000u);
	cell.CloakGen_RemHouse(4);
	Check("CloakGen_RemHouse: a bit that is not set", cell.CloakedByHouses == 0x80000000u);

	cell.Sensors_AddOfHouse(0);
	cell.Sensors_AddOfHouse(23);
	cell.Sensors_AddOfHouse(23);
	Check("Sensors_AddOfHouse", cell.SensorsOfHouses[0] == 1 && cell.SensorsOfHouses[23] == 2);
	cell.Sensors_RemOfHouse(23);
	cell.Sensors_RemOfHouse(1);
	Check("Sensors_RemOfHouse", cell.SensorsOfHouses[23] == 1 && cell.SensorsOfHouses[1] == 0xFFFF);
	cell.DisguiseSensors_AddOfHouse(5);
	Check("DisguiseSensors_AddOfHouse", cell.DisguiseSensorsOfHouses[5] == 1 && cell.SensorsOfHouses[5] == 0);
	cell.DisguiseSensors_RemOfHouse(5);
	cell.DisguiseSensors_RemOfHouse(6);
	Check("DisguiseSensors_RemOfHouse", cell.DisguiseSensorsOfHouses[5] == 0 && cell.DisguiseSensorsOfHouses[6] == 0xFFFF);
	// Past the 24 counters nothing is counted under FIX CellSensorsAddBound
	// and its kin (the executable counts in the fields that follow).
	if constexpr (Fixes::Enabled) {
		cell.Sensors_AddOfHouse(24);
		cell.DisguiseSensors_AddOfHouse(24);
		cell.Sensors_RemOfHouse(100);
		cell.DisguiseSensors_RemOfHouse(100);
		Check("the counters end at 24", cell.DisguiseSensorsOfHouses[0] == 0 && cell.BaseSpacerOfHouses == 0);
	}
}

int Counted(int house, int x0, int y0, int x1, int y1)
{
	int sum = 0;
	for (int y = y0; y <= y1; ++y) {
		for (int x = x0; x <= x1; ++x) {
			CellClass const * const cell = cells[y * 0x200 + x];
			if (cell != nullptr) {
				sum += cell->DisguiseSensorsOfHouses[house];
			}
		}
	}
	return sum;
}

void TestDetector()
{
	static CellClass grid[81];
	for (int y = 0; y < 9; ++y) {
		for (int x = 0; x < 9; ++x) {
			Put(grid[y * 9 + x], 200 + x, 200 + y);
		}
	}
	static BuildingTypeClass type;
	type.DetectDisguiseRange = 2;
	static HouseClass owner;
	owner.ArrayIndex = 5;
	FakeBuilding building;
	building.Type = &type;
	building.Owner = &owner;
	building.Health = 100;
	building.HasPower = true;
	building.CurrentMission = Mission::Guard;
	building.Location = CoordStruct{204 * 256 + 128, 204 * 256 + 128, 0};

	// Range 2: offsets -2 .. 1, inside the circle of radius 2: the nine
	// cells with both offsets in -1 .. 1.
	building.DisguiseDetectorActivate(CellStruct{204, 204});
	Check("Activate: nine cells", Counted(5, 200, 200, 208, 208) == 9 && Counted(5, 203, 203, 205, 205) == 9);
	Check("Activate: only the owner's counter", Counted(4, 200, 200, 208, 208) == 0);
	building.HasPower = false;
	building.DisguiseDetectorActivate(CellStruct{204, 204});
	Check("Activate: not without power", Counted(5, 200, 200, 208, 208) == 9);
	building.DisguiseDetectorDeactivate(CellStruct{204, 204});
	Check("Deactivate: also without power", Counted(5, 200, 200, 208, 208) == 0);
	building.HasPower = true;

	// Range 3: offsets -3 .. 2 with x * x + y * y < 9: every offset in
	// -2 .. 2 (the corners are 8), none at -3 (9): 25 cells.
	type.DetectDisguiseRange = 3;
	building.DisguiseDetectorActivate(CellStruct{204, 204});
	Check("Activate: range 3", Counted(5, 200, 200, 208, 208) == 25 && grid[2 * 9 + 2].DisguiseSensorsOfHouses[5] == 1
		&& grid[6 * 9 + 6].DisguiseSensorsOfHouses[5] == 1 && grid[4 * 9 + 1].DisguiseSensorsOfHouses[5] == 0
		&& grid[4 * 9 + 7].DisguiseSensorsOfHouses[5] == 0);
	building.DisguiseDetectorDeactivate(CellStruct{204, 204});
	Check("Deactivate: range 3", Counted(5, 200, 200, 208, 208) == 0);

	// The zero cell means the building's own position (slot 18).
	type.DetectDisguiseRange = 1;
	CoordStruct where;
	building.GetCoords(&where);
	int const cx = where.X / 256;
	int const cy = where.Y / 256;
	building.DisguiseDetectorActivate(CellStruct{0, 0});
	Check("Activate: the building's own cell", cells[cy * 0x200 + cx] != nullptr
		&& cells[cy * 0x200 + cx]->DisguiseSensorsOfHouses[5] == 1 && Counted(5, 200, 200, 208, 208) == 1);
	building.DisguiseDetectorDeactivate(CellStruct{0, 0});
	Check("Deactivate: the building's own cell", Counted(5, 200, 200, 208, 208) == 0);

	// Off the map every cell is the map's stand-in cell.
	unsigned short const before = MapClass::InvalidCell.DisguiseSensorsOfHouses[5];
	type.DetectDisguiseRange = 2;
	building.DisguiseDetectorActivate(CellStruct{400, 400});
	Check("Activate: off the map", static_cast<unsigned short>(MapClass::InvalidCell.DisguiseSensorsOfHouses[5] - before) == 9);
	building.DisguiseDetectorDeactivate(CellStruct{400, 400});
	Check("Deactivate: off the map", MapClass::InvalidCell.DisguiseSensorsOfHouses[5] == before);
}

void TestBase()
{
	static BuildingTypeClass type;
	type.ArrayIndex = 3;
	static UnitTypeClass vehicle;
	static HouseClass owner, stranger;
	BaseClass base;
	base.Owner = &owner;
	BaseNodeClass node;
	node.BuildingTypeIndex = 3;
	node.MapCoords = CellStruct{10, 10};
	node.Attempts = 7;
	base.BaseNodes.AddItem(node);
	node.MapCoords = CellStruct{12, 12};
	base.BaseNodes.AddItem(node);
	node.BuildingTypeIndex = 4;
	node.MapCoords = CellStruct{12, 12};
	base.BaseNodes.AddItem(node);
	BaseNodeClass * const nodes = base.BaseNodes.Items;

	FakeBuilding building;
	building.Type = &type;
	building.Owner = &owner;
	building.Location = CoordStruct{12 * 256 + 128, 12 * 256 + 128, 0};
	base.MarkNodePlaced(&building);
	Check("MarkNodePlaced: the node at the building's cell", !nodes[0].Placed && nodes[1].Placed && nodes[1].Attempts == 0
		&& !nodes[2].Placed && nodes[0].Attempts == 7 && nodes[2].Attempts == 7);
	nodes[1].Placed = false;
	nodes[1].Attempts = 7;

	// No node there, and the type does not unpack: nothing.
	building.Location = CoordStruct{30 * 256, 30 * 256, 0};
	base.MarkNodePlaced(&building);
	Check("MarkNodePlaced: no node at that cell", !nodes[0].Placed && !nodes[1].Placed && !nodes[2].Placed);
	// A type that unpacks into a vehicle takes the first unplaced node of
	// its type.
	type.UndeploysInto = &vehicle;
	base.MarkNodePlaced(&building);
	Check("MarkNodePlaced: a deployed vehicle takes the first free node", nodes[0].Placed && nodes[0].Attempts == 0
		&& !nodes[1].Placed);
	base.MarkNodePlaced(&building);
	Check("MarkNodePlaced: then the next", nodes[1].Placed && nodes[1].Attempts == 0 && !nodes[2].Placed);
	base.MarkNodePlaced(&building);
	Check("MarkNodePlaced: none left of the type", !nodes[2].Placed && nodes[2].Attempts == 7);
	// Another house's building: only the vehicle rule.
	nodes[0].Placed = false;
	nodes[1].Placed = false;
	nodes[1].Attempts = 7;
	building.Owner = &stranger;
	building.Location = CoordStruct{12 * 256 + 128, 12 * 256 + 128, 0};
	base.MarkNodePlaced(&building);
	Check("MarkNodePlaced: another house's building goes by type only", nodes[0].Placed && !nodes[1].Placed);
	type.UndeploysInto = nullptr;
	nodes[0].Placed = false;
	base.MarkNodePlaced(&building);
	Check("MarkNodePlaced: another house's plain building", !nodes[0].Placed && !nodes[1].Placed);
}

template<class T>
void TestVectorConstructor(char const * what)
{
	VectorClass<T> owned(5);
	Check(what, owned.Items != nullptr && owned.Capacity == 5 && owned.IsInitialized && owned.IsAllocated);
	T buffer[3] = {};
	VectorClass<T> borrowed(3, buffer);
	Check(what, borrowed.Items == buffer && borrowed.Capacity == 3 && borrowed.IsInitialized && !borrowed.IsAllocated);
	VectorClass<T> empty(0, buffer);
	Check(what, empty.Items == nullptr && empty.Capacity == 0 && empty.IsInitialized && !empty.IsAllocated);
}

} // namespace

int main()
{
	RulesToTheEnd(); // the overlay types' destructors tell the rules (w12a_typerules.h)
	CellClass ** const oldCells = MapClass::Instance.Cells.Items;
	int const oldCapacity = MapClass::Instance.Cells.Capacity;
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());

	TestSetupLAT();
	TestTiberium();
	TestVariant();
	TestMarks();
	TestDetector();
	TestBase();
	TestVectorConstructor<DamageGroup *>("VectorClass<DamageGroup *>(int, T *)");
	TestVectorConstructor<unsigned short>("VectorClass<unsigned short>(int, T *)");

	MapClass::Instance.Cells.Items = oldCells;
	MapClass::Instance.Cells.Capacity = oldCapacity;

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
