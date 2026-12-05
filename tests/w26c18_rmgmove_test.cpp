// RMG::MoveCornersAround (wave 26, w26c18): a one-cell reshape round a
// cell: the corner grid made round it, its corners moved, the grid laid
// onto the map.
// VERIFIES 0x6B3CD0
//
// Expected values by hand from the disassembly, on the w26c13 harness
// (W10a's map, legal cells 4 < x + y <= 26 and x, y less than 4 apart;
// MapCoordBounds {1, 1, 14, 14}, so a 15 x 15 grid from CornerLeft =
// CornerTop = 1: grid corner (gx, gy) is the top corner of cell
// (gx + 1, gy + 1)). The corners of cell (6, 6) are grid (5, 5) top,
// (6, 5) right, (6, 6) bottom and (5, 6) left. Each slope from the
// pinned SlopeCorners table (top, right, bottom, left). As in w26c13,
// RecalcAttributes and SetupLAT keep only slopes 0 and 5 to 19 on these
// tiles, so a side ramp (1 to 4) is checked by level and slope.
#include "w10a_world.h"

#include "mapseed/rmgcells.h"
#include "object/objectclass.h"
#include "runtime/uppervectors.h"
#include "runtime/vectorclass.h"
#include "smudge/smudgetypeclass.h"

namespace {

using W10a::Check;

W10a::World * worldPointer = nullptr;
#define world (*worldPointer)

// A live object of kind `kind` standing on a cell (nothing of it is
// called but WhatAmI).
struct Standing : ObjectClass
{
	explicit Standing(AbstractType kind) : Kind(kind)
	{
		IsAlive = true;
	}
	AbstractType WhatAmI() const override
	{
		return Kind;
	}
	AbstractType Kind;
};

struct Types
{
	IsometricTileTypeClass Tiles[24];
	IsometricTileTypeClass * TileItems[24];
	W10a::TileFile Files[20];
	SmudgeTypeClass Smudges[1];
	SmudgeTypeClass * SmudgeItems[1];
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
	types->Smudges[0].Width = 1;
	types->Smudges[0].Height = 1;
	types->SmudgeItems[0] = &types->Smudges[0];
}

int Tile(int slope)
{
	return slope == 0 ? 1 : 1 + slope;
}

void Clean()
{
	world.Reset();
	for (int y = 0; y < W10a::World::Side; ++y) {
		for (int x = 0; x < W10a::World::Side; ++x) {
			CellClass & cell = world.At(x, y);
			cell.SmudgeTypeIndex = -1;
			cell.SmudgeData = 0;
			delete cell.FoggedObjects;
			cell.FoggedObjects = nullptr;
		}
	}
	W10a::World::Forget();
	delete[] RMG::Corners;
	RMG::Corners = nullptr;
}

bool Shaped(int x, int y, int level, int slope)
{
	CellClass const & cell = world.At(x, y);
	if (cell.Level == level && cell.SlopeIndex == slope && cell.IsoTileTypeIndex == Tile(slope)) {
		return true;
	}
	std::printf("  (%d, %d): level %d slope %d tile %d\n", x, y, cell.Level, cell.SlopeIndex, cell.IsoTileTypeIndex);
	return false;
}

// Level and slope only: a side ramp (slopes 1 to 4) is not one the
// harness's tiles keep (see the top of the file), so its tile is not compared,
// only that the cell was reshaped.
bool Sloped(int x, int y, int level, int slope)
{
	CellClass const & cell = world.At(x, y);
	if (cell.Level == level && cell.SlopeIndex == slope && cell.IsoTileTypeIndex != 0xFFFF) {
		return true;
	}
	std::printf("  (%d, %d): level %d slope %d tile %d\n", x, y, cell.Level, cell.SlopeIndex, cell.IsoTileTypeIndex);
	return false;
}

bool Untouched(int x, int y)
{
	CellClass const & cell = world.At(x, y);
	return cell.Level == 0 && cell.SlopeIndex == 0 && cell.IsoTileTypeIndex == 0xFFFF;
}

// Every cell from (3, 3) to (9, 9) but those listed untouched.
bool OthersUntouched(std::vector<CellStruct> const & shaped)
{
	for (int y = 3; y <= 9; ++y) {
		for (int x = 3; x <= 9; ++x) {
			bool listed = false;
			for (CellStruct const at : shaped) {
				listed = listed || (at.X == x && at.Y == y);
			}
			if (!listed && !Untouched(x, y)) {
				std::printf("  (%d, %d) touched\n", x, y);
				return false;
			}
		}
	}
	return true;
}

// The top corner of (6, 6) raised on a flat map: the four cells round
// grid (5, 5) get its ramp; CornerUndo emptied first.
void TestRaiseTop()
{
	Clean();
	RMG::CornerUndo.AddItem(UndoInfoStruct{1, 2, 3});
	Check("raise top: true", RMG::MoveCornersAround(CellStruct{6, 6}, 1, 1, false));
	Check("raise top: the grid freed", RMG::Corners == nullptr);
	Check("raise top: CornerUndo emptied", RMG::CornerUndo.Count == 0 && RMG::CornerUndo.Items == nullptr);
	Check("raise top: (6, 6) top up, slope 7", Shaped(6, 6, 0, 7));
	Check("raise top: (5, 6) right up, slope 8", Shaped(5, 6, 0, 8));
	Check("raise top: (5, 5) bottom up, slope 5", Shaped(5, 5, 0, 5));
	Check("raise top: (6, 5) left up, slope 6", Shaped(6, 5, 0, 6));
	Check("raise top: nothing else", OthersUntouched({{6, 6}, {5, 6}, {5, 5}, {6, 5}}));
}

// The mask's bits: 2 the right corner (grid (6, 5)), 8 the left (grid
// (5, 6)).
void TestMaskBits()
{
	Clean();
	Check("right: true", RMG::MoveCornersAround(CellStruct{6, 6}, 2, 1, false));
	Check("right: (6, 6) slope 8, (7, 6) 7, (6, 5) 5, (7, 5) 6",
		Shaped(6, 6, 0, 8) && Shaped(7, 6, 0, 7) && Shaped(6, 5, 0, 5) && Shaped(7, 5, 0, 6)
			&& OthersUntouched({{6, 6}, {7, 6}, {6, 5}, {7, 5}}));
	Clean();
	Check("left: true", RMG::MoveCornersAround(CellStruct{6, 6}, 8, 1, false));
	Check("left: (6, 6) slope 6, (6, 7) 7, (5, 6) 5, (5, 7) 8",
		Shaped(6, 6, 0, 6) && Shaped(6, 7, 0, 7) && Shaped(5, 6, 0, 5) && Shaped(5, 7, 0, 8)
			&& OthersUntouched({{6, 6}, {6, 7}, {5, 6}, {5, 7}}));
}

// All four corners raised: (6, 6) flat a level up, the eight round it
// ramps.
void TestRaiseAll()
{
	Clean();
	Check("raise all: true", RMG::MoveCornersAround(CellStruct{6, 6}, 0xF, 1, false));
	Check("raise all: (6, 6) at level 1, clear", Shaped(6, 6, 1, 0));
	Check("raise all: the row above", Shaped(5, 5, 0, 5) && Sloped(6, 5, 0, 2) && Shaped(7, 5, 0, 6));
	Check("raise all: the sides", Sloped(5, 6, 0, 1) && Sloped(7, 6, 0, 3));
	Check("raise all: the row below", Shaped(5, 7, 0, 8) && Sloped(6, 7, 0, 4) && Shaped(7, 7, 0, 7));
	Check("raise all: nothing else", OthersUntouched({{5, 5}, {6, 5}, {7, 5}, {5, 6}, {6, 6}, {7, 6}, {5, 7}, {6, 7}, {7, 7}}));
}

// Lowered at height 0: the move is taken back (kept at 0) but the corner
// is marked changed, so its four cells are made flat clear.
void TestLowerAtZero()
{
	Clean();
	Check("lower at 0: true", RMG::MoveCornersAround(CellStruct{6, 6}, 1, -1, false));
	Check("lower at 0: the four cells clear at level 0",
		Shaped(6, 6, 0, 0) && Shaped(5, 6, 0, 0) && Shaped(5, 5, 0, 0) && Shaped(6, 5, 0, 0)
			&& OthersUntouched({{6, 6}, {5, 6}, {5, 5}, {6, 5}}));
}

// A building on (6, 6) locks its four corners: unforced, false and the
// grid freed with nothing reshaped; forced, the corner moves (the
// building's cell itself is not reshaped).
void TestLocked()
{
	Clean();
	Standing building(AbstractType::Building);
	world.At(6, 6).FirstObject = &building;
	Check("locked: false", !RMG::MoveCornersAround(CellStruct{6, 6}, 1, 1, false));
	Check("locked: the grid freed", RMG::Corners == nullptr);
	Check("locked: nothing reshaped", OthersUntouched({}));

	Clean();
	world.At(6, 6).FirstObject = &building;
	Check("locked, forced: true", RMG::MoveCornersAround(CellStruct{6, 6}, 1, 1, true));
	Check("locked, forced: the building's cell kept", Untouched(6, 6));
	Check("locked, forced: the other three", Shaped(5, 6, 0, 8) && Shaped(5, 5, 0, 5) && Shaped(6, 5, 0, 6));
	world.At(6, 6).FirstObject = nullptr;
}

// A spread that fails: (6, 6) at level 1 puts grid (5, 5) at 15; raised
// to 30 it meets grid (4, 4) (locked by a building on (4, 4)) 30 away
// first: false, unforced, the grid freed and the map as it was.
void TestSpreadFails()
{
	Clean();
	world.At(6, 6).Level = 1;
	Standing building(AbstractType::Building);
	world.At(4, 4).FirstObject = &building;
	Check("spread fails: false", !RMG::MoveCornersAround(CellStruct{6, 6}, 1, 1, false));
	Check("spread fails: the grid freed", RMG::Corners == nullptr);
	Check("spread fails: (6, 6) still at level 1, no tile",
		world.At(6, 6).Level == 1 && world.At(6, 6).IsoTileTypeIndex == 0xFFFF);
	Check("spread fails: nothing listed", RMG::CornerUndo.Count == 0);
	world.At(4, 4).FirstObject = nullptr;
	world.At(6, 6).Level = 0;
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
	int const savedLowest = map.LowestLevel;
	int const savedClear = IsometricTileTypeClass::ClearTile;
	int const savedRamp = IsometricTileTypeClass::RampBase;
	RectangleStruct const savedView = DSurface::ViewBounds;
	map.MapCoordBounds = LTRBStruct{1, 1, 14, 14};
	IsometricTileTypeClass::ClearTile = 1;
	IsometricTileTypeClass::RampBase = 2;
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	{
		W10a::LentArray<IsometricTileTypeClass *> lentTiles(IsometricTileTypeClass::Array, types->TileItems, 24);
		W10a::LentArray<SmudgeTypeClass *> lentSmudges(SmudgeTypeClass::Array, types->SmudgeItems, 1);
		TestRaiseTop();
		TestMaskBits();
		TestRaiseAll();
		TestLowerAtZero();
		TestLocked();
		TestSpreadFails();
		Clean();
	}
	RMG::CornerUndo.Clear();
	DSurface::ViewBounds = savedView;
	IsometricTileTypeClass::ClearTile = savedClear;
	IsometricTileTypeClass::RampBase = savedRamp;
	map.LowestLevel = savedLowest;
	map.MapCoordBounds = savedBounds;

	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w26c18_rmgmove: all passed\n");
	return 0;
}
