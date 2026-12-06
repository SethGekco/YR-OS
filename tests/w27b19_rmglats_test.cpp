// The random-map generator's LATs, rocks and trees (wave 27, w27b19):
// MapSeedClass::SetPatchChances, CreateTemperateLATs, CreateRockPatches,
// PlaceTreePatch and LayTilePatch.
//
// Expected values by hand from the disassembly. The chances and sizes are
// worked out with the game's chopping arithmetic (runtime/fpu.h) in the
// executable's order. The draws are read off a twin of the generator's
// Randomizer in the executable's order and with its constants: a mean is
// raw * 0x7EDAD0 + 20.0 (0x7E44C8) drawn again above 40; a roll raw *
// 0x7ED898 compared with fcomp's C0 (a NaN chance passes); a tree kind
// raw * 0x7EDAD8 + 1.0 drawn again above 25; a rock raw * 0x7EDAB0 drawn
// again above 4; an index raw * n * 0x7ED898 drawn again above n - 1 (the
// clumps' MapSeed_RandomRanged(0, n - 1) gives the same); a queued cell's
// key raw * 5.0 * 0x7ED898 plus the distance through the game's table root
// Math::sqrt, as a float. A twin that ends where the generator's does
// shows the number of draws. The normal deviates come from MapSeedGaussian
// with its uniform source a script (u = 0.5 then 0.75: a round answers 0
// and keeps a spare of about 1.67) and a spare set beforehand where a case
// says so.
//
// The map is W10a's with W20r's records and tile sets (shore pieces 40,
// the green tile 200 and its LATs from 3000); rough ground is tile 300
// with LATs from 3300, sand 310 with LATs from 3400, pavement 400 and the
// misc pavement 420. Every cell is a non-blank tile (5) but those a case
// clears. The trees (TerrainClass, 0x71BB90) are made outside a game:
// Unlimbo refuses and they stay listed in TerrainClass::Array with their
// type, which the test reads and takes back out.
#include "w20r_common.h"

#include "mapseed/mapseedclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"

#include <cstdio>
#include <limits>
#include <string>
#include <vector>

namespace {

using W20r::Check;
using W20r::CheckIs;
using FPU::Chop_Add;
using FPU::Chop_Multiply;
using Tiles = IsometricTileTypeClass;

W10a::World * worldPointer = nullptr;
#define world (*worldPointer)

W20r::Grid * records = nullptr;

constexpr int Rough = 300;
constexpr int RoughLat = 3300;
constexpr int Sand = 310;
constexpr int SandLat = 3400;
constexpr int Green = 200;    // W20r's
constexpr int GreenLat = 3000; // W20r's
constexpr int Pave = 400;
constexpr int MiscPave = 420;

double const NaN = std::numeric_limits<double>::quiet_NaN();

CellClass * C(int x, int y)
{
	return &world.At(x, y);
}

RMGCellDataStruct & R(int x, int y)
{
	return records->Records[y * 16 + x];
}

int treesBefore = 0;

void ForCells(void (*what)(CellClass &, int), int value)
{
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			what(*C(x, y), value);
		}
	}
}

void AllTiles(int tile)
{
	ForCells([](CellClass & cell, int value) { cell.IsoTileTypeIndex = value; }, tile);
}

// Every cell bare and non-blank, every record's chances, mark and flags
// cleared, the trees so far taken out.
void Clean()
{
	world.Reset();
	AllTiles(5);
	for (int i = 0; i < 18 * 16; ++i) {
		RMGCellDataStruct & record = records->Records[i];
		record.unknown_18 = 0.0;
		record.unknown_20 = 0.0;
		record.unknown_28 = 0.0;
		record.unknown_3C = 0;
		record.unknown_bool_45 = false;
		record.unknown_bool_47 = false;
	}
	while (TerrainClass::Array.Count > treesBefore) {
		TerrainClass::Array.RemoveItem(TerrainClass::Array.Count - 1);
	}
}

void Blank(int x, int y)
{
	C(x, y)->IsoTileTypeIndex = 0xFFFF;
}

// Every record kept clear (+0x45) but those listed.
void KeepClearBut(std::vector<CellStruct> const & open)
{
	for (int i = 0; i < 18 * 16; ++i) {
		records->Records[i].unknown_bool_45 = true;
	}
	for (CellStruct const at : open) {
		R(at.X, at.Y).unknown_bool_45 = false;
	}
}

// The types of the trees made since the last Clean, in order.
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
	char name[24];
	std::snprintf(name, sizeof(name), "TREE%d%d", kind / 10, kind % 10);
	return name;
}

// The cells (all 256) on `plain` or on its LAT set of 16 from `lat`.
int CountTiles(int plain, int lat)
{
	int count = 0;
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			int const tile = C(x, y)->IsoTileTypeIndex;
			count += tile == plain || (lat <= tile && tile < lat + 16) ? 1 : 0;
		}
	}
	return count;
}

int CountMet()
{
	int count = 0;
	for (int i = 0; i < 18 * 16; ++i) {
		count += records->Records[i].unknown_bool_47 ? 1 : 0;
	}
	return count;
}

int uniformCalls = 0;

double ScriptedUniform()
{
	return uniformCalls++ % 2 == 0 ? 0.5 : 0.75;
}

void Script(bool hasSpare, double spare)
{
	MapSeedGaussian = GaussianRandom(hasSpare, spare, &ScriptedUniform);
	uniformCalls = 0;
}

// The deviates a fresh script gives (the script's counter left as it was).
std::vector<double> ScriptDeviates(int count)
{
	int const calls = uniformCalls;
	GaussianRandom source(false, 0.0, &ScriptedUniform);
	uniformCalls = 0;
	std::vector<double> deviates;
	for (int i = 0; i < count; ++i) {
		deviates.push_back(source.Next());
	}
	uniformCalls = calls;
	return deviates;
}

// The generator's draws, read off a twin.
struct Model
{
	Randomizer Twin = MapSeedRandomizer;

	double Raw() { return static_cast<double>(static_cast<unsigned>(Twin.Random())); }
	double Roll() { return Chop_Multiply(Raw(), 2.3283064370807974e-10); }
	int Mean()
	{
		int value;
		do {
			value = FPU::Ftol(Chop_Add(Chop_Multiply(Raw(), 4.8894435178696745e-09), 20.0));
		} while (static_cast<unsigned>(value) > 40);
		return value;
	}
	int TreeKind()
	{
		int value;
		do {
			value = FPU::Ftol(Chop_Add(Chop_Multiply(Raw(), 5.8207660927019934e-09), 1.0));
		} while (static_cast<unsigned>(value) > 25);
		return value;
	}
	int RockKind()
	{
		int value;
		do {
			value = FPU::Ftol(Chop_Multiply(Raw(), 1.1641532185403987e-09));
		} while (static_cast<unsigned>(value) > 4);
		return value;
	}
	int Index(int count)
	{
		int value;
		do {
			value = FPU::Ftol(Chop_Multiply(Chop_Multiply(Raw(), static_cast<double>(count)), 2.3283064370807974e-10));
		} while (static_cast<unsigned>(value) > static_cast<unsigned>(count - 1));
		return value;
	}
	// A record of the 16 x 16 grid other than one at (0, 0).
	int Record()
	{
		int index;
		do {
			index = Index(256);
		} while (records->Records[index].Coords == CellStruct{0, 0});
		return index;
	}
	float Key(int distance2)
	{
		double const jitter = Chop_Multiply(Chop_Multiply(Raw(), 5.0), 2.3283064370807974e-10);
		return FPU::Chop_To_Float(Chop_Add(jitter, Math::sqrt(static_cast<double>(distance2))));
	}
	void Skip(int count)
	{
		for (int i = 0; i < count; ++i) {
			Raw();
		}
	}
	// The generator's Randomizer is where the twin is.
	bool Matches()
	{
		Randomizer a = Twin;
		Randomizer b = MapSeedRandomizer;
		return a.Random() == b.Random() && a.Random() == b.Random() && a.Random() == b.Random();
	}
};

struct Chances
{
	double R18;
	double R20;
	double R28;
};

void Set(int x, int y, Chances const & chances)
{
	R(x, y).unknown_18 = chances.R18;
	R(x, y).unknown_20 = chances.R20;
	R(x, y).unknown_28 = chances.R28;
}

bool Same(double a, double b)
{
	return a == b || (a != a && b != b);
}

bool Is(int x, int y, Chances const & chances)
{
	RMGCellDataStruct const & record = R(x, y);
	if (Same(record.unknown_18, chances.R18) && Same(record.unknown_20, chances.R20) && Same(record.unknown_28, chances.R28)) {
		return true;
	}
	std::printf("  (%d, %d): +0x18 %.17g +0x20 %.17g +0x28 %.17g\n", x, y, record.unknown_18, record.unknown_20,
		record.unknown_28);
	return false;
}

// VERIFIES 0x5A38C0
void TestSetPatchChances()
{
	MapSeedClass & seed = MapSeedClass::Instance;
	int const savedVegetation = seed.Vegetation;
	seed.Vegetation = 50;
	double const vegetation = Chop_Multiply(50.0, 0.01);
	Chances const plain{Chop_Multiply(0.02, vegetation), 0.005, 0.005};
	Chances const shore{Chop_Multiply(Chop_Multiply(0.02, vegetation), 10.0), 0.0, 0.005};
	Chances const kept{0.7, 0.9, 0.3};

	Clean();
	Set(10, 9, kept);
	Set(10, 10, Chances{0.7, 0.9, NaN});
	C(7, 7)->IsoTileTypeIndex = 40;
	Set(7, 7, Chances{0.1, 0.9, 0.3});
	Set(8, 8, kept);
	seed.SetPatchChances();
	Check("chances: a record at 0: rough 0.02 of the vegetation, sand and green 0.005", Is(9, 9, plain));
	Check("chances: a record with sand already: kept", Is(10, 9, kept));
	Check("chances: a NaN counts as 0 (fcomp's C3)", Is(10, 10, plain));
	Check("chances: a walked cell outside the generator's map: by its record too", Is(14, 14, plain));
	Check("chances: a record no walked cell has: untouched", Is(0, 0, Chances{0.0, 0.0, 0.0}));
	Check("chances: a shore cell: ten times the rough chance, no green, sand 0.005", Is(7, 7, shore));
	Check("chances: in the shore's square: its own chances only (the shore's record is written)", Is(8, 8, kept));

	// The 5 x 5 square round (7, 7): the shore's record is written once any
	// of its cells is inside the generator's map.
	struct Window
	{
		int Width;
		int Limit;
		bool Written;
		char const * What;
	};
	Window const windows[] = {
		{17, 26, true, "chances, square: (9, 9) has x + y above MapWidth 17"},
		{18, 26, false, "chances, square: no x + y above MapWidth 18"},
		{4, 10, true, "chances, square: (5, 5) has x + y within MapLimit 10"},
		{4, 9, false, "chances, square: no x + y within MapLimit 9"},
		{1, 26, true, "chances, square: x - y and y - x below MapWidth 1 (x == y)"},
		{0, 26, false, "chances, square: x - y and y - x never both below 0"},
	};
	int const savedWidth = RMG::MapWidth;
	int const savedLimit = RMG::MapLimit;
	for (Window const & window : windows) {
		Clean();
		C(7, 7)->IsoTileTypeIndex = 81; // the last shore piece
		Set(7, 7, Chances{0.1, 0.9, 0.3});
		RMG::MapWidth = window.Width;
		RMG::MapLimit = window.Limit;
		seed.SetPatchChances();
		RMG::MapWidth = savedWidth;
		RMG::MapLimit = savedLimit;
		Check(window.What, Is(7, 7, window.Written ? shore : Chances{0.1, 0.9, 0.3}));
	}
	seed.Vegetation = savedVegetation;
}

bool Laid(int x, int y)
{
	return C(x, y)->IsoTileTypeIndex == Rough;
}

// VERIFIES 0x5A4B60
void TestLayTilePatch()
{
	MapSeedClass & seed = MapSeedClass::Instance;

	// A lane east of (7, 7) (itself not blank: the start is laid anyway),
	// a patch of 3: (10, 7) queued and marked, not laid.
	Clean();
	Blank(8, 7);
	Blank(9, 7);
	Blank(10, 7);
	C(7, 7)->SubTileIndex = 3;
	{
		Model model;
		model.Key(1);
		model.Key(4);
		model.Key(9);
		seed.LayTilePatch(C(7, 7), Rough, 3, 42, false);
		Check("tile patch, lane: the start and the next two laid", Laid(7, 7) && Laid(8, 7) && Laid(9, 7)
			&& C(10, 7)->IsoTileTypeIndex == 0xFFFF);
		Check("tile patch, lane: only the tile written", C(7, 7)->SubTileIndex == 3);
		Check("tile patch, lane: the four marked", R(7, 7).unknown_3C == 42 && R(8, 7).unknown_3C == 42
			&& R(9, 7).unknown_3C == 42 && R(10, 7).unknown_3C == 42 && R(11, 7).unknown_3C == 0 && R(7, 6).unknown_3C == 0);
		Check("tile patch, lane: three keys drawn", model.Matches());
	}

	// A fork: east and south of (7, 7), a patch of 2: the smaller key.
	Clean();
	Blank(8, 7);
	Blank(7, 8);
	{
		Model model;
		float const east = model.Key(1);
		float const south = model.Key(1);
		seed.LayTilePatch(C(7, 7), Rough, 2, 5, false);
		// The heap: south does not pass east unless its key is smaller.
		bool const eastFirst = !(east > south);
		Check("tile patch, fork: the smaller key laid", eastFirst ? Laid(8, 7) && !Laid(7, 8) : Laid(7, 8) && !Laid(8, 7));
		Check("tile patch, fork: both marked", R(8, 7).unknown_3C == 5 && R(7, 8).unknown_3C == 5);
		Check("tile patch, fork: two keys", model.Matches());
	}

	// What stops a neighbour: its slope, an overlay, an object, this
	// patch's mark, ground other than blank (pavement too unless paved);
	// another patch's mark does not.
	int object = 0;
	auto blockers = [&object] {
		Clean();
		for (int k = 0; k < 8; ++k) {
			CellStruct const at = CellStruct{7, 7} + Unsorted::AdjacentCell[k];
			Blank(at.X, at.Y);
		}
		C(7, 6)->SlopeIndex = 1;                                    // north
		C(8, 6)->OverlayTypeIndex = 3;                              // north east
		C(8, 7)->FirstObject = reinterpret_cast<ObjectClass *>(&object); // east
		R(8, 8).unknown_3C = 7;                                     // south east: this patch's mark
		R(7, 8).unknown_3C = 6;                                     // south: another's
		C(6, 8)->IsoTileTypeIndex = Pave;                           // south west
		C(6, 7)->IsoTileTypeIndex = MiscPave;                       // west
	};
	blockers();
	{
		Model model;
		model.Key(1); // south
		model.Key(2); // north west
		seed.LayTilePatch(C(7, 7), Rough, 9, 7, false);
		Check("tile patch, blocked: south and north west laid", Laid(7, 7) && Laid(7, 8) && Laid(6, 6));
		Check("tile patch, blocked: the others not", !Laid(7, 6) && !Laid(8, 6) && !Laid(8, 7) && !Laid(8, 8)
			&& C(6, 8)->IsoTileTypeIndex == Pave && C(6, 7)->IsoTileTypeIndex == MiscPave);
		Check("tile patch, blocked: marks", R(7, 8).unknown_3C == 7 && R(6, 6).unknown_3C == 7 && R(7, 6).unknown_3C == 0
			&& R(8, 6).unknown_3C == 0 && R(8, 7).unknown_3C == 0 && R(6, 8).unknown_3C == 0 && R(6, 7).unknown_3C == 0);
		Check("tile patch, blocked: two keys", model.Matches());
	}
	C(8, 7)->FirstObject = nullptr;
	blockers();
	{
		Model model;
		model.Key(1); // south
		model.Key(2); // south west
		model.Key(1); // west
		model.Key(2); // north west
		seed.LayTilePatch(C(7, 7), Rough, 9, 7, true);
		Check("tile patch, paved: both pavements walked too", Laid(7, 7) && Laid(7, 8) && Laid(6, 8) && Laid(6, 7)
			&& Laid(6, 6) && !Laid(7, 6) && !Laid(8, 6) && !Laid(8, 7) && !Laid(8, 8));
		Check("tile patch, paved: four keys", model.Matches());
	}
	C(8, 7)->FirstObject = nullptr;

	// At the generator's map's corner (1, 4): only north east, east and
	// south east are inside.
	Clean();
	CellStruct const around[8] = {{2, 3}, {2, 4}, {2, 5}, {0, 4}, {1, 3}, {0, 3}, {0, 5}, {1, 5}};
	for (CellStruct const at : around) {
		Blank(at.X, at.Y);
	}
	{
		Model model;
		model.Key(2);
		model.Key(1);
		model.Key(2);
		seed.LayTilePatch(C(1, 4), Rough, 2, 8, false);
		bool outsideUntouched = true;
		for (int i = 3; i < 8; ++i) {
			outsideUntouched = outsideUntouched && R(around[i].X, around[i].Y).unknown_3C == 0
				&& C(around[i].X, around[i].Y)->IsoTileTypeIndex == 0xFFFF;
		}
		Check("tile patch, corner: the three inside marked", R(2, 3).unknown_3C == 8 && R(2, 4).unknown_3C == 8
			&& R(2, 5).unknown_3C == 8);
		Check("tile patch, corner: outside neither marked nor laid", outsideUntouched);
		Check("tile patch, corner: three keys", model.Matches());
	}

	if constexpr (Fixes::Enabled) {
		// FIX MapSeedPatchNoNodes: a size of 0 marks the start, lays nothing.
		Clean();
		Blank(8, 7);
		Model model;
		seed.LayTilePatch(C(7, 7), Rough, 0, 9, false);
		Check("tile patch, size 0 (Fixes): the start marked, nothing laid", R(7, 7).unknown_3C == 9
			&& C(7, 7)->IsoTileTypeIndex == 5 && R(8, 7).unknown_3C == 0 && model.Matches());
	}
	Clean();
}

// VERIFIES 0x5A45E0
void TestPlaceTreePatch()
{
	MapSeedClass & seed = MapSeedClass::Instance;

	// Density 1.0, two trees: on (7, 7), then on (8, 7); (9, 7) was met
	// before (+0x47) and is not queued.
	Clean();
	Blank(7, 7);
	Blank(8, 7);
	Blank(9, 7);
	KeepClearBut({{7, 7}, {8, 7}, {9, 7}});
	R(9, 7).unknown_bool_47 = true;
	{
		Model model;
		std::vector<std::string> expected;
		if (!(model.Roll() >= 1.0)) {
			expected.push_back(Tree(model.TreeKind()));
		}
		model.Key(1);
		if (!(model.Roll() >= 1.0)) {
			expected.push_back(Tree(model.TreeKind()));
		}
		int const planted = seed.PlaceTreePatch(C(7, 7), 2, 1.0);
		Check("trees, density 1: the fixture's rolls pass", expected.size() == 2);
		CheckIs("trees, density 1: two planted", planted, 2);
		Check("trees, density 1: their kinds", Trees() == expected);
		Check("trees, density 1: the start and its neighbour met", R(7, 7).unknown_bool_47 && R(8, 7).unknown_bool_47);
		Check("trees, density 1: the draws", model.Matches());
	}

	// Density 0: a roll for each clear cell, no tree, the lane walked out.
	Clean();
	Blank(7, 7);
	Blank(8, 7);
	Blank(9, 7);
	KeepClearBut({{7, 7}, {8, 7}, {9, 7}});
	{
		Model model;
		model.Roll();
		model.Key(1);
		model.Roll();
		model.Key(4);
		model.Roll();
		int const planted = seed.PlaceTreePatch(C(7, 7), 5, 0.0);
		CheckIs("trees, density 0: none", planted, 0);
		Check("trees, density 0: no tree made", Trees().empty());
		Check("trees, density 0: the lane met", R(7, 7).unknown_bool_47 && R(8, 7).unknown_bool_47 && R(9, 7).unknown_bool_47);
		Check("trees, density 0: three rolls, two keys", model.Matches());
	}

	// A NaN density passes every roll (fcomp's C0); one tree is enough:
	// (8, 7) is queued but not rolled, (9, 7) not reached.
	Clean();
	Blank(7, 7);
	Blank(8, 7);
	Blank(9, 7);
	KeepClearBut({{7, 7}, {8, 7}, {9, 7}});
	{
		Model model;
		model.Roll();
		std::vector<std::string> const expected{Tree(model.TreeKind())};
		model.Key(1);
		int const planted = seed.PlaceTreePatch(C(7, 7), 1, NaN);
		CheckIs("trees, NaN density: one", planted, 1);
		Check("trees, NaN density: its kind", Trees() == expected);
		Check("trees, NaN density: (9, 7) not reached", R(8, 7).unknown_bool_47 && !R(9, 7).unknown_bool_47);
		Check("trees, NaN density: the draws", model.Matches());
	}

	// No roll on rock ground, under an object, on an overlay or off blank
	// ground; the walk goes on through them.
	Clean();
	Blank(7, 7);
	Blank(8, 7);
	Blank(9, 7);
	KeepClearBut({{7, 7}, {8, 7}, {9, 7}, {10, 7}});
	int object = 0;
	C(7, 7)->Land = LandType::Rock;
	C(8, 7)->FirstObject = reinterpret_cast<ObjectClass *>(&object);
	C(9, 7)->OverlayTypeIndex = 3;
	{
		Model model;
		model.Key(1);
		model.Key(4);
		model.Key(9);
		int const planted = seed.PlaceTreePatch(C(7, 7), 1, 1.0);
		CheckIs("trees, no ground for one: none", planted, 0);
		Check("trees, no ground for one: no tree made", Trees().empty());
		Check("trees, no ground for one: keys only", model.Matches());
	}
	C(8, 7)->FirstObject = nullptr;

	// One tree wanted: 25 nodes; with no clear cell the walk stops when
	// they are used, 24 queued after the start.
	Clean();
	{
		Model model;
		model.Skip(24);
		int const planted = seed.PlaceTreePatch(C(7, 7), 1, 1.0);
		CheckIs("trees, the nodes run out: none", planted, 0);
		CheckIs("trees, the nodes run out: 25 records met", CountMet(), 25);
		Check("trees, the nodes run out: 24 keys", model.Matches());
	}
	Clean();
}

// The draws of a clump search when no cell is blank: 201 records counted,
// then (0, 0).
void NoBlankClump(Model & model)
{
	for (int counted = 0; counted <= 200; ++counted) {
		model.Record();
	}
}

int TreeCount(int width, int vegetation, int maxTrees)
{
	double const scale = Chop_Add(Chop_Multiply(static_cast<double>(width), 0.1), 0.7);
	double const share = Chop_Multiply(static_cast<double>(vegetation), 0.01);
	return FPU::Ftol(Chop_Multiply(Chop_Multiply(scale, share), static_cast<double>(maxTrees)));
}

// A seed whose twin passes `wanted`.
template<class Wanted>
unsigned PickSeed(Wanted wanted)
{
	for (unsigned seedValue = 1; seedValue < 1000; ++seedValue) {
		MapSeedRandomizer = Randomizer(seedValue);
		Model model;
		if (wanted(model)) {
			return seedValue;
		}
	}
	return 0;
}

// VERIFIES 0x5A3AE0
void TestCreateTemperateLATs()
{
	MapSeedClass & seed = MapSeedClass::Instance;
	seed.MaxTrees = 0;
	unsigned const meanSeed = PickSeed([](Model & model) {
		int const a = model.Mean();
		int const b = model.Mean();
		int const c = model.Mean();
		return a != b && b != c && a != c;
	});
	Check("LATs: the fixture's three means differ", meanSeed != 0);

	// An open map (every cell blank), (7, 7) the only start not kept clear.
	struct PatchCase
	{
		char const * What;
		int Chance; // 0: +0x18, 1: +0x28, 2: +0x20
		double Value;
		double Spare;
		int Plain;
		int Lat;
		int Mean;
		int Add;
	};
	PatchCase const cases[] = {
		{"LATs: rough by +0x18, the first mean + 0.25 * 20", 0, 1.0, 0.25, Rough, RoughLat, 0, 5},
		{"LATs: sand by +0x28, the second mean + 0.25 * 20", 1, 1.0, 0.25, Sand, SandLat, 1, 5},
		{"LATs: green by +0x20, the third mean - 0.5 * 20", 2, 1.0, -0.5, Green, GreenLat, 2, -10},
		{"LATs: a NaN chance passes", 0, NaN, 0.25, Rough, RoughLat, 0, 5},
		{"LATs: a size above 80 drawn again (the script's 0)", 0, 1.0, 10.0, Rough, RoughLat, 0, 0},
		{"LATs: a size below 4 drawn again", 0, 1.0, -2.0, Rough, RoughLat, 0, 0},
		{"LATs: a NaN size drawn again", 0, 1.0, NaN, Rough, RoughLat, 0, 0},
	};
	for (PatchCase const & c : cases) {
		Clean();
		AllTiles(0xFFFF);
		KeepClearBut({{7, 7}});
		R(14, 14).unknown_3C = 99; // walked, outside the generator's map
		R(0, 0).unknown_3C = 99;   // not walked
		double * const chances[3] = {&R(7, 7).unknown_18, &R(7, 7).unknown_28, &R(7, 7).unknown_20};
		*chances[c.Chance] = c.Value;
		MapSeedRandomizer = Randomizer(meanSeed);
		Model model;
		int const means[3] = {model.Mean(), model.Mean(), model.Mean()};
		Script(true, c.Spare);
		seed.CreateTemperateLATs();
		int const size = means[c.Mean] + c.Add;
		std::printf("  %s: size %d\n", c.What, size);
		CheckIs(c.What, CountTiles(c.Plain, c.Lat), size);
		Check("LATs: the patch's rim set by SetupLAT", CountTiles(-100, c.Lat) > 0);
		Check("LATs: one kind of ground", CountTiles(Rough, RoughLat) + CountTiles(Sand, SandLat)
			+ CountTiles(Green, GreenLat) == size);
		Check("LATs: the start's record marked with its cell number, the walked records' marks cleared",
			R(7, 7).unknown_3C == 7 * 512 + 7 && R(14, 14).unknown_3C == 0 && R(0, 0).unknown_3C == 99);
	}

	// No start where (7, 7) is not clear, flat and free; no roll drawn.
	int object = 0;
	struct Blocker
	{
		char const * What;
		void (*Apply)(int *);
	};
	Blocker const blockers[] = {
		{"LATs: a slope: no roll", [](int *) { C(7, 7)->SlopeIndex = 2; }},
		{"LATs: an overlay: no roll", [](int *) { C(7, 7)->OverlayTypeIndex = 3; }},
		{"LATs: an object: no roll", [](int * o) { C(7, 7)->FirstObject = reinterpret_cast<ObjectClass *>(o); }},
		{"LATs: kept clear: no roll", [](int *) { R(7, 7).unknown_bool_45 = true; }},
		{"LATs: not blank: no roll", [](int *) { C(7, 7)->IsoTileTypeIndex = 5; }},
	};
	for (Blocker const & blocker : blockers) {
		Clean();
		AllTiles(0xFFFF);
		KeepClearBut({{7, 7}});
		R(7, 7).unknown_18 = 1.0;
		blocker.Apply(&object);
		MapSeedRandomizer = Randomizer(meanSeed);
		Model model;
		model.Mean();
		model.Mean();
		model.Mean();
		model.Index(1); // the rocks: a two-hundredth of 120 surface cells is 0
		Script(true, 0.25);
		seed.CreateTemperateLATs();
		Check(blocker.What, CountTiles(Rough, RoughLat) == 0 && model.Matches());
		C(7, 7)->FirstObject = nullptr;
	}

	// None of the three: a roll for each.
	Clean();
	AllTiles(0xFFFF);
	KeepClearBut({{7, 7}});
	MapSeedRandomizer = Randomizer(meanSeed);
	{
		Model model;
		model.Mean();
		model.Mean();
		model.Mean();
		model.Roll();
		model.Roll();
		model.Roll();
		model.Index(1);
		Script(true, 0.25);
		seed.CreateTemperateLATs();
		Check("LATs: no chance: three rolls, no patch", CountTiles(Rough, RoughLat) + CountTiles(Sand, SandLat) == 0
			&& CountTiles(Green, GreenLat) == 0 && model.Matches());
	}

	// The trees: (Width * 0.1 + 0.7) * Vegetation % of MaxTrees, 3 here. No
	// blank cell: each clump counts 201 records, then stands at (0, 0) and
	// plants none; 100 clumps.
	int const savedWidth = seed.Width;
	int const savedVegetation = seed.Vegetation;
	seed.Width = 10;
	seed.Vegetation = 50;
	seed.MaxTrees = 4;
	CheckIs("LATs, trees: the count", TreeCount(10, 50, 4), 3);
	Clean();
	MapSeedRandomizer = Randomizer(meanSeed);
	{
		Model model;
		model.Mean();
		model.Mean();
		model.Mean();
		for (int clump = 0; clump < 100; ++clump) {
			NoBlankClump(model);
		}
		model.Index(1);
		Script(false, 0.0);
		seed.CreateTemperateLATs();
		Check("LATs, trees, no blank cell: 100 clumps at (0, 0)", R(0, 0).unknown_bool_47 && CountMet() == 1
			&& Trees().empty() && model.Matches());
	}

	// One tree wanted (1.7 of MaxTrees 2), every cell blank and kept clear:
	// a clump stands at the first record drawn inside the map; its start
	// alone is rolled (the rest kept clear); clumps until one plants.
	seed.MaxTrees = 2;
	CheckIs("LATs, trees: one", TreeCount(10, 50, 2), 1);
	Clean();
	AllTiles(0xFFFF);
	KeepClearBut({});
	MapSeedRandomizer = Randomizer(meanSeed);
	{
		Model model;
		model.Mean();
		model.Mean();
		model.Mean();
		std::vector<double> const deviates = ScriptDeviates(800);
		std::size_t next = 0;
		auto within = [&](double spread, double middle, double low, double high) {
			double value;
			do {
				do {
					value = Chop_Add(Chop_Multiply(deviates[next++], spread), middle);
				} while (!(value >= low));
			} while (value > high);
			return value;
		};
		std::vector<std::string> expected;
		int clumps = 0;
		for (int left = 1; left > 0 && clumps < 100; ++clumps) {
			model.Record();
			double const density = within(0.1, 0.2, 0.05, 0.4);
			within(10.0, 25.0, 10.0, 35.0);
			if (!(model.Roll() >= density)) {
				expected.push_back(Tree(model.TreeKind()));
				--left;
			}
		}
		model.Index(1);
		Script(false, 0.0);
		seed.CreateTemperateLATs();
		std::printf("  LATs, trees, one wanted: %d clumps\n", clumps);
		Check("LATs, trees, one wanted: one tree of the kind drawn", expected.size() == 1 && Trees() == expected);
		Check("LATs, trees, one wanted: the draws", model.Matches());
	}
	seed.MaxTrees = 0;
	seed.Width = savedWidth;
	seed.Vegetation = savedVegetation;

	// The rocks: 200 surface cells (MapRect.Height 21; the walk reads only
	// the width), so 0 .. 1 rocks; a seed that draws 1. Every record kept
	// clear, every cell's OverlayData 9.
	MapClass & map = MapClass::Instance;
	int const savedHeight = map.MapRect.Height;
	map.MapRect.Height = 21;
	CheckIs("LATs, rocks: 200 surface cells", SurfaceDataCount(), 200);
	unsigned const rockSeed = PickSeed([](Model & model) {
		model.Mean();
		model.Mean();
		model.Mean();
		return model.Index(2) == 1;
	});
	Check("LATs, rocks: the fixture's seed draws a rock", rockSeed != 0);
	struct RockCase
	{
		char const * What;
		int Tile;
		int SandLatSet;
		bool Overlaid;
		int Base; // -1: no rock
	};
	RockCase const rocks[] = {
		{"LATs, rocks: clear-to-sand ground (no sand set: tiles -1 .. 14): 0xA8 + a draw of 0 .. 4", 5, -1, false, 0xA8},
		{"LATs, rocks: blank ground: 0xAD + a draw", 0xFFFF, SandLat, false, 0xAD},
		{"LATs, rocks: green ground: 0xAD + a draw", Green, SandLat, false, 0xAD},
		{"LATs, rocks: other ground: no rock, but counted", 5, SandLat, false, -1},
		{"LATs, rocks: every cell overlaid: five tries, nothing", 5, SandLat, true, -1},
	};
	for (RockCase const & c : rocks) {
		Clean();
		AllTiles(c.Tile);
		KeepClearBut({});
		ForCells([](CellClass & cell, int value) { cell.OverlayData = static_cast<unsigned char>(value); }, 9);
		if (c.Overlaid) {
			ForCells([](CellClass & cell, int value) { cell.OverlayTypeIndex = value; }, 3);
		}
		Tiles::ClearToSandLat = c.SandLatSet;
		MapSeedRandomizer = Randomizer(rockSeed);
		Model model;
		model.Mean();
		model.Mean();
		model.Mean();
		model.Index(2);
		std::vector<int> picked;
		for (int i = 0; i < (c.Overlaid ? 5 : 1); ++i) {
			picked.push_back(model.Record());
		}
		int const kind = c.Base >= 0 ? model.RockKind() : -1;
		Script(true, 0.25);
		seed.CreateTemperateLATs();
		Tiles::ClearToSandLat = SandLat;
		CellStruct const at = records->Records[picked[0]].Coords;
		int overlays = 0;
		int cleared = 0;
		int threes = 0;
		for (int y = 0; y < 16; ++y) {
			for (int x = 0; x < 16; ++x) {
				overlays += C(x, y)->OverlayTypeIndex != -1 ? 1 : 0;
				threes += C(x, y)->OverlayTypeIndex == 3 ? 1 : 0;
				cleared += C(x, y)->OverlayData == 0 ? 1 : 0;
			}
		}
		CellClass const * const cell = C(at.X, at.Y);
		if (c.Base >= 0) {
			Check(c.What, overlays == 1 && cell->OverlayTypeIndex == c.Base + kind && cell->OverlayData == 0 && cleared == 1);
		} else if (!c.Overlaid) {
			Check(c.What, overlays == 0 && cell->OverlayData == 0 && cleared == 1);
		} else {
			Check(c.What, threes == 256 && cleared == 0);
		}
		Check("LATs, rocks: the draws", model.Matches());
	}
	map.MapRect.Height = savedHeight;
	Clean();
}

// VERIFIES 0x5A4280
void TestCreateRockPatches()
{
	MapSeedClass & seed = MapSeedClass::Instance;
	seed.MaxTrees = 0;
	int object = 0;

	// An open map, (7, 7) the only start not kept clear: a patch of rough
	// ground by +0x28 alone, of 15 round 20 within 4 .. 60.
	struct PatchCase
	{
		char const * What;
		double Chance;
		double Spare;
		bool Covered;
		int Size;
	};
	PatchCase const cases[] = {
		{"rock patches: by +0x28, 20 + 0.25 * 15 chopped", 1.0, 0.25, false, 23},
		{"rock patches: a NaN chance passes", NaN, 0.25, false, 23},
		{"rock patches: above 60 drawn again (the script's 0)", 1.0, 3.0, false, 20},
		{"rock patches: below 4 drawn again", 1.0, -2.0, false, 20},
		{"rock patches: an overlay and an object on the start do not stop it", 1.0, 0.25, true, 23},
	};
	for (PatchCase const & c : cases) {
		Clean();
		AllTiles(0xFFFF);
		KeepClearBut({{7, 7}});
		R(14, 14).unknown_3C = 99;
		R(0, 0).unknown_3C = 99;
		R(7, 7).unknown_28 = c.Chance;
		if (c.Covered) {
			C(7, 7)->OverlayTypeIndex = 3;
			C(7, 7)->FirstObject = reinterpret_cast<ObjectClass *>(&object);
		}
		MapSeedRandomizer = Randomizer(5);
		Script(true, c.Spare);
		seed.CreateRockPatches();
		C(7, 7)->FirstObject = nullptr;
		CheckIs(c.What, CountTiles(Rough, RoughLat), c.Size);
		Check("rock patches: the rim set by SetupLAT", CountTiles(-100, RoughLat) > 0);
		Check("rock patches: the start's record marked, the walked records' marks cleared",
			R(7, 7).unknown_3C == 7 * 512 + 7 && R(14, 14).unknown_3C == 0 && R(0, 0).unknown_3C == 99);
	}

	// No roll on a slope, kept clear or off blank ground; +0x18 is not
	// asked (one roll, no patch).
	struct Blocker
	{
		char const * What;
		void (*Apply)();
		int Rolls;
	};
	Blocker const blockers[] = {
		{"rock patches: a slope: no roll", [] { C(7, 7)->SlopeIndex = 2; }, 0},
		{"rock patches: kept clear: no roll", [] { R(7, 7).unknown_bool_45 = true; }, 0},
		{"rock patches: not blank: no roll", [] { C(7, 7)->IsoTileTypeIndex = 5; }, 0},
		{"rock patches: +0x18 alone: one roll, no patch", [] { R(7, 7).unknown_28 = 0.0; R(7, 7).unknown_18 = 1.0; }, 1},
	};
	for (Blocker const & blocker : blockers) {
		Clean();
		AllTiles(0xFFFF);
		KeepClearBut({{7, 7}});
		R(7, 7).unknown_28 = 1.0;
		blocker.Apply();
		MapSeedRandomizer = Randomizer(5);
		Model model;
		model.Skip(blocker.Rolls);
		Script(true, 0.25);
		seed.CreateRockPatches();
		Check(blocker.What, CountTiles(Rough, RoughLat) == 0 && model.Matches());
	}

	// The trees as CreateTemperateLATs plants them (the record drawn as an
	// index of 256): no blank cell, 100 clumps at (0, 0).
	int const savedWidth = seed.Width;
	int const savedVegetation = seed.Vegetation;
	seed.Width = 10;
	seed.Vegetation = 50;
	seed.MaxTrees = 4;
	Clean();
	MapSeedRandomizer = Randomizer(5);
	{
		Model model;
		for (int clump = 0; clump < 100; ++clump) {
			NoBlankClump(model);
		}
		Script(false, 0.0);
		seed.CreateRockPatches();
		Check("rock patches, trees, no blank cell: 100 clumps at (0, 0)", R(0, 0).unknown_bool_47 && CountMet() == 1
			&& Trees().empty() && model.Matches());
	}
	seed.MaxTrees = 0;
	seed.Width = savedWidth;
	seed.Vegetation = savedVegetation;
	Clean();
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	static W10a::World theWorld;
	worldPointer = &theWorld;
	for (int kind = 1; kind <= 25; ++kind) {
		new TerrainTypeClass(Tree(kind).c_str());
	}
	auto * const plain = new OverlayTypeClass;
	static OverlayTypeClass * overlayItems[0x100];
	for (OverlayTypeClass *& item : overlayItems) {
		item = plain;
	}
	treesBefore = TerrainClass::Array.Count;
	int * const sets[6] = {&Tiles::RoughTile, &Tiles::ClearToRoughLat, &Tiles::SandTile, &Tiles::ClearToSandLat,
		&Tiles::PaveTile, &Tiles::MiscPaveTile};
	int const values[6] = {Rough, RoughLat, Sand, SandLat, Pave, MiscPave};
	int saved[6];
	for (int i = 0; i < 6; ++i) {
		saved[i] = *sets[i];
		*sets[i] = values[i];
	}
	Randomizer const savedRandomizer = MapSeedRandomizer;
	GaussianRandom const savedGaussian = MapSeedGaussian;
	{
		W20r::TileSets tileSets;
		W10a::LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlayItems, 0x100);
		W20r::Grid grid;
		records = &grid;
		TestSetPatchChances();
		TestLayTilePatch();
		TestPlaceTreePatch();
		TestCreateTemperateLATs();
		TestCreateRockPatches();
		records = nullptr;
	}
	MapSeedRandomizer = savedRandomizer;
	MapSeedGaussian = savedGaussian;
	for (int i = 0; i < 6; ++i) {
		*sets[i] = saved[i];
	}

	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w27b19_rmglats: all passed\n");
	return 0;
}
