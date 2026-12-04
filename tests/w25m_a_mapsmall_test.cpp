// VERIFIES 0x56C200 (MapClass::Always_One)
// VERIFIES 0x56CB80 (MapClass::ZoneConnectionHash)
// VERIFIES 0x578D60 (MapClass::IsShoreTile)
// VERIFIES 0x588960 (MapClass::Lower_Lowest_Level)
// VERIFIES 0x5980A0 (GaussianRandom::GaussianRandom, the uniform source given)
// VERIFIES 0x598160 (MapSeed_Gaussian)
// VERIFIES 0x598180 (MapSeed_Gaussian_Within)
// VERIFIES 0x5A0100 (RMG::Set_Unknown_3C2)
// VERIFIES 0x5A0130 (RMG::Get_Unknown_3C2)
// VERIFIES 0x5A9920 (RMGRoadJoint::RMGRoadJoint, offset and side)
// VERIFIES 0x5A9940 (RMGRoadJoint::RMGRoadJoint, the default)
// VERIFIES 0x5A9960 (RMGRoadJoint::RMGRoadJoint, the copy)
// VERIFIES 0x5AD9C0 (IndexClass<MapRegionClass *>::Compare)
// VERIFIES 0x5A9980 (RMGRoadStep::RMGRoadStep, the five fields)
// VERIFIES 0x5A99F0 (RMGRoadStep::RMGRoadStep, the copy)
// VERIFIES 0x5A9BF0 (RMGRoadPiece::RMGRoadPiece, the default)
// VERIFIES 0x5AC1C0 (RMG::RoadPieceIndex)
// VERIFIES 0x5AC1F0 (RMG::SetRoadPieceTiles)
// VERIFIES 0x59D440 (MapSeedClass::Water_Owed)
// VERIFIES 0x5A2ED0 (RMG::Tiberium_Patch_Cost)
// VERIFIES 0x5A4AE0 (RMG::Tree_Patch_Cost)
// VERIFIES 0x5A4FA0 (RMG::Tile_Patch_Cost)
// VERIFIES 0x5A5AE0 (RMG::Town_Cost)
// VERIFIES 0x59D480 (RMG::Lake_Cost)
// VERIFIES 0x53E4C0 (SessionIpb::Index_Window)
// VERIFIES 0x53E470 (SessionIpb::Window_Index)
// VERIFIES 0x53E5F0 (SessionIpb::Stop)
// VERIFIES 0x559D30 (LoadOptionsClass::NewestFirst)
// VERIFIES 0x598000 (MapSeed_Uniform)
// The road table's exit routine (the RMGRoadPiece destructor on each
// piece), pinned by that destructor:
// VERIFIES 0x5AC190
//
// Converted earlier without a marker: the window lookups, the recorder's
// stop, the save list's
// sort, the generator's uniform draw and the road table's exit routine.
//
// Small map and generator helpers found between the functions (wave 25b,
// middle range). Expected values by hand from the disassembly; the
// deviate's factor sqrt(-2 ln(s) / s) by hand to the float precision of
// the game's table root.
#include "astar/astarclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "mapseed/mapregionclass.h"
#include "mapseed/mapseedclass.h"
#include "mapseed/mapseedrandom.h"
#include "mapseed/rmgcells.h"
#include "mapseed/rmgroads.h"
#include "runtime/fpu.h"
#include "runtime/indexclass.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "ui/fileentryclass.h"
#include "ui/loadoptionsclass.h"
#include "ui/sessionipb.h"

#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestMap()
{
	Check("always one", MapClass::Always_One() == 1);
	Check("zone hash: bits 12 to 15 or-ed with bits 0 to 3", MapClass::ZoneConnectionHash(0x1234u) == 5u
		&& MapClass::ZoneConnectionHash(0xF00Fu) == 0xFu && MapClass::ZoneConnectionHash(0xA0005u) == 5u
		&& MapClass::ZoneConnectionHash(0x7003u) == 7u && MapClass::ZoneConnectionHash(0x0FF0u) == 0u);

	int const shore = IsometricTileTypeClass::ShorePieces;
	IsometricTileTypeClass::ShorePieces = 100;
	Check("shore tile: the 42 from the first", MapClass::IsShoreTile(100) && MapClass::IsShoreTile(141)
		&& !MapClass::IsShoreTile(99) && !MapClass::IsShoreTile(142) && !MapClass::IsShoreTile(-1));
	IsometricTileTypeClass::ShorePieces = shore;

	MapClass & map = MapClass::Instance;
	int const lowest = map.LowestLevel;
	map.LowestLevel = 13;
	map.Lower_Lowest_Level(5);
	Check("lower lowest level: the smaller", map.LowestLevel == 5);
	map.Lower_Lowest_Level(7);
	Check("lower lowest level: not raised", map.LowestLevel == 5);
	map.Lower_Lowest_Level(-2);
	Check("lower lowest level: not below 0", map.LowestLevel == 0);
	map.LowestLevel = -5;
	map.Lower_Lowest_Level(4);
	Check("lower lowest level: a negative one becomes 0", map.LowestLevel == 0);
	map.LowestLevel = lowest;
}

double Sequence[2];
int Drawn = 0;

double Fixed()
{
	return Sequence[Drawn++ % 2];
}

void TestGaussian()
{
	GaussianRandom made(&Fixed);
	Check("gaussian constructor: no spare, 0, the source", !made.HasSpare && made.Spare == 0.0
		&& made.Uniform == &Fixed);

	// A spare first: spare * spread + mean.
	GaussianRandom const saved = MapSeedGaussian;
	MapSeedGaussian = GaussianRandom(true, 0.5, &Fixed);
	Check("scaled deviate: the spare", MapSeed_Gaussian(10.0, 4.0) == 12.0 && !MapSeedGaussian.HasSpare);
	// u 0.75 and 0.5: v1 0.5, v2 0, s 0.25; the deviate 0.5 * sqrt(8 ln 4),
	// the spare 0.
	Sequence[0] = 0.75;
	Sequence[1] = 0.5;
	Drawn = 0;
	double const first = MapSeed_Gaussian(10.0, 4.0);
	Check("scaled deviate: drawn", Drawn == 2 && std::fabs(first - (10.0 + 4.0 * 0.5 * 3.330218444630791)) < 1e-3
		&& MapSeedGaussian.HasSpare);
	Check("scaled deviate: the spare 0, the mean", MapSeed_Gaussian(-3.0, 9.0) == -3.0 && Drawn == 2);

	// Within bounds: a spare in range taken as it is.
	MapSeedGaussian = GaussianRandom(true, 0.5, &Fixed);
	Check("within: in range", MapSeed_Gaussian_Within(10.0, 4.0, 0.0, 20.0) == 12.0);
	// Out of range (3 * 4 + 10 = 22 above 20): drawn again (u 0.75, 0.5).
	MapSeedGaussian = GaussianRandom(true, 3.0, &Fixed);
	Drawn = 0;
	double const again = MapSeed_Gaussian_Within(10.0, 4.0, 0.0, 20.0);
	Check("within: above, drawn again", Drawn == 2 && std::fabs(again - (10.0 + 4.0 * 0.5 * 3.330218444630791)) < 1e-3);
	// Below: -3 * 4 + 10 = -2 under 0, the next (the spare 0) gives 10.
	MapSeedGaussian = GaussianRandom(true, -3.0, &Fixed);
	Drawn = 0;
	double const below = MapSeed_Gaussian_Within(10.0, 4.0, 0.0, 20.0);
	Check("within: below, drawn again", Drawn == 2 && std::fabs(below - (10.0 + 4.0 * 0.5 * 3.330218444630791)) < 1e-3);
	Check("within: the spare 0 next, the mean", MapSeed_Gaussian_Within(10.0, 4.0, 0.0, 20.0) == 10.0 && Drawn == 2);
	// A mean and spread past the range: spread 5, mean 5.
	MapSeedGaussian = GaussianRandom(true, 0.5, &Fixed);
	Check("within: out of reach, the range's middle", MapSeed_Gaussian_Within(100.0, 1.0, 0.0, 10.0) == 7.5);
	MapSeedGaussian = GaussianRandom(true, -0.5, &Fixed);
	Check("within: below the reach too", MapSeed_Gaussian_Within(-100.0, 1.0, 0.0, 10.0) == 2.5);
	MapSeedGaussian = saved;
}

void TestRecords()
{
	int const dimension = AStarClass::MapCellDimension;
	AStarClass::MapCellDimension = 4;
	RMGCellDataStruct * const grid = new RMGCellDataStruct[16];
	RMG::Cells = grid;
	CellStruct const cell{3, 2}; // record 11
	RMG::Set_Unknown_3C2(&cell, 77);
	Check("set +0x3C (stack): record 11", grid[11].unknown_3C == 77 && RMG::Get_Unknown_3C(cell) == 77);
	grid[11].unknown_3C = -9;
	Check("get +0x3C (stack)", RMG::Get_Unknown_3C2(&cell) == -9);
	CellStruct const left{-1, 1}; // record 3, the words signed
	RMG::Set_Unknown_3C2(&left, 4);
	Check("set +0x3C (stack): signed words", grid[3].unknown_3C == 4 && RMG::Get_Unknown_3C2(&left) == 4);
	RMG::Cells = nullptr;
	delete[] grid;
	AStarClass::MapCellDimension = dimension;
}

void TestJoints()
{
	RMGRoadJoint const given(CellStruct{3, -2}, 5);
	Check("joint: offset and side", given.Offset.X == 3 && given.Offset.Y == -2 && given.Side == 5);
	RMGRoadJoint const none;
	Check("joint: (0, 0), side -1", none.Offset.X == 0 && none.Offset.Y == 0 && none.Side == -1);
	RMGRoadJoint const copy(given);
	Check("joint: the copy", copy.Offset.X == 3 && copy.Offset.Y == -2 && copy.Side == 5);
}

void TestRoads()
{
	RMGRoadStep const step(7, CellStruct{3, -4}, 9, CellStruct{-1, 2}, 5);
	Check("road step: the five fields", step.TileIndex == 7 && step.Origin.X == 3 && step.Origin.Y == -4
		&& step.unknown_08 == 9 && step.unknown_0C.X == -1 && step.unknown_0C.Y == 2 && step.Joint == 5);
	RMGRoadStep const copy(step);
	Check("road step: the copy", copy.TileIndex == 7 && copy.Origin.Y == -4 && copy.unknown_08 == 9
		&& copy.unknown_0C.X == -1 && copy.Joint == 5);

	// The default piece leaves TileIndex as the storage had it.
	alignas(RMGRoadPiece) unsigned char storage[sizeof(RMGRoadPiece)];
	std::memset(storage, 0x5A, sizeof(storage));
	RMGRoadPiece * const piece = new (storage) RMGRoadPiece();
	unsigned char pattern[sizeof(int)];
	std::memset(pattern, 0x5A, sizeof(pattern));
	Check("road piece: no joints, the tile not written", piece->Count == 0 && piece->Joints == nullptr
		&& std::memcmp(storage + offsetof(RMGRoadPiece, TileIndex), pattern, sizeof(pattern)) == 0);
	piece->~RMGRoadPiece();

	int const curve = IsometricTileTypeClass::DirtRoadCurve;
	int const slopes = IsometricTileTypeClass::DirtRoadSlopes;
	IsometricTileTypeClass::DirtRoadCurve = 1000;
	IsometricTileTypeClass::DirtRoadSlopes = 50;
	Check("piece index: the curves 0 to 100", RMG::RoadPieceIndex(1000) == 0 && RMG::RoadPieceIndex(1100) == 100
		&& RMG::RoadPieceIndex(1101) == 0 && RMG::RoadPieceIndex(999) == 0);
	Check("piece index: the slopes 101 to 108", RMG::RoadPieceIndex(50) == 101 && RMG::RoadPieceIndex(57) == 108
		&& RMG::RoadPieceIndex(58) == 0 && RMG::RoadPieceIndex(49) == 0);
	int saved[109];
	for (int i = 0; i < 109; ++i) {
		saved[i] = RMG::DirtRoadPieces[i].TileIndex;
	}
	RMG::SetRoadPieceTiles();
	Check("piece tiles: the curves, then the slopes", RMG::DirtRoadPieces[0].TileIndex == 1000
		&& RMG::DirtRoadPieces[100].TileIndex == 1100 && RMG::DirtRoadPieces[101].TileIndex == 50
		&& RMG::DirtRoadPieces[108].TileIndex == 57 && RMG::DirtRoadPieces[37].TileIndex == 1037);
	for (int i = 0; i < 109; ++i) {
		RMG::DirtRoadPieces[i].TileIndex = saved[i];
	}
	IsometricTileTypeClass::DirtRoadCurve = curve;
	IsometricTileTypeClass::DirtRoadSlopes = slopes;
}

void TestWaterOwed()
{
	alignas(MapSeedClass) unsigned char storage[sizeof(MapSeedClass)];
	MapSeedClass * const seed = new (storage) MapSeedClass();
	seed->unknown_184 = 40;
	seed->unknown_180 = 50;
	seed->WaterAmount = 0;
	Check("water owed: none without WaterAmount", seed->Water_Owed() == 0);
	seed->WaterAmount = 25;
	Check("water owed: 2000 cells, 25 %: 400 + 100", seed->Water_Owed() == 500);
	seed->unknown_184 = 3;
	seed->unknown_180 = 7;
	seed->WaterAmount = 1;
	Check("water owed: 100.168 truncated", seed->Water_Owed() == 100);
	seed->~MapSeedClass();
}

void TestCosts()
{
	// The draws replayed from a twin of the generator's randomizer; the
	// root is the game's (Math::sqrt), the products chopped.
	Randomizer const saved = MapSeedRandomizer;
	MapSeedRandomizer = Randomizer(777u);
	Randomizer twin = MapSeedRandomizer;
	auto jitter = [&](double scale) {
		double const draw = static_cast<double>(static_cast<unsigned>(twin.Random()));
		return FPU::Chop_Multiply(FPU::Chop_Multiply(draw, scale), 2.3283064370807974e-10);
	};
	CellStruct const from{10, 20};
	CellStruct const cell{13, 16}; // 3 across, 4 down: 25 under the root
	double const line = Math::sqrt(25.0);
	double (*const costs[3])(CellStruct const *, CellStruct const *) = {&RMG::Tiberium_Patch_Cost,
		&RMG::Tree_Patch_Cost, &RMG::Tile_Patch_Cost};
	char const * const names[3] = {"tiberium patch cost", "tree patch cost", "tile patch cost"};
	for (int i = 0; i < 3; ++i) {
		double const got = costs[i](&from, &cell);
		double const want = FPU::Chop_Add(jitter(5.0), line);
		Check(names[i], got == want && got >= line && got <= line + 5.0);
	}
	// The town: the larger of 3 and 4 plus a draw of 0 .. 3.
	double const town = RMG::Town_Cost(&from, &cell);
	Check("town cost", town == FPU::Chop_Add(jitter(3.0), 4.0) && town >= 4.0 && town <= 7.0);
	CellStruct const across{2, 21}; // 8 across, 1 down
	double const town2 = RMG::Town_Cost(&from, &across);
	Check("town cost: across", town2 == FPU::Chop_Add(jitter(3.0), 8.0));
	// The lake: the distance as a float times 0.5, a draw of 0 .. 10, less
	// 0.02 (a float) a step.
	double const lake = RMG::Lake_Cost(&from, &cell, 7);
	float const distance = FPU::Chop_To_Float(line);
	double const sum = FPU::Chop_Add(FPU::Chop_Multiply(distance, 0.5f), FPU::Chop_Multiply(10.0f, jitter(1.0)));
	Check("lake cost", lake == FPU::Chop_Subtract(sum, FPU::Chop_Multiply(7.0, static_cast<double>(0.02f)))
		&& lake > 2.5 - 0.15 && lake < 12.5);
	MapSeedRandomizer = saved;
}

void TestCompare()
{
	// Compare is the table's private qsort comparator: pinned through
	// Sort_Table, which sorts by it (signed ids, as the executable's).
	IndexClass<MapRegionClass *> index;
	int const ids[] = {9, INT_MIN, 2, INT_MAX, -1, 0, 2};
	for (int id : ids) {
		index.Add_Index(id, nullptr);
	}
	index.Sort_Table();
	int const sorted[] = {INT_MIN, -1, 0, 2, 2, 9, INT_MAX};
	bool ok = index.Count() == 7 && index.IsSorted;
	for (int i = 0; ok && i < 7; ++i) {
		ok = index.IndexTable[i].ID == sorted[i];
	}
	Check("region index: sorted by signed id", ok);
	Check("region index: found after the sort", index.Is_Present(INT_MIN) && index.Is_Present(INT_MAX)
		&& !index.Is_Present(3));
}

void TestMarkedEarlier()
{
	// The window in a slot: only while Active, and only inside the table.
	void * slots[3] = {reinterpret_cast<void *>(0x10), reinterpret_cast<void *>(0x20), nullptr};
	int const active = SessionIpb::Active;
	int const count = SessionIpb::WindowCount;
	void ** const windows = SessionIpb::Windows;
	SessionIpb::Windows = slots;
	SessionIpb::WindowCount = 3;
	SessionIpb::Active = 0;
	Check("index window: not active, null", SessionIpb::Index_Window(1) == nullptr);
	SessionIpb::Active = 1;
	Check("index window: the slot", SessionIpb::Index_Window(0) == slots[0] && SessionIpb::Index_Window(1) == slots[1]
		&& SessionIpb::Index_Window(2) == nullptr);
	Check("index window: outside the table, null", SessionIpb::Index_Window(-1) == nullptr
		&& SessionIpb::Index_Window(3) == nullptr);
	// The index of a window: -1 while not Active; the last answer kept.
	SessionIpb::Active = 0;
	Check("window index: not active, -1", SessionIpb::Window_Index(slots[1]) == -1);
	SessionIpb::Active = 1;
	void * const lastWindow = SessionIpb::LastWindow;
	int const lastIndex = SessionIpb::LastWindowIndex;
	SessionIpb::LastWindow = nullptr;
	SessionIpb::LastWindowIndex = -1;
	Check("window index: found and kept", SessionIpb::Window_Index(slots[1]) == 1
		&& SessionIpb::LastWindow == slots[1] && SessionIpb::LastWindowIndex == 1);
	SessionIpb::LastWindowIndex = 7;
	Check("window index: the kept answer again", SessionIpb::Window_Index(slots[1]) == 7);
	Check("window index: absent, -1, the kept one stays", SessionIpb::Window_Index(reinterpret_cast<void *>(0x30)) == -1
		&& SessionIpb::LastWindow == slots[1]);
	SessionIpb::LastWindow = lastWindow;
	SessionIpb::LastWindowIndex = lastIndex;

	// Stop: not while inactive; otherwise mode 0 and the file closed
	// (nothing recorded to flush without a buffer).
	char const * const name = "w25m_a_mapsmall_rec.bin";
	Check("stop: recording started", SessionIpb::File == nullptr && SessionIpb::Start_Recording(name)
		&& SessionIpb::Get_Mode() == 1 && SessionIpb::File != nullptr);
	SessionIpb::Active = 0;
	SessionIpb::Stop();
	Check("stop: not active, nothing", SessionIpb::Get_Mode() == 1 && SessionIpb::File != nullptr);
	SessionIpb::Active = 1;
	SessionIpb::Stop();
	Check("stop: mode 0, the file closed", SessionIpb::Get_Mode() == 0 && SessionIpb::File == nullptr);
	std::remove(name);

	SessionIpb::Active = active;
	SessionIpb::WindowCount = count;
	SessionIpb::Windows = windows;

	// The newest first: the file-time comparison negated (low word, then
	// high word as one 64-bit time).
	FileEntryClass older;
	FileEntryClass newer;
	older.LastWriteTime[0] = 0xFFFFFFFFu;
	older.LastWriteTime[1] = 1;
	newer.LastWriteTime[0] = 0;
	newer.LastWriteTime[1] = 2;
	FileEntryClass * const a = &older;
	FileEntryClass * const b = &newer;
	Check("newest first: older after newer", LoadOptionsClass::NewestFirst(&a, &b) == 1
		&& LoadOptionsClass::NewestFirst(&b, &a) == -1 && LoadOptionsClass::NewestFirst(&a, &a) == 0);

	// The uniform draw: the raw draw (unsigned) times 1 / (2^32 - 1),
	// replayed from a twin of the generator's randomizer (the product in
	// the game's chopping rounding).
	Randomizer const saved = MapSeedRandomizer;
	MapSeedRandomizer = Randomizer(12345u);
	Randomizer twin = MapSeedRandomizer;
	double const first = MapSeed_Uniform();
	unsigned const raw = static_cast<unsigned>(twin.Random());
	Check("uniform: the raw draw scaled", first == FPU::Chop_Multiply(static_cast<double>(raw), 2.3283064370807974e-10)
		&& first >= 0.0 && first <= 1.0);
	MapSeedRandomizer = saved;

	// The road table's exit routine: each piece's joints deleted and the
	// pointer zeroed (the destructor, run on a piece of two joints).
	alignas(RMGRoadPiece) unsigned char storage[sizeof(RMGRoadPiece)];
	RMGRoadPiece * const piece = new (storage) RMGRoadPiece(RMGRoadJoint(0, 0, 0), RMGRoadJoint(2, 0, 1));
	Check("road piece: two joints", piece->Count == 2 && piece->Joints != nullptr && piece->Joints[1].Offset.X == 2);
	piece->~RMGRoadPiece();
}

} // namespace

int main()
{
	TestMap();
	TestGaussian();
	TestRecords();
	TestJoints();
	TestCompare();
	TestMarkedEarlier();
	TestRoads();
	TestWaterOwed();
	TestCosts();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
