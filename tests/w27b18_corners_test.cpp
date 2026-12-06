// The random-map generator's corner grid (wave 27, w27b18): RMG::CanReshape,
// BuildCornersAround, BuildCorners, ApplyCorners, SpreadCorner, MoveCorners,
// CornerBase and CornerMask.
//
// Expected values by hand from the disassembly (no model). The world is
// W10a's map (legal cells 4 < x + y <= 26, x and y less than 4 apart) with
// W20r's grid of records (the generator's map the same diamond, MapWidth 4,
// MapLimit 26). MapCoordBounds is the game's shape (Left = Top = 1, Right =
// Bottom = 15, so the cells the map's walk visits, up to 15, have their
// four corners on the grid): BuildCorners makes a 16 x 16 grid from CornerLeft =
// CornerTop = 1, so grid corner (gx, gy) is the top corner of cell
// (gx + 1, gy + 1); a cell's corners in slope order are (x - 1, y - 1) top,
// (x, y - 1) right, (x, y) bottom and (x - 1, y) left. The slope table
// 0x83FF18 is the one w26c13 and w26c18 pin. The tile types (w26c18's):
// ClearTile 1, RampBase 2 (slope k: tile 1 + k), all Morphable but tile 22.
#include "w20r_common.h"

#include "object/objectclass.h"
#include "runtime/uppervectors.h"
#include "runtime/vectorclass.h"

#include <cstdio>
#include <vector>

namespace {

using W20r::Check;
using W20r::CheckIs;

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
		types->Tiles[i].Morphable = i != 22;
		types->Tiles[i].Image = types->Files[slope].AsImage();
		types->TileItems[i] = &types->Tiles[i];
	}
}

W20r::Grid * records = nullptr;

void Clean()
{
	world.Reset();
	for (int y = 0; y < 18; ++y) {
		for (int x = 0; x < 16; ++x) {
			records->Records[y * 16 + x].unknown_bool_45 = false;
		}
	}
	delete[] RMG::Corners;
	RMG::Corners = nullptr;
	RMG::CornerUndo.Clear();
}

// A grid of `columns` x `rows` corners at `height`, Locked and Changed
// false.
void NewGrid(int columns, int rows, int left, int top, int height)
{
	delete[] RMG::Corners;
	RMG::CornerColumns = columns;
	RMG::CornerRows = rows;
	RMG::CornerLeft = left;
	RMG::CornerTop = top;
	RMG::Corners = new RMGCornerStruct[columns * rows]();
	for (int i = 0; i < columns * rows; ++i) {
		RMG::Corners[i].Height = height;
	}
}

RMGCornerStruct & G(int x, int y)
{
	return RMG::Corners[RMG::CornerColumns * y + x];
}

CellClass * C(int x, int y)
{
	return &world.At(x, y);
}

bool Undo(int index, int x, int y, int height)
{
	if (index >= RMG::CornerUndo.Count) {
		return false;
	}
	UndoInfoStruct const & entry = RMG::CornerUndo.Items[index];
	return entry.unknown_00 == x && entry.unknown_04 == y && entry.unknown_08 == height;
}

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

// Level, slope and tile of a cell.
bool Shaped(int x, int y, int level, int slope, int tile)
{
	CellClass const & cell = world.At(x, y);
	if (cell.Level == level && cell.SlopeIndex == slope && cell.IsoTileTypeIndex == tile) {
		return true;
	}
	std::printf("  (%d, %d): level %d slope %d tile %d\n", x, y, cell.Level, cell.SlopeIndex, cell.IsoTileTypeIndex);
	return false;
}

// VERIFIES 0x6B2520
void TestCanReshape()
{
	Clean();
	Check("can reshape: a clean cell inside", RMG::CanReshape(C(6, 6)));
	Check("can reshape: X + Y 4 is outside", !RMG::CanReshape(C(2, 2)));
	Check("can reshape: X + Y 5 is inside", RMG::CanReshape(C(2, 3)));
	Check("can reshape: X - Y 4 is outside", !RMG::CanReshape(C(9, 5)));
	Check("can reshape: Y - X 4 is outside", !RMG::CanReshape(C(5, 9)));
	Check("can reshape: X + Y 26 is inside, 27 outside", RMG::CanReshape(C(13, 13)) && !RMG::CanReshape(C(14, 13)));
	C(6, 6)->OverlayTypeIndex = 0;
	Check("can reshape: any overlay forbids", !RMG::CanReshape(C(6, 6)));
	C(6, 6)->OverlayTypeIndex = -1;
	Standing infantry(AbstractType::Infantry);
	C(6, 6)->FirstObject = &infantry;
	Check("can reshape: any object forbids (even infantry)", !RMG::CanReshape(C(6, 6)));
	C(6, 6)->FirstObject = nullptr;
	(*records)(6, 6).unknown_bool_45 = true;
	Check("can reshape: a record kept clear (+0x45) forbids", !RMG::CanReshape(C(6, 6)));
	(*records)(6, 6).unknown_bool_45 = false;
	C(6, 6)->IsoTileTypeIndex = 5;
	Check("can reshape: a morphable tile", RMG::CanReshape(C(6, 6)));
	C(6, 6)->IsoTileTypeIndex = 22;
	Check("can reshape: a tile that is not morphable", !RMG::CanReshape(C(6, 6)));
	C(6, 6)->IsoTileTypeIndex = 24;
	Check("can reshape: a tile past the array is taken as morphable", RMG::CanReshape(C(6, 6)));
	C(6, 6)->IsoTileTypeIndex = 0xFFFF;
	Check("can reshape: no tile (0xFFFF)", RMG::CanReshape(C(6, 6)));
	Clean();
}

// VERIFIES 0x6B4100
void TestCornerBase()
{
	Clean();
	NewGrid(16, 16, 1, 1, 0);
	// Cell (6, 6): grid (5, 5), (6, 5), (6, 6), (5, 6); (7, 7) and (4, 5)
	// are not its corners.
	G(5, 5).Height = 30;
	G(6, 5).Height = 45;
	G(6, 6).Height = 47;
	G(5, 6).Height = 31;
	G(7, 7).Height = -100;
	G(4, 5).Height = -50;
	CheckIs("corner base: the lowest of its four corners / 15", RMG::CornerBase(C(6, 6)), 2);
	G(5, 6).Height = 14;
	CheckIs("corner base: 14 / 15 is 0", RMG::CornerBase(C(6, 6)), 0);
	G(5, 6).Height = -16;
	CheckIs("corner base: -16 / 15 is -1 (toward zero)", RMG::CornerBase(C(6, 6)), -1);
	G(5, 6).Height = -14;
	CheckIs("corner base: -14 / 15 is 0", RMG::CornerBase(C(6, 6)), 0);
	G(5, 5).Height = G(6, 5).Height = G(6, 6).Height = G(5, 6).Height = 2000;
	CheckIs("corner base: corners above 1000 give 1000 / 15", RMG::CornerBase(C(6, 6)), 66);
	G(5, 5).Height = G(6, 5).Height = G(6, 6).Height = G(5, 6).Height = 30;
	C(6, 6)->Level = -2;
	C(6, 6)->OverlayTypeIndex = 3;
	CheckIs("corner base: may not be reshaped: its own level, signed", RMG::CornerBase(C(6, 6)), -2);
	C(6, 6)->OverlayTypeIndex = -1;
	C(6, 6)->Level = 3;
	(*records)(6, 6).unknown_bool_45 = true;
	CheckIs("corner base: kept clear (+0x45): its own level", RMG::CornerBase(C(6, 6)), 3);
	(*records)(6, 6).unknown_bool_45 = false;
	CheckIs("corner base: reshapeable again: the corners", RMG::CornerBase(C(6, 6)), 2);
	Clean();
}

// VERIFIES 0x6B4240
void TestCornerMask()
{
	Clean();
	NewGrid(16, 16, 1, 1, 15);
	CellClass * const cell = C(6, 6);
	CheckIs("corner mask: flat, up: all four", RMG::CornerMask(cell, 1), 0xF);
	CheckIs("corner mask: flat, down: all four", RMG::CornerMask(cell, -1), 0xF);
	G(6, 6).Locked = true;
	CheckIs("corner mask: flat, the bottom corner locked", RMG::CornerMask(cell, 1), 0xB);
	G(6, 6).Locked = false;
	G(5, 5).Height = 0;
	G(6, 5).Height = 15;
	G(6, 6).Height = 30;
	G(5, 6).Height = 15;
	CheckIs("corner mask: up: those below the highest", RMG::CornerMask(cell, 1), 0xB);
	CheckIs("corner mask: down: those above the lowest", RMG::CornerMask(cell, -1), 0xE);
	CheckIs("corner mask: direction 0 is down", RMG::CornerMask(cell, 0), 0xE);
	G(6, 5).Locked = true;
	CheckIs("corner mask: up, the right corner locked", RMG::CornerMask(cell, 1), 0x9);
	G(6, 5).Locked = false;
	G(5, 5).Height = G(6, 5).Height = G(6, 6).Height = G(5, 6).Height = -5;
	CheckIs("corner mask: all at -5, up: the highest starts at -1, so all", RMG::CornerMask(cell, 1), 0xF);
	CheckIs("corner mask: all at -5, down: none", RMG::CornerMask(cell, -1), 0);
	G(5, 5).Height = G(6, 5).Height = G(6, 6).Height = G(5, 6).Height = -1;
	CheckIs("corner mask: all at -1: flat", RMG::CornerMask(cell, -1), 0xF);
	Clean();
}

// VERIFIES 0x6B3A80
void TestSpreadCorner()
{
	// A 7 x 7 grid at 0, its middle at 30, raised: the eight round it
	// brought to 15, each listed with its old height in loop order.
	Clean();
	NewGrid(7, 7, 0, 0, 0);
	G(3, 3).Height = 30;
	Check("spread up: true", RMG::SpreadCorner(3, 3, 1, false));
	bool ring = true;
	for (int y = 0; y < 7; ++y) {
		for (int x = 0; x < 7; ++x) {
			bool const near = x >= 2 && x <= 4 && y >= 2 && y <= 4 && !(x == 3 && y == 3);
			ring = ring && G(x, y).Height == (near ? 15 : x == 3 && y == 3 ? 30 : 0) && G(x, y).Changed == near;
		}
	}
	Check("spread up: the ring at 15 and changed, the rest as it was", ring);
	Check("spread up: listed row by row with the old height", RMG::CornerUndo.Count == 8 && Undo(0, 2, 2, 0)
		&& Undo(1, 3, 2, 0) && Undo(2, 4, 2, 0) && Undo(3, 2, 3, 0) && Undo(4, 4, 3, 0) && Undo(5, 2, 4, 0)
		&& Undo(6, 3, 4, 0) && Undo(7, 4, 4, 0));

	// Lowered: the ring at 30 brought to the middle + 15.
	Clean();
	NewGrid(7, 7, 0, 0, 30);
	G(3, 3).Height = 0;
	Check("spread down: true, the ring at 15", RMG::SpreadCorner(3, 3, -1, false) && G(2, 2).Height == 15
		&& G(4, 4).Height == 15 && G(1, 1).Height == 30 && RMG::CornerUndo.Count == 8 && Undo(0, 2, 2, 30));

	// At the grid's edge: unforced, the first neighbour off the grid
	// fails at once; forced, those off the grid are passed over.
	Clean();
	NewGrid(7, 7, 0, 0, 0);
	G(0, 0).Height = 30;
	Check("spread at the edge: false, nothing moved", !RMG::SpreadCorner(0, 0, 1, false) && G(1, 0).Height == 0
		&& RMG::CornerUndo.Count == 0);
	Check("spread at the edge, forced: true", RMG::SpreadCorner(0, 0, 1, true));
	Check("spread at the edge, forced: the three on the grid", G(1, 0).Height == 15 && G(0, 1).Height == 15
		&& G(1, 1).Height == 15 && RMG::CornerUndo.Count == 3 && Undo(0, 1, 0, 0) && Undo(1, 0, 1, 0) && Undo(2, 1, 1, 0));

	// A locked neighbour more than a level away fails the spread, forced
	// or not; within a level it is passed over.
	Clean();
	NewGrid(7, 7, 0, 0, 0);
	G(3, 3).Height = 30;
	G(2, 2).Locked = true;
	Check("spread, locked far: false", !RMG::SpreadCorner(3, 3, 1, false));
	Check("spread, locked far, forced: false too", !RMG::SpreadCorner(3, 3, 1, true));
	Check("spread, locked far: stopped at the first neighbour", G(3, 2).Height == 0 && RMG::CornerUndo.Count == 0);
	G(2, 2).Height = 20;
	Check("spread, locked within a level: true", RMG::SpreadCorner(3, 3, 1, false));
	Check("spread, locked within a level: kept, the rest moved", G(2, 2).Height == 20 && !G(2, 2).Changed
		&& G(3, 2).Height == 15 && RMG::CornerUndo.Count == 7 && Undo(0, 3, 2, 0));

	// Forced, a locked corner with +0x06 is moved like any other but not
	// spread from: (1, 1) at -20 is a neighbour of (2, 2) only.
	Clean();
	NewGrid(7, 7, 0, 0, 0);
	G(3, 3).Height = 30;
	G(2, 2).Locked = true;
	G(2, 2).unknown_06 = true;
	G(1, 1).Height = -20;
	Check("spread, +0x06 unforced: locked", !RMG::SpreadCorner(3, 3, 1, false));
	Check("spread, +0x06 forced: true", RMG::SpreadCorner(3, 3, 1, true));
	Check("spread, +0x06 forced: moved, listed", G(2, 2).Height == 15 && G(2, 2).Changed && Undo(0, 2, 2, 0));
	Check("spread, +0x06 forced: not spread from", G(1, 1).Height == -20 && !G(1, 1).Changed);

	// Raised, a neighbour higher than the middle is not moved but spread
	// from at its own height: its ring (the middle among them) to 45.
	Clean();
	NewGrid(7, 7, 0, 0, 30);
	G(2, 2).Height = 60;
	Check("spread up past a higher one: true", RMG::SpreadCorner(3, 3, 1, false));
	Check("spread up past a higher one: it stays", G(2, 2).Height == 60 && !G(2, 2).Changed);
	Check("spread up past a higher one: its ring at 45, the middle too", G(1, 1).Height == 45 && G(3, 1).Height == 45
		&& G(1, 3).Height == 45 && G(3, 3).Height == 45 && G(3, 3).Changed && G(4, 4).Height == 30);
	Check("spread up past a higher one: listed from its loop", RMG::CornerUndo.Count == 8 && Undo(0, 1, 1, 30)
		&& Undo(1, 2, 1, 30) && Undo(2, 3, 1, 30) && Undo(3, 1, 2, 30) && Undo(4, 3, 2, 30) && Undo(5, 1, 3, 30)
		&& Undo(6, 2, 3, 30) && Undo(7, 3, 3, 30));
	Clean();
}

// VERIFIES 0x6B3E60
void TestMoveCorners()
{
	// Cell (6, 6): grid (5, 5) .. (6, 6) (CornerLeft = CornerTop = 1).
	Clean();
	NewGrid(16, 16, 1, 1, 0);
	RMG::CornerUndo.AddItem(UndoInfoStruct{1, 2, 3});
	Check("move: the top corner up: true", RMG::MoveCorners(CellStruct{6, 6}, 1, 1, false));
	Check("move: (5, 5) at 15, changed", G(5, 5).Height == 15 && G(5, 5).Changed && G(6, 5).Height == 0);
	Check("move: the list emptied first, then the move", RMG::CornerUndo.Count == 1 && Undo(0, 5, 5, 0));

	// The mask's bits: 1 top, 2 right, 4 bottom, 8 left.
	int const bits[4] = {2, 4, 8, 0xF};
	CellStruct const moved[3] = {{6, 5}, {6, 6}, {5, 6}};
	for (int i = 0; i < 3; ++i) {
		Clean();
		NewGrid(16, 16, 1, 1, 0);
		RMG::MoveCorners(CellStruct{6, 6}, static_cast<unsigned>(bits[i]), 1, false);
		int raised = 0;
		for (int k = 0; k < 16 * 16; ++k) {
			raised += RMG::Corners[k].Height == 15 ? 1 : 0;
		}
		char what[64];
		std::snprintf(what, sizeof(what), "move: mask %d raises grid (%d, %d) alone", bits[i], moved[i].X, moved[i].Y);
		Check(what, raised == 1 && G(moved[i].X, moved[i].Y).Height == 15);
	}
	Clean();
	NewGrid(16, 16, 1, 1, 0);
	Check("move: all four: true", RMG::MoveCorners(CellStruct{6, 6}, 0xF, 1, false));
	Check("move: all four listed row by row", RMG::CornerUndo.Count == 4 && Undo(0, 5, 5, 0) && Undo(1, 6, 5, 0)
		&& Undo(2, 5, 6, 0) && Undo(3, 6, 6, 0));

	// Out of 0 .. 180: back where it was, changed, not listed.
	Clean();
	NewGrid(16, 16, 1, 1, 180);
	Check("move: above 180: true", RMG::MoveCorners(CellStruct{6, 6}, 1, 1, false));
	Check("move: above 180: kept at 180, changed, not listed", G(5, 5).Height == 180 && G(5, 5).Changed
		&& RMG::CornerUndo.Count == 0);
	Clean();
	NewGrid(16, 16, 1, 1, 0);
	Check("move: below 0: true, kept at 0, changed, not listed", RMG::MoveCorners(CellStruct{6, 6}, 1, -1, false)
		&& G(5, 5).Height == 0 && G(5, 5).Changed && RMG::CornerUndo.Count == 0);

	// A locked corner: unforced, the moves so far undone (their Changed
	// left set), false; forced, passed over.
	Clean();
	NewGrid(16, 16, 1, 1, 0);
	G(6, 6).Locked = true;
	Check("move: locked: false", !RMG::MoveCorners(CellStruct{6, 6}, 0xF, 1, false));
	Check("move: locked: the three back at 0, still changed", G(5, 5).Height == 0 && G(6, 5).Height == 0
		&& G(5, 6).Height == 0 && G(5, 5).Changed && G(6, 5).Changed && G(5, 6).Changed && !G(6, 6).Changed);
	Check("move: locked: the list emptied", RMG::CornerUndo.Count == 0 && RMG::CornerUndo.Items == nullptr);
	Clean();
	NewGrid(16, 16, 1, 1, 0);
	G(6, 6).Locked = true;
	Check("move: locked, forced: true", RMG::MoveCorners(CellStruct{6, 6}, 0xF, 1, true));
	Check("move: locked, forced: the other three", G(5, 5).Height == 15 && G(6, 5).Height == 15 && G(5, 6).Height == 15
		&& G(6, 6).Height == 0 && !G(6, 6).Changed && RMG::CornerUndo.Count == 3);

	// A spread that fails undoes everything listed: (5, 5) from 15 to 30
	// brings seven of its ring to 15, then meets the locked (6, 6).
	Clean();
	NewGrid(16, 16, 1, 1, 0);
	G(5, 5).Height = 15;
	G(6, 6).Locked = true;
	Check("move: spread fails: false", !RMG::MoveCorners(CellStruct{6, 6}, 1, 1, false));
	Check("move: spread fails: all heights back", G(5, 5).Height == 15 && G(4, 4).Height == 0 && G(5, 6).Height == 0
		&& G(6, 5).Height == 0 && RMG::CornerUndo.Count == 0);
	Check("move: spread fails: the ring still marked changed", G(4, 4).Changed && G(5, 6).Changed && !G(6, 6).Changed);

	// At the grid's corner: the spread runs off the grid.
	Clean();
	NewGrid(16, 16, 1, 1, 0);
	Check("move: off the grid: false, back at 0", !RMG::MoveCorners(CellStruct{1, 1}, 1, 1, false) && G(0, 0).Height == 0);
	Check("move: off the grid, forced: true, moved", RMG::MoveCorners(CellStruct{1, 1}, 1, 1, true) && G(0, 0).Height == 15
		&& RMG::CornerUndo.Count == 1);
	Clean();
}

// VERIFIES 0x6B3850
void TestApplyCorners()
{
	// One corner up: the four cells round it get the ramps of slopes 7, 8,
	// 5 and 6 at level 0.
	Clean();
	NewGrid(16, 16, 1, 1, 0);
	G(5, 5).Height = 15;
	G(5, 5).Changed = true;
	Check("apply: true", RMG::ApplyCorners());
	Check("apply: the grid freed", RMG::Corners == nullptr);
	Check("apply: (6, 6) slope 7", Shaped(6, 6, 0, 7, 8));
	Check("apply: (5, 6) slope 8", Shaped(5, 6, 0, 8, 9));
	Check("apply: (5, 5) slope 5", Shaped(5, 5, 0, 5, 6));
	Check("apply: (6, 5) slope 6", Shaped(6, 5, 0, 6, 7));
	Check("apply: (7, 7) untouched", Shaped(7, 7, 0, 0, 0xFFFF));

	// The same with an overlay on (6, 6): it is not reshaped.
	Clean();
	NewGrid(16, 16, 1, 1, 0);
	G(5, 5).Height = 15;
	G(5, 5).Changed = true;
	C(6, 6)->OverlayTypeIndex = 4;
	RMG::ApplyCorners();
	Check("apply: an overlaid cell kept", Shaped(6, 6, 0, 0, 0xFFFF) && Shaped(5, 5, 0, 5, 6));

	// A plateau's four corners at 30, one changed: the cell at level 2,
	// clear; the cells beside it span 30 and are passed over.
	Clean();
	NewGrid(16, 16, 1, 1, 0);
	G(8, 8).Height = G(9, 8).Height = G(9, 9).Height = G(8, 9).Height = 30;
	G(9, 9).Changed = true;
	RMG::ApplyCorners();
	Check("apply: a plateau cell at level 2, clear", Shaped(9, 9, 2, 0, 1));
	Check("apply: corners 30 apart: kept", Shaped(10, 10, 0, 0, 0xFFFF) && Shaped(9, 10, 0, 0, 0xFFFF)
		&& Shaped(10, 9, 0, 0, 0xFFFF));

	// No slope fits (a corner at 7): the level is written, the slope and
	// tile are not.
	Clean();
	NewGrid(16, 16, 1, 1, 30);
	G(4, 6).Height = 37;
	G(4, 6).Changed = true;
	C(4, 6)->Level = 5;
	C(4, 6)->SlopeIndex = 3;
	C(4, 6)->IsoTileTypeIndex = 4;
	RMG::ApplyCorners();
	Check("apply: no slope fits: level 2, slope and tile kept", Shaped(4, 6, 2, 3, 4));

	// The highest corner starts at 0: four corners at -30 span 30 and are
	// passed over; at -15 they make level -1, clear.
	Clean();
	NewGrid(16, 16, 1, 1, 0);
	G(5, 5).Height = G(6, 5).Height = G(6, 6).Height = G(5, 6).Height = -30;
	G(5, 5).Changed = true;
	RMG::ApplyCorners();
	Check("apply: all corners at -30: kept", Shaped(6, 6, 0, 0, 0xFFFF));
	Clean();
	NewGrid(16, 16, 1, 1, 0);
	G(5, 5).Height = G(6, 5).Height = G(6, 6).Height = G(5, 6).Height = -15;
	G(5, 5).Changed = true;
	RMG::ApplyCorners();
	Check("apply: all corners at -15: level -1, clear", Shaped(6, 6, -1, 0, 1));
	Clean();
}

// VERIFIES 0x6B2A70
void TestBuildCorners()
{
	Clean();
	RMG::Corners = new RMGCornerStruct[4]();
	RMG::CornerColumns = RMG::CornerRows = 2;
	C(6, 6)->Level = 2;
	C(7, 6)->Level = 1;
	C(7, 6)->SlopeIndex = 7; // top corner raised
	C(8, 6)->Level = 1;
	C(8, 6)->SlopeIndex = 5; // bottom corner raised: its top is 0
	C(13, 13)->Level = 3;
	C(14, 11)->Level = 2;
	C(4, 1)->Level = 1;
	Standing building(AbstractType::Building);
	C(9, 9)->FirstObject = &building;
	(*records)(7, 9).unknown_bool_45 = true;
	C(12, 10)->IsoTileTypeIndex = 22; // not morphable
	RMG::BuildCorners();
	Check("build: 16 x 16 from (1, 1)", RMG::CornerColumns == 16 && RMG::CornerRows == 16 && RMG::CornerLeft == 1
		&& RMG::CornerTop == 1 && RMG::Corners != nullptr);
	CheckIs("build: (5, 5): cell (6, 6) at level 2", G(5, 5).Height, 30);
	CheckIs("build: (6, 5): slope 7's top plus a level", G(6, 5).Height, 30);
	CheckIs("build: (7, 5): slope 5's top (0) plus a level", G(7, 5).Height, 15);
	Check("build: a plain corner unlocked, unchanged", !G(5, 5).Locked && !G(5, 5).Changed && G(3, 3).Height == 0);
	CheckIs("build: (12, 13): its cell outside, the one north of it", G(12, 13).Height, 45);
	CheckIs("build: (14, 11): north outside too, the north west one", G(14, 11).Height, 30);
	CheckIs("build: (4, 0): the west one", G(4, 0).Height, 15);
	Check("build: those three unlocked", !G(12, 13).Locked && !G(14, 11).Locked && !G(4, 0).Locked);
	Check("build: (0, 0): no cell inside: locked at 0", G(0, 0).Locked && G(0, 0).Height == 0);
	Check("build: a building locks the four corners of its cell", G(8, 8).Locked && G(8, 9).Locked && G(9, 9).Locked
		&& G(9, 8).Locked);
	Check("build: the corners past them unlocked", !G(10, 10).Locked && !G(7, 7).Locked && !G(10, 8).Locked);
	Check("build: a record kept clear locks its four", G(6, 8).Locked && G(6, 9).Locked && G(7, 9).Locked
		&& G(7, 8).Locked);
	Check("build: a tile not morphable locks its four", G(11, 9).Locked && G(11, 10).Locked && G(12, 10).Locked
		&& G(12, 9).Locked);
	Check("build: (1, 2): its own cell inside, the others outside: unlocked", !G(1, 2).Locked);
	bool changed = false;
	for (int i = 0; i < 16 * 16; ++i) {
		changed = changed || RMG::Corners[i].Changed;
	}
	Check("build: nothing changed", !changed);
	C(9, 9)->FirstObject = nullptr;
	Clean();
}

// VERIFIES 0x6B2700
void TestBuildCornersAround()
{
	Clean();
	RMG::Corners = new RMGCornerStruct[4]();
	C(6, 6)->Level = 2;
	C(7, 7)->Level = 1;
	C(7, 7)->SlopeIndex = 7;
	C(13, 13)->Level = 3;
	Standing building(AbstractType::Building);
	Standing infantry(AbstractType::Infantry);
	C(9, 9)->FirstObject = &building;
	C(8, 6)->FirstObject = &infantry;
	RMG::BuildCornersAround(false, CellStruct{6, 6});
	Check("around (6, 6): 16 x 16 from (1, 1)", RMG::CornerColumns == 16 && RMG::CornerRows == 16
		&& RMG::CornerLeft == 1 && RMG::CornerTop == 1);
	CheckIs("around (6, 6): (5, 5) from cell (6, 6)", G(5, 5).Height, 30);
	CheckIs("around (6, 6): (6, 6): slope 7's top plus a level", G(6, 6).Height, 30);
	CheckIs("around (6, 6): (12, 13): its own cell (13, 14) only", G(12, 13).Height, 0);
	Check("around (6, 6): the building locks its cell's four", G(8, 8).Locked && G(8, 9).Locked && G(9, 9).Locked
		&& G(9, 8).Locked && !G(10, 10).Locked);
	Check("around (6, 6): infantry does not lock", !G(7, 5).Locked && !G(7, 6).Locked && !G(8, 6).Locked);
	Check("around (6, 6): an illegal cell locks", G(0, 0).Locked && G(0, 0).Height == 0);
	Check("around (6, 6): the four corners of (6, 6) get +0x06", G(5, 5).unknown_06 && G(5, 6).unknown_06
		&& G(6, 6).unknown_06 && G(6, 5).unknown_06);
	Check("around (6, 6): the others do not", !G(7, 7).unknown_06 && !G(4, 4).unknown_06 && !G(7, 5).unknown_06);
	Check("around (6, 6): the window ends at 14", G(15, 3).Height == 0 && !G(15, 3).Locked && G(3, 15).Height == 0
		&& !G(3, 15).Locked && G(14, 14).Locked && G(14, 3).Locked);

	// The window is round the cell's own coordinates as grid indices: for
	// (20, 20), grid 6 .. 14.
	RMG::BuildCornersAround(false, CellStruct{20, 20});
	Check("around (20, 20): (5, 5) outside the window", G(5, 5).Height == 0 && !G(5, 5).unknown_06);
	CheckIs("around (20, 20): (6, 6) inside it", G(6, 6).Height, 30);
	Check("around (20, 20): (8, 8) locked", G(8, 8).Locked && !G(7, 7).Locked);
	RMG::BuildCornersAround(true, CellStruct{3, 20});
	Check("around (3, 20): X from 0, Y from 6", G(5, 5).Height == 0 && G(0, 6).Locked && G(6, 6).Height == 30);
	C(9, 9)->FirstObject = nullptr;
	C(8, 6)->FirstObject = nullptr;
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
	int const savedRamp = IsometricTileTypeClass::RampBase;
	map.MapCoordBounds = LTRBStruct{1, 1, 15, 15};
	IsometricTileTypeClass::ClearTile = 1;
	IsometricTileTypeClass::RampBase = 2;
	{
		W10a::LentArray<IsometricTileTypeClass *> lentTiles(IsometricTileTypeClass::Array, types->TileItems, 24);
		W20r::Grid grid;
		records = &grid;
		walked = W20r::WalkedCells();
		bool inGrid = !walked.empty();
		for (CellClass * cell : walked) {
			inGrid = inGrid && cell->MapCoords.X >= 1 && cell->MapCoords.X <= 15 && cell->MapCoords.Y >= 1
				&& cell->MapCoords.Y <= 15;
		}
		Check("fixture: the walked cells fit the 16 x 16 grid", inGrid);
		Check("fixture: the cells the tests look at are walked", Walked(6, 6) && Walked(5, 5) && Walked(9, 9)
			&& Walked(10, 10) && Walked(4, 6) && Walked(9, 10) && Walked(10, 9));
		TestCanReshape();
		TestCornerBase();
		TestCornerMask();
		TestSpreadCorner();
		TestMoveCorners();
		TestApplyCorners();
		TestBuildCorners();
		TestBuildCornersAround();
		Clean();
		records = nullptr;
	}
	IsometricTileTypeClass::ClearTile = savedClear;
	IsometricTileTypeClass::RampBase = savedRamp;
	map.MapCoordBounds = savedBounds;

	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w27b18_corners: all passed\n");
	return 0;
}
