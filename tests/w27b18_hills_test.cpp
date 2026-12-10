// The random-map generator's hills (wave 27, w27b18):
// MapSeedClass::MarkHillEdges, WalkHeights and CreateHills.
//
// Expected values by hand from the disassembly. WalkHeights' doubles are
// worked out step by step in the test with the game's chopping arithmetic
// (runtime/fpu.h) in the executable's order of operations; the normal
// deviates come from MapSeedGaussian with its uniform source replaced by a
// script (u = 0.5 then 0.75: v1 = 0, so a round answers 0 and keeps a
// spare) and, where a case says so, a spare set beforehand. The map is
// W10a's with W20r's records and tile sets (shore pieces 40, cliffs 100);
// for CreateHills MapCoordBounds is {1, 1, 15, 15} (a 16 x 16 corner grid
// from (1, 1) that holds every walked cell's corners) and the tile types
// are w26c18's (ClearTile 1, RampBase 2: slope k is tile 1 + k).
#include "w20r_common.h"

#include "mapseed/mapseedclass.h"
#include "runtime/fpu.h"
#include "runtime/uppervectors.h" // UndoInfoStruct: CornerUndo.Clear deletes its items
#include "runtime/vectorclass.h"

#include <cstdio>
#include <vector>

namespace {

using W20r::Check;
using W20r::CheckIs;

W10a::World * worldPointer = nullptr;
#define world (*worldPointer)

struct Types
{
	IsometricTileTypeClass Tiles[24];
	IsometricTileTypeClass * TileItems[24];
	W10a::TileFile Files[20];
};

Types * types = nullptr;

void MakeTypes()
{
	types = new Types;
	for (int k = 0; k < 20; ++k) {
		types->Files[k].Images[0].RampKind = static_cast<unsigned char>(k);
		types->Files[k].Images[0].LandKind = 0;
	}
	for (int i = 0; i < 24; ++i) {
		int const slope = i >= 2 && i <= 20 ? i - 1 : 0;
		types->Tiles[i].ArrayIndex = i;
		types->Tiles[i].Morphable = true;
		types->Tiles[i].Image = types->Files[slope].AsImage();
		types->TileItems[i] = &types->Tiles[i];
	}
}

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

void Clean()
{
	world.Reset();
	for (int i = 0; i < 18 * 16; ++i) {
		RMGCellDataStruct & record = records->Records[i];
		record.unknown_08 = 0.0;
		record.unknown_10 = 0.0;
		record.unknown_bool_45 = false;
	}
	delete[] RMG::Corners;
	RMG::Corners = nullptr;
	RMG::CornerUndo.Clear();
}

CellClass * C(int x, int y)
{
	return &world.At(x, y);
}

// No record marked but those listed.
bool OthersUnmarked(std::vector<CellStruct> const & marked)
{
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			bool listed = false;
			for (CellStruct const at : marked) {
				listed = listed || (at.X == x && at.Y == y);
			}
			if (!listed && (*records)(x, y).unknown_bool_45) {
				std::printf("  (%d, %d) marked\n", x, y);
				return false;
			}
		}
	}
	return true;
}

// VERIFIES 0x5A33F0
void TestMarkHillEdges()
{
	MapSeedClass & seed = MapSeedClass::Instance;
	Clean();
	seed.MarkHillEdges();
	Check("edges: a map without shore or cliff: nothing marked", OthersUnmarked({}));

	// A shore piece: its first blank neighbour inside the map (north)
	// kept clear, height 0.5.
	Clean();
	C(7, 7)->IsoTileTypeIndex = 40;
	seed.MarkHillEdges();
	Check("edges: beside a shore: north kept clear at 0.5", (*records)(7, 6).unknown_bool_45
		&& (*records)(7, 6).unknown_08 == 0.5 && OthersUnmarked({{7, 6}}));
	Check("edges: beside a shore: the others' heights untouched", (*records)(8, 6).unknown_08 == 0.0);

	// North not blank: north east.
	Clean();
	C(7, 7)->IsoTileTypeIndex = 81;
	C(7, 6)->IsoTileTypeIndex = 5;
	seed.MarkHillEdges();
	Check("edges: north not blank: north east", (*records)(8, 6).unknown_bool_45 && (*records)(8, 6).unknown_08 == 0.5
		&& OthersUnmarked({{8, 6}}));
	// Tile 0 is blank too.
	C(7, 6)->IsoTileTypeIndex = 0;
	(*records)(8, 6).unknown_bool_45 = false;
	seed.MarkHillEdges();
	Check("edges: tile 0 is blank", (*records)(7, 6).unknown_bool_45 && OthersUnmarked({{7, 6}}));

	// A cliff: kept clear, its height left.
	Clean();
	C(10, 10)->IsoTileTypeIndex = 100;
	(*records)(10, 9).unknown_08 = 0.25;
	seed.MarkHillEdges();
	Check("edges: beside a cliff: kept clear, height kept", (*records)(10, 9).unknown_bool_45
		&& (*records)(10, 9).unknown_08 == 0.25 && OthersUnmarked({{10, 9}}));

	// At the map's edge north is outside the generator's map: north east.
	Clean();
	C(3, 2)->IsoTileTypeIndex = 139;
	seed.MarkHillEdges();
	Check("edges: north outside the map: north east", (*records)(4, 1).unknown_bool_45 && OthersUnmarked({{4, 1}}));

	// No blank neighbour: nothing.
	Clean();
	C(7, 7)->IsoTileTypeIndex = 40;
	for (int k = 0; k < 8; ++k) {
		CellStruct const near = C(7, 7)->MapCoords + Unsorted::AdjacentCell[k];
		world.At(near.X, near.Y).IsoTileTypeIndex = 5;
	}
	seed.MarkHillEdges();
	Check("edges: no blank neighbour: nothing", OthersUnmarked({}));
	Clean();
}

// WalkHeights on a 4 x 4 grid of its own; MapWidth 2, MapLimit 6: inside
// are (2, 1), (1, 2), (2, 2), (3, 2), (2, 3), (3, 3); (1, 1) and the rim
// are not.
struct SmallGrid
{
	int Dimension = AStarClass::MapCellDimension;
	RMGCellDataStruct * Cells = RMG::Cells;
	int Width = RMG::MapWidth;
	int Limit = RMG::MapLimit;
	RMGCellDataStruct Records[16];

	SmallGrid()
	{
		AStarClass::MapCellDimension = 4;
		RMG::Cells = Records;
		RMG::MapWidth = 2;
		RMG::MapLimit = 6;
	}
	~SmallGrid()
	{
		AStarClass::MapCellDimension = Dimension;
		RMG::Cells = Cells;
		RMG::MapWidth = Width;
		RMG::MapLimit = Limit;
	}
	RMGCellDataStruct & operator()(int x, int y) { return Records[y * 4 + x]; }
};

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

// The deviate the script's round keeps as its spare (a fresh source, two
// calls: 0, then the spare).
double ScriptSpare()
{
	GaussianRandom source(false, 0.0, &ScriptedUniform);
	int const calls = uniformCalls;
	source.Next();
	double const spare = source.Next();
	uniformCalls = calls;
	return spare;
}

using FPU::Chop_Add;
using FPU::Chop_Multiply;
using FPU::Chop_Subtract;

// VERIFIES 0x5A2F50
void TestWalkHeights()
{
	MapSeedClass & seed = MapSeedClass::Instance;
	int const savedRugged = seed.Ruggedness;
	GaussianRandom const savedGaussian = MapSeedGaussian;

	// Ruggedness 9: 9 * 0.0025 is below 0.025, nothing is done (not even
	// the rounding).
	{
		SmallGrid grid;
		grid(2, 1).Coords = W20r::At(2, 1);
		grid(2, 1).unknown_08 = 0.7;
		grid(0, 0).unknown_08 = 0.7;
		Script(false, 0.0);
		seed.Ruggedness = 9;
		seed.WalkHeights();
		Check("walk, ruggedness 9: untouched", grid(2, 1).unknown_08 == 0.7 && grid(0, 0).unknown_08 == 0.7
			&& grid(2, 1).unknown_10 == 0.0 && uniformCalls == 0);
	}

	// No record with a position: the rounding alone, half away from zero,
	// over every record; no draws.
	{
		SmallGrid grid;
		double const before[8] = {0.7, -0.5, 2.5, -2.4, 0.49, 0.0, -0.49, 1.5};
		double const after[8] = {1.0, -1.0, 3.0, -2.0, 0.0, 0.0, 0.0, 2.0};
		for (int i = 0; i < 8; ++i) {
			grid.Records[i * 2].unknown_08 = before[i];
			grid.Records[i * 2].unknown_10 = 0.33;
		}
		Script(false, 0.0);
		seed.Ruggedness = 20;
		seed.WalkHeights();
		bool rounded = true;
		for (int i = 0; i < 8; ++i) {
			rounded = rounded && grid.Records[i * 2].unknown_08 == after[i] && grid.Records[i * 2].unknown_10 == 0.33;
		}
		Check("walk, no positions: rounded half away from zero", rounded && uniformCalls == 0);
	}

	seed.Ruggedness = 40;
	double const step = Chop_Add(Chop_Multiply(40.0, 0.0001), 0.1);
	double const slope = Chop_Multiply(40.0, 0.0025);
	double const steep = Chop_Multiply(40.0, 0.005);

	// (2, 1) has no neighbour inside: its slope twice the start slope,
	// halved; the first deviate (the spare, 2.0) over 0.025 round 0; the
	// second (0) round the rise, 0.
	{
		SmallGrid grid;
		grid(2, 1).Coords = W20r::At(2, 1);
		grid(2, 1).unknown_08 = 3.4;
		grid(2, 1).unknown_10 = 7.0;
		Script(true, 2.0);
		seed.WalkHeights();
		double const start = Chop_Multiply(Chop_Add(slope, slope), 0.5);
		double const drawn = Chop_Add(Chop_Multiply(2.0, 0.025), 0.0);
		Check("walk, alone: the slope", grid(2, 1).unknown_10 == Chop_Add(drawn, start));
		Check("walk, alone: half its height, rounded", grid(2, 1).unknown_08 == 2.0);
		Check("walk, alone: one round of the script", uniformCalls == 2 && MapSeedGaussian.HasSpare);
	}

	// (2, 2) between (1, 2) west and (2, 1) north (both without a
	// position, so read only); north west (1, 1) is outside. Their slopes
	// (1.0) leave no room under the steepest: the spread becomes half the
	// range. The rise is above 0: the step.
	{
		SmallGrid grid;
		grid(2, 2).Coords = W20r::At(2, 2);
		grid(2, 2).unknown_08 = 2.75;
		grid(1, 2).unknown_08 = 0.03;
		grid(1, 2).unknown_10 = 1.0;
		grid(2, 1).unknown_08 = 0.02;
		grid(2, 1).unknown_10 = 1.0;
		Script(true, 0.5);
		seed.WalkHeights();
		double height = Chop_Add(2.75, 0.03);
		height = Chop_Add(0.02, height);
		height = Chop_Multiply(height, 0.5);
		double const mean = Chop_Multiply(Chop_Add(1.0, 1.0), 0.5);
		double const low = -mean;
		double const high = Chop_Subtract(steep, mean);
		double const spread = Chop_Multiply(Chop_Subtract(high, low), 0.5);
		double const middle = Chop_Add(spread, low);
		double const drawn = Chop_Add(Chop_Multiply(0.5, spread), middle);
		Check("walk, between two: the spread case applies", -0.025 > high);
		Check("walk, between two: the slope", grid(2, 2).unknown_10 == Chop_Add(drawn, mean));
		double const ending = Chop_Add(Chop_Add(Chop_Multiply(0.0, Chop_Add(drawn, mean)), step), height);
		Check("walk, between two: the height took the step", FPU::Ftol(Chop_Add(ending, 0.5)) == 2
			&& grid(2, 2).unknown_08 == 2.0);
		Check("walk, between two: the neighbours rounded only", grid(1, 2).unknown_08 == 0.0 && grid(2, 1).unknown_08 == 0.0
			&& grid(1, 2).unknown_10 == 1.0 && grid(2, 1).unknown_10 == 1.0);
	}

	// Kept clear (+0x45): the height no lower than 0, the slope 0.0025.
	{
		SmallGrid grid;
		grid(2, 1).Coords = W20r::At(2, 1);
		grid(2, 1).unknown_08 = -1.4;
		grid(2, 1).unknown_bool_45 = true;
		Script(true, 0.04);
		seed.WalkHeights();
		double const drawn = Chop_Add(Chop_Multiply(0.04, 0.025), 0.0);
		Check("walk, kept clear: the slope from 0.0025", grid(2, 1).unknown_10 == Chop_Add(drawn, 0.0025));
		Check("walk, kept clear: the height from 0", grid(2, 1).unknown_08 == 0.0);
	}

	// A deviate past the bounds is drawn again: the spare 10 (0.25 above
	// 0.1975) gives way to the script's 0; then its spare.
	{
		SmallGrid grid;
		grid(2, 1).Coords = W20r::At(2, 1);
		grid(2, 1).unknown_bool_45 = true;
		Script(true, 10.0);
		double const spare = ScriptSpare();
		seed.WalkHeights();
		Check("walk, drawn again: the slope 0.0025 + 0", grid(2, 1).unknown_10 == 0.0025);
		double const ending = Chop_Add(Chop_Add(Chop_Multiply(spare, 0.0025), 0.0), 0.0);
		Check("walk, drawn again: the spare used next", ending > 0.0 && ending < 0.5 && grid(2, 1).unknown_08 == 0.0
			&& uniformCalls == 2 && !MapSeedGaussian.HasSpare);
	}
	seed.Ruggedness = savedRugged;
	MapSeedGaussian = savedGaussian;
}

bool Shaped(int x, int y, int level, int slope, int tile)
{
	CellClass const & cell = world.At(x, y);
	if (cell.Level == level && cell.SlopeIndex == slope && cell.IsoTileTypeIndex == tile) {
		return true;
	}
	std::printf("  (%d, %d): level %d slope %d tile %d\n", x, y, cell.Level, cell.SlopeIndex, cell.IsoTileTypeIndex);
	return false;
}

void Ramp(int x, int y, int slope)
{
	C(x, y)->SlopeIndex = static_cast<unsigned char>(slope);
	C(x, y)->IsoTileTypeIndex = 1 + slope;
	C(x, y)->SubTileIndex = 3;
}

bool Flat(int x, int y, int level)
{
	CellClass const & cell = world.At(x, y);
	if (cell.Level == level && cell.SlopeIndex == 0 && cell.IsoTileTypeIndex == 0xFFFF && cell.SubTileIndex == 0) {
		return true;
	}
	std::printf("  (%d, %d): level %d slope %d tile %d sub %d\n", x, y, cell.Level, cell.SlopeIndex,
		cell.IsoTileTypeIndex, cell.SubTileIndex);
	return false;
}

// VERIFIES 0x5A35F0
void TestCreateHills()
{
	MapSeedClass & seed = MapSeedClass::Instance;
	int const savedRugged = seed.Ruggedness;
	seed.Ruggedness = 0; // WalkHeights does nothing: the records' heights are the test's

	// (6, 6) at 1.7 above its level: one step (Ftol), its four corners up:
	// level 1, the eight round it ramps.
	Clean();
	(*records)(6, 6).unknown_08 = 1.7;
	seed.CreateHills();
	Check("hills, 1.7: the grid freed", RMG::Corners == nullptr);
	Check("hills, 1.7: (6, 6) at level 1, clear", Shaped(6, 6, 1, 0, 1));
	Check("hills, 1.7: the row above", Shaped(5, 5, 0, 5, 6) && Shaped(6, 5, 0, 2, 3) && Shaped(7, 5, 0, 6, 7));
	Check("hills, 1.7: the sides", Shaped(5, 6, 0, 1, 2) && Shaped(7, 6, 0, 3, 4));
	Check("hills, 1.7: the row below", Shaped(5, 7, 0, 8, 9) && Shaped(6, 7, 0, 4, 5) && Shaped(7, 7, 0, 7, 8));
	Check("hills, 1.7: beyond untouched", Shaped(4, 4, 0, 0, 0xFFFF) && Shaped(8, 8, 0, 0, 0xFFFF));

	// Lowered: a map at level 1, (6, 6) at -1.2: one step down (Ftol of
	// -1.2), its four corners to 0. The records after it pull their cells
	// back to their own level: (7, 6) raises its top and left corners
	// again, (5, 7) its right one, so only grid (5, 5) stays down; its
	// four cells are slopes 11, 12, 9 and 10 round a square, flattened a
	// level up; the cells whose corners moved and came back are clear at
	// level 1.
	Clean();
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			C(x, y)->Level = 1;
		}
	}
	(*records)(6, 6).unknown_08 = -1.2;
	seed.CreateHills();
	Check("hills, -1.2: the dip flattened a level up", Flat(5, 5, 1) && Flat(6, 5, 1) && Flat(6, 6, 1) && Flat(5, 6, 1));
	Check("hills, -1.2: the cells of the corners moved back: clear", Shaped(7, 5, 1, 0, 1) && Shaped(7, 6, 1, 0, 1)
		&& Shaped(5, 7, 1, 0, 1) && Shaped(6, 7, 1, 0, 1) && Shaped(7, 7, 1, 0, 1));
	Check("hills, -1.2: beyond untouched", Shaped(4, 4, 1, 0, 0xFFFF) && Shaped(8, 8, 1, 0, 0xFFFF));

	// A raised corner made of four ramps (slopes 5, 6, 7, 8 round a
	// square) and a lowered one (11, 12, 9, 10) are flattened, the second
	// a level up; three of four are left.
	Clean();
	Ramp(8, 8, 5);
	Ramp(9, 8, 6);
	Ramp(9, 9, 7);
	Ramp(8, 9, 8);
	Ramp(5, 6, 11);
	Ramp(6, 6, 12);
	Ramp(6, 7, 9);
	Ramp(5, 7, 10);
	Ramp(10, 10, 5);
	Ramp(11, 10, 6);
	Ramp(11, 11, 7);
	seed.CreateHills();
	Check("hills, a raised corner: flat at level 0", Flat(8, 8, 0) && Flat(9, 8, 0) && Flat(9, 9, 0) && Flat(8, 9, 0));
	Check("hills, a lowered corner: flat a level up", Flat(5, 6, 1) && Flat(6, 6, 1) && Flat(6, 7, 1) && Flat(5, 7, 1));
	Check("hills, three of four: left", Shaped(10, 10, 0, 5, 6) && Shaped(11, 10, 0, 6, 7) && Shaped(11, 11, 0, 7, 8)
		&& C(10, 10)->SubTileIndex == 3);
	seed.Ruggedness = savedRugged;
	Clean();
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	static W10a::World theWorld;
	worldPointer = &theWorld;
	MakeTypes();
	MapClass & map = MapClass::Instance;
	LTRBStruct const savedBounds = map.MapCoordBounds;
	int const savedClear = IsometricTileTypeClass::ClearTile;
	map.MapCoordBounds = LTRBStruct{1, 1, 15, 15};
	IsometricTileTypeClass::ClearTile = 1;
	{
		W20r::TileSets sets;
		int const savedRamp = IsometricTileTypeClass::RampBase;
		IsometricTileTypeClass::RampBase = 2;
		W10a::LentArray<IsometricTileTypeClass *> lentTiles(IsometricTileTypeClass::Array, types->TileItems, 24);
		{
			W20r::Grid grid;
			records = &grid;
			walked = W20r::WalkedCells();
			Check("fixture: the cells the tests look at are walked", Walked(7, 7) && Walked(10, 10) && Walked(3, 2)
				&& Walked(8, 8) && Walked(5, 6) && Walked(6, 6));
			TestMarkHillEdges();
			TestCreateHills();
			records = nullptr;
		}
		TestWalkHeights();
		IsometricTileTypeClass::RampBase = savedRamp;
	}
	IsometricTileTypeClass::ClearTile = savedClear;
	map.MapCoordBounds = savedBounds;

	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w27b18_hills: all passed\n");
	return 0;
}
