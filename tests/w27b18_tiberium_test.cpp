// The random-map generator's ore and gems (wave 27, w27b18):
// MapSeedClass::PlaceTiberiumPatch and CreateTiberium.
//
// Expected values by hand from the disassembly. The draws are read off a
// twin of the generator's Randomizer in the executable's order and with
// its constants (0x7ED8C0 then + 1.0 for the tree, 0x7EDA90 for the
// overlay, times 5.0 times 0x7ED898 plus the distance for a queued cell's
// key, the distance through the game's table root Math::sqrt); a twin that
// ends where the generator's does shows the number of draws. The normal
// deviates come from MapSeedGaussian with its uniform source a script
// (u = 0.5 then 0.6: a round answers 0 and keeps a spare of about 2.54,
// which as 127 is out of -100 .. 100 and drawn again), and where a case
// says so a spare set beforehand.
//
// The map is W10a's with W20r's records, every cell a non-blank tile (5)
// but those a case clears, so a patch spreads only where a case lets it.
// The trees (TerrainClass, 0x71BB90) are made outside a game: Unlimbo
// refuses and they stay listed in TerrainClass::Array with their type,
// which the test reads and takes back out. The overlay types are 0x80 that
// are not ore, so a cell with an overlay is never queued again. The cells
// CreateTiberium's cases use are off the map's cell walk (x and y 4 or
// more apart), so a later patch's clearing of +0x3C leaves the marks.
#include "w20r_common.h"

#include "mapseed/mapseedclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

using W20r::Check;
using W20r::CheckIs;

W10a::World * worldPointer = nullptr;
#define world (*worldPointer)

W20r::Grid * records = nullptr;
std::vector<CellClass *> walked;

bool Walked(int x, int y)
{
	for (CellClass * cell : walked) {
		if (cell == &world.At(x, y)) {
			return true;
		}
	}
	return false;
}

CellClass * C(int x, int y)
{
	return &world.At(x, y);
}

RMGCellDataStruct & R(int x, int y)
{
	return records->Records[y * 16 + x];
}

// Every cell bare and non-blank, every record's +0x3C and +0x45 cleared,
// the trees so far taken out.
int treesBefore = 0;

void Clean()
{
	world.Reset();
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			C(x, y)->IsoTileTypeIndex = 5;
		}
	}
	for (int i = 0; i < 18 * 16; ++i) {
		records->Records[i].unknown_3C = 0;
		records->Records[i].unknown_bool_45 = false;
	}
	while (TerrainClass::Array.Count > treesBefore) {
		TerrainClass::Array.RemoveItem(TerrainClass::Array.Count - 1);
	}
}

void Blank(int x, int y)
{
	C(x, y)->IsoTileTypeIndex = 0xFFFF;
}

// The types of the trees made since the last Clean, in order ("TIBTRE01"
// and so on).
std::vector<std::string> Trees()
{
	std::vector<std::string> names;
	for (int i = treesBefore; i < TerrainClass::Array.Count; ++i) {
		names.push_back(TerrainClass::Array.Items[i]->Type->ID);
	}
	return names;
}

std::string Tree(int kind)
{
	char name[16];
	std::snprintf(name, sizeof(name), "TIBTRE0%d", kind);
	return name;
}

using FPU::Chop_Add;
using FPU::Chop_Multiply;

// The generator's draws, read off a twin.
struct Model
{
	Randomizer Twin = MapSeedRandomizer;

	double Raw() { return static_cast<double>(static_cast<unsigned>(Twin.Random())); }
	int Kind()
	{
		int value;
		do {
			value = FPU::Ftol(Chop_Add(Chop_Multiply(Raw(), 6.984919311242392e-10), 1.0));
		} while (static_cast<unsigned>(value) > 3);
		return value;
	}
	int Overlay()
	{
		int value;
		do {
			value = FPU::Ftol(Chop_Multiply(Raw(), 2.793967724496957e-09));
		} while (static_cast<unsigned>(value) > 11);
		return value;
	}
	float Key(int distance2)
	{
		double const jitter = Chop_Multiply(Chop_Multiply(Raw(), 5.0), 2.3283064370807974e-10);
		return FPU::Chop_To_Float(Chop_Add(jitter, Math::sqrt(static_cast<double>(distance2))));
	}
	int Index(int count)
	{
		int value;
		do {
			value = FPU::Ftol(Chop_Multiply(Chop_Multiply(Raw(), static_cast<double>(count)), 2.3283064370807974e-10));
		} while (static_cast<unsigned>(value) > static_cast<unsigned>(count - 1));
		return value;
	}
	// The generator's Randomizer is where the twin is.
	bool Matches()
	{
		Randomizer a = Twin;
		Randomizer b = MapSeedRandomizer;
		return a.Random() == b.Random() && a.Random() == b.Random() && a.Random() == b.Random();
	}
};

bool Overlaid(int x, int y, int overlay, int data)
{
	CellClass const * const cell = C(x, y);
	if (cell->OverlayTypeIndex == overlay && cell->OverlayData == data) {
		return true;
	}
	std::printf("  (%d, %d): overlay %d data %d\n", x, y, cell->OverlayTypeIndex, cell->OverlayData);
	return false;
}

// VERIFIES 0x5A28C0
void TestPlaceTiberiumPatch()
{
	MapSeedClass & seed = MapSeedClass::Instance;

	// A lane of four blank cells from (7, 7) east, 3 of ore: the start
	// cell seeds the patch (a tree), then the lane east, one cell at a
	// time; (10, 7) is queued (marked) but not reached.
	Clean();
	Blank(7, 7);
	Blank(8, 7);
	Blank(9, 7);
	Blank(10, 7);
	R(7, 6).unknown_3C = 99; // a walked record: cleared
	R(0, 0).unknown_3C = 99; // not walked: kept
	{
		Model model;
		int const kind = model.Kind();
		int const first = model.Overlay();
		model.Key(1);
		int const second = model.Overlay();
		model.Key(1);
		int const third = model.Overlay();
		model.Key(1);
		CellStruct const at{7, 7};
		seed.PlaceTiberiumPatch(&at, 3, 42, false);
		Check("lane: one tree of the kind drawn", Trees() == std::vector<std::string>{Tree(kind)});
		Check("lane: three cells of ore", Overlaid(7, 7, 0x66 + first, 0) && Overlaid(8, 7, 0x66 + second, 0)
			&& Overlaid(9, 7, 0x66 + third, 0) && Overlaid(10, 7, -1, 0));
		Check("lane: the four marked", R(7, 7).unknown_3C == 42 && R(8, 7).unknown_3C == 42 && R(9, 7).unknown_3C == 42
			&& R(10, 7).unknown_3C == 42);
		Check("lane: walked records cleared, the others kept", R(7, 6).unknown_3C == 0 && R(0, 0).unknown_3C == 99);
		Check("lane: seven draws", model.Matches());
	}

	// Three cells for 5: the lane runs out; each start again from (7, 7)
	// clears the marks, makes a tree and grows its ore by one.
	Clean();
	Blank(7, 7);
	Blank(8, 7);
	Blank(9, 7);
	{
		Model model;
		int const kind = model.Kind();
		int const first = model.Overlay();
		model.Key(1);
		int const second = model.Overlay();
		model.Key(1);
		int const third = model.Overlay();
		int const kind2 = model.Kind();
		int const kind3 = model.Kind();
		CellStruct const at{7, 7};
		seed.PlaceTiberiumPatch(&at, 5, 7, false);
		Check("again: three trees", Trees() == std::vector<std::string>{Tree(kind), Tree(kind2), Tree(kind3)});
		Check("again: the start cell grown twice, the lane once", Overlaid(7, 7, 0x66 + first, 2)
			&& Overlaid(8, 7, 0x66 + second, 0) && Overlaid(9, 7, 0x66 + third, 0));
		Check("again: the last start's marks only", R(7, 7).unknown_3C == 7 && R(8, 7).unknown_3C == 0
			&& R(9, 7).unknown_3C == 0);
		Check("again: eight draws", model.Matches());
	}

	// Nowhere to go, 50 of ore: ten starts, then it gives up.
	Clean();
	{
		Model model;
		std::vector<std::string> expected{Tree(model.Kind())};
		int const first = model.Overlay();
		for (int i = 0; i < 9; ++i) {
			expected.push_back(Tree(model.Kind()));
		}
		CellStruct const at{7, 7};
		seed.PlaceTiberiumPatch(&at, 50, 3, false);
		Check("ten starts: ten trees", Trees() == expected);
		Check("ten starts: the cell grown nine times", Overlaid(7, 7, 0x66 + first, 9));
		Check("ten starts: the draws", model.Matches());
	}

	// Gems, the start cell kept clear (+0x45): it is passed over but its
	// neighbour queued; the first cell placed seeds the patch (no tree for
	// gems).
	Clean();
	Blank(7, 7);
	Blank(8, 7);
	Blank(9, 7);
	R(7, 7).unknown_bool_45 = true;
	{
		Model model;
		model.Key(1);
		int const first = model.Overlay();
		model.Key(1);
		int const second = model.Overlay();
		CellStruct const at{7, 7};
		seed.PlaceTiberiumPatch(&at, 2, 5, true);
		Check("gems: no tree", Trees().empty());
		Check("gems: the kept cell bare, two of gems", Overlaid(7, 7, -1, 0) && Overlaid(8, 7, 0x1B + first, 0)
			&& Overlaid(9, 7, 0x1B + second, 0));
		Check("gems: the draws", model.Matches());
	}

	// Nothing to place: nothing at all, not even the marks cleared.
	Clean();
	R(7, 6).unknown_3C = 99;
	{
		Model model;
		CellStruct const at{7, 7};
		seed.PlaceTiberiumPatch(&at, 0, 1, false);
		Check("none: nothing", Trees().empty() && Overlaid(7, 7, -1, 0) && R(7, 6).unknown_3C == 99
			&& R(7, 7).unknown_3C == 0 && model.Matches());
	}

	// A 3 x 3 field round (7, 7), 2 of ore: the eight neighbours queued in
	// facing order with their keys; the least key is placed second.
	Clean();
	for (int y = 6; y <= 8; ++y) {
		for (int x = 6; x <= 8; ++x) {
			Blank(x, y);
		}
	}
	{
		Model model;
		int const kind = model.Kind();
		int const first = model.Overlay();
		int best = -1;
		float least = 0.0f;
		for (int facing = 0; facing < 8; ++facing) {
			float const key = model.Key(facing % 2 == 0 ? 1 : 2);
			if (best == -1 || key < least) {
				best = facing;
				least = key;
			}
		}
		int const second = model.Overlay();
		CellStruct const at{7, 7};
		CellStruct const chosen = at + Unsorted::AdjacentCell[best];
		seed.PlaceTiberiumPatch(&at, 2, 9, false);
		Check("field: one tree", Trees() == std::vector<std::string>{Tree(kind)});
		bool others = true;
		for (int y = 6; y <= 8; ++y) {
			for (int x = 6; x <= 8; ++x) {
				bool const placed = (x == 7 && y == 7) || (x == chosen.X && y == chosen.Y);
				others = others && (placed || C(x, y)->OverlayTypeIndex == -1) && R(x, y).unknown_3C == 9;
			}
		}
		Check("field: the start and the least key", Overlaid(7, 7, 0x66 + first, 0)
			&& Overlaid(chosen.X, chosen.Y, 0x66 + second, 0));
		Check("field: the rest bare and marked", others);
		Check("field: eleven draws", model.Matches());
	}
	Clean();
}

int uniformCalls = 0;

double ScriptedUniform()
{
	return uniformCalls++ % 2 == 0 ? 0.5 : 0.6;
}

void Script(bool hasSpare, double spare)
{
	MapSeedGaussian = GaussianRandom(hasSpare, spare, &ScriptedUniform);
	uniformCalls = 0;
}

// A region of the generator (the default constructor: not listed), with
// its starts and spare spots; never deleted.
MapRegionClass * Region(int starts, std::vector<CellStruct> const & spots)
{
	auto * const region = new MapRegionClass;
	region->unknown_20 = starts;
	region->SpareStarts = new DynamicVectorClass<CellStruct>;
	for (CellStruct const & spot : spots) {
		region->SpareStarts->AddItem(spot);
	}
	return region;
}

struct Settings
{
	MapSeedClass & Seed = MapSeedClass::Instance;
	int MapType = Seed.MapType;
	int Resources = Seed.Resources;
	int Tiberium = Seed.Tiberium;
	int Low = Seed.RMGMinimumTiberium;
	int High = Seed.RMGMaximumTiberium;
	GaussianRandom Gaussian = MapSeedGaussian;

	~Settings()
	{
		Seed.MapType = MapType;
		Seed.Resources = Resources;
		Seed.Tiberium = Tiberium;
		Seed.RMGMinimumTiberium = Low;
		Seed.RMGMaximumTiberium = High;
		MapSeedGaussian = Gaussian;
	}
	void Set(int mapType, int resources, int tiberium, int low, int high)
	{
		Seed.MapType = mapType;
		Seed.Resources = resources;
		Seed.Tiberium = tiberium;
		Seed.RMGMinimumTiberium = low;
		Seed.RMGMaximumTiberium = high;
	}
};

bool Ore(int x, int y, int data)
{
	CellClass const * const cell = C(x, y);
	if (cell->OverlayTypeIndex >= 0x66 && cell->OverlayTypeIndex <= 0x71 && cell->OverlayData == data) {
		return true;
	}
	std::printf("  (%d, %d): overlay %d data %d\n", x, y, cell->OverlayTypeIndex, cell->OverlayData);
	return false;
}

bool Gems(int x, int y, int data)
{
	CellClass const * const cell = C(x, y);
	if (cell->OverlayTypeIndex >= 0x1B && cell->OverlayTypeIndex <= 0x26 && cell->OverlayData == data) {
		return true;
	}
	std::printf("  (%d, %d): overlay %d data %d\n", x, y, cell->OverlayTypeIndex, cell->OverlayData);
	return false;
}

// VERIFIES 0x5A23A0
void TestCreateTiberium()
{
	MapSeedClass & seed = MapSeedClass::Instance;
	ScenarioClass & scenario = *ScenarioClass::Instance;
	CellStruct const savedWaypoints[3] = {scenario.Waypoints[0], scenario.Waypoints[1], scenario.Waypoints[2]};

	// Map type 2: the spare spot nearest the start is told apart, but the
	// best distance kept is truncated: (4, 12) at 2.83 keeps 2, so (3, 8)
	// at 2.24 does not beat it. 4 of ore and one start: 2 a spot, the
	// first 3 (the spare deviate 0.02 times 50), gems; the second 2 (a
	// round's 0); the start 500.
	{
		Settings settings;
		settings.Set(2, 0, 50, 4, 4);
		Clean();
		scenario.Waypoints[0] = CellStruct{2, 10};
		MapRegionClass * regions[1] = {Region(1, {{4, 12}, {3, 8}})};
		W10a::LentArray<MapRegionClass *> lent(MapRegionClass::Array, regions, 1);
		Script(true, 0.02);
		Model model;
		model.Overlay();
		std::vector<std::string> trees{Tree(model.Kind())};
		model.Overlay();
		trees.push_back(Tree(model.Kind()));
		trees.push_back(Tree(model.Kind()));
		model.Overlay();
		for (int i = 0; i < 9; ++i) {
			trees.push_back(Tree(model.Kind()));
		}
		seed.CreateTiberium();
		Check("nearest: the first spot gems, 3", Gems(4, 12, 2) && R(4, 12).unknown_3C == 1);
		Check("nearest: the second ore, 2", Ore(3, 8, 1) && R(3, 8).unknown_3C == 2);
		Check("nearest: the start ore, ten starts", Ore(2, 10, 9) && R(2, 10).unknown_3C == 1);
		Check("nearest: the trees", Trees() == trees);
		Check("nearest: the draws", model.Matches() && uniformCalls == 2);
	}

	// Map type 1 with resources 3: no spot told apart, the starts gems. A
	// region without spare spots is passed over and its start not
	// counted: the third region's start is waypoint 1.
	{
		Settings settings;
		settings.Set(1, 3, 50, 2, 2);
		Clean();
		scenario.Waypoints[0] = CellStruct{2, 10};
		scenario.Waypoints[1] = CellStruct{10, 2};
		scenario.Waypoints[2] = CellStruct{12, 4};
		MapRegionClass * none = new MapRegionClass;
		none->unknown_20 = 1;
		MapRegionClass * regions[3] = {Region(1, {{3, 12}}), none, Region(1, {{12, 3}})};
		W10a::LentArray<MapRegionClass *> lent(MapRegionClass::Array, regions, 3);
		Script(false, 0.0);
		Model model;
		std::vector<std::string> trees{Tree(model.Kind())};
		model.Overlay();
		trees.push_back(Tree(model.Kind()));
		model.Overlay();
		trees.push_back(Tree(model.Kind()));
		model.Overlay();
		trees.push_back(Tree(model.Kind()));
		model.Overlay();
		seed.CreateTiberium();
		Check("first: the first region's spot ore, its start gems", Ore(3, 12, 1) && R(3, 12).unknown_3C == 1
			&& Gems(2, 10, 9) && R(2, 10).unknown_3C == 1);
		Check("first: the third region's spot (the spare 127 drawn again)", Ore(12, 3, 1) && R(12, 3).unknown_3C == 2);
		Check("first: the third region's start is waypoint 1", Gems(10, 2, 9) && R(10, 2).unknown_3C == 2);
		Check("first: waypoint 2 untouched", C(12, 4)->OverlayTypeIndex == -1 && R(12, 4).unknown_3C == 0);
		Check("first: the trees", Trees() == trees);
		Check("first: the draws", model.Matches() && uniformCalls == 4);
	}

	// Map type 0 with resources 3, no start: a random cell of the region
	// stands for the starts; the spot nearest it gems. 6 of ore halved
	// (no start counts as half): 1 a spot.
	{
		Settings settings;
		settings.Set(0, 3, 50, 6, 6);
		Clean();
		MapRegionClass * regions[1] = {Region(0, {{3, 11}, {12, 4}})};
		regions[0]->Cells.AddItem(CellStruct{4, 12});
		regions[0]->Cells.AddItem(CellStruct{11, 4});
		W10a::LentArray<MapRegionClass *> lent(MapRegionClass::Array, regions, 1);
		Script(false, 0.0);
		Model model;
		int const pick = model.Index(2);
		std::vector<std::string> trees;
		for (int spot = 0; spot < 2; ++spot) {
			if (spot != pick) {
				trees.push_back(Tree(model.Kind()));
			}
			model.Overlay();
		}
		seed.CreateTiberium();
		bool const firstGems = pick == 0;
		Check("random cell: the spot nearest it gems, the other ore",
			firstGems ? Gems(3, 11, 0) && Ore(12, 4, 0) : Ore(3, 11, 0) && Gems(12, 4, 0));
		Check("random cell: marks 1 and 2", R(3, 11).unknown_3C == 1 && R(12, 4).unknown_3C == 2);
		Check("random cell: one tree", Trees() == trees);
		Check("random cell: the draws", model.Matches());
		regions[0]->Cells.Clear();
	}

	// The deviate's bounds (map type 4, resources 3: no spot told apart;
	// no start: 6 halved, 3 the spot): 2.0 (100) is kept, 2.1 (105) drawn
	// again; -2.0 (-100) is kept and the spot gets nothing, -2.1 drawn
	// again.
	{
		Settings settings;
		settings.Set(4, 3, 50, 6, 6);
		double const spares[4] = {2.0, 2.1, -2.0, -2.1};
		int const data[4] = {9, 2, -1, 2};
		for (int i = 0; i < 4; ++i) {
			Clean();
			MapRegionClass * regions[1] = {Region(0, {{3, 11}})};
			W10a::LentArray<MapRegionClass *> lent(MapRegionClass::Array, regions, 1);
			Script(true, spares[i]);
			seed.CreateTiberium();
			char what[64];
			std::snprintf(what, sizeof(what), "bounds: the spare %.1f", spares[i]);
			Check(what, data[i] < 0 ? C(3, 11)->OverlayTypeIndex == -1 && R(3, 11).unknown_3C == 0 : Ore(3, 11, data[i]));
		}
	}

	// No ore (the rules' range 0 .. 0): no patch at all.
	{
		Settings settings;
		settings.Set(2, 0, 50, 0, 0);
		Clean();
		scenario.Waypoints[0] = CellStruct{2, 10};
		MapRegionClass * regions[1] = {Region(1, {{4, 12}})};
		W10a::LentArray<MapRegionClass *> lent(MapRegionClass::Array, regions, 1);
		Script(false, 0.0);
		Model model;
		seed.CreateTiberium();
		Check("no ore: nothing", C(4, 12)->OverlayTypeIndex == -1 && C(2, 10)->OverlayTypeIndex == -1 && Trees().empty()
			&& model.Matches() && uniformCalls == 0);
	}
	for (int i = 0; i < 3; ++i) {
		scenario.Waypoints[i] = savedWaypoints[i];
	}
	Clean();
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	static W10a::World theWorld;
	worldPointer = &theWorld;
	for (int kind = 1; kind <= 3; ++kind) {
		new TerrainTypeClass(Tree(kind).c_str());
	}
	auto * const plain = new OverlayTypeClass;
	static OverlayTypeClass * overlayItems[0x80];
	for (OverlayTypeClass *& item : overlayItems) {
		item = plain;
	}
	treesBefore = TerrainClass::Array.Count;
	{
		W10a::LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlayItems, 0x80);
		W20r::Grid grid;
		records = &grid;
		walked = W20r::WalkedCells();
		Check("fixture: the lane is walked, the spots are not", Walked(7, 7) && Walked(10, 7) && Walked(7, 6)
			&& !Walked(0, 0) && !Walked(2, 10) && !Walked(4, 12) && !Walked(3, 8) && !Walked(3, 12) && !Walked(10, 2)
			&& !Walked(12, 3) && !Walked(12, 4) && !Walked(3, 11));
		TestPlaceTiberiumPatch();
		TestCreateTiberium();
		records = nullptr;
	}

	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w27b18_tiberium: all passed\n");
	return 0;
}
