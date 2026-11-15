#pragma once

#include "core/basicstructures.h"

class MapRegionClass;

// The random-map generator's view of the map (wave 17b, middle range): a
// grid of RMGCellDataStruct records over the map's cells, the map's size as
// the generator copied it, and the players' start positions it found. The
// functions are Ghidra FUN_ functions of the generator's code
// (0x58B7D0-0x5AC264), named by behavior (?); the record's name and its
// region field are YRpp's (Vault.h).

// The generator's record of one cell (0x50 bytes). Only the fields the
// converted code touches are named.
struct RMGCellDataStruct
{
	// (?) What the grid's builders (0x578E60, 0x57A0C0) run on each record
	// of a new grid: everything zero but unknown_40 (-1) and
	// unknown_bool_4A (true); +0x04 and +0x4C are not written.
	RMGCellDataStruct();

	CellStruct Coords;      // +0x00
	int unknown_04;         // +0x04  left as it was
	int unknown_08[12];     // +0x08
	int MapRegionIndex;     // +0x38  YRpp: the region the cell belongs to
	int unknown_3C;         // +0x3C
	int unknown_40;         // +0x40  -1 at start
	bool unknown_bool_44;   // +0x44
	bool unknown_bool_45;   // +0x45
	bool unknown_bool_46;   // +0x46
	bool unknown_bool_47;   // +0x47
	bool unknown_bool_48;   // +0x48
	bool unknown_bool_49;   // +0x49
	bool unknown_bool_4A;   // +0x4A  true at start
	bool unknown_bool_4B;   // +0x4B
	int unknown_4C;         // +0x4C  left as it was
};
static_assert(sizeof(RMGCellDataStruct) == 0x50, "the generator's cell record");

namespace RMG {

// (?) The grid, one record per cell, Y * AStarClass::MapCellDimension + X;
// null while the generator is not running.
extern RMGCellDataStruct * Cells; // 0xABED10
// (?) The map's MapRect.Width and Width + 2 * Height as the map's setup for
// the generator (0x565C10, RadarClass::CreateEmptyMap's callee) copied
// them.
extern int MapWidth; // 0xABED04
extern int MapLimit; // 0xABED08

// (?) The players' start positions the generator found (0x58B820): the
// count, each one's cell, and each one's place on the screen in tiles
// (the pixel position / 60 and / 30).
extern int StartCount;            // 0xABED0C
extern CellStruct StartCells[9];  // 0xABE304
extern int StartTiles[9][2];      // 0xABE328
// (?) The box, in screen tiles, round the map's cells the finder looked
// at (0x58B820: the smallest X and Y tile, and the largest less the
// smallest); the generator's dialog (0x596300) clears them. Named by
// behavior.
extern int TileLeft;   // 0xABDFD4
extern int TileTop;    // 0xABDFD0
extern int TileWidth;  // 0xABEC90
extern int TileHeight; // 0xABECD0

// (?) Whether `cell` is inside the map as the generator copied it:
// X + Y above MapWidth, X - Y and Y - X below it, X + Y at most MapLimit.
// A __thiscall on the cell in the original.
bool IsInsideMap(CellStruct const & cell);

// (?) The record of `cell` (not checked, nor whether there is a grid).
RMGCellDataStruct * CellAt(CellStruct const & cell);
// (?) Record number `index` (not checked).
RMGCellDataStruct * CellAt(int index);

// (?) Sets the region of `cell`'s record when there is a grid. A
// __fastcall (`cell` in ECX, `region` in EDX).
void SetRegion(CellStruct const & cell, int region);
// (?) The region of `cell`'s record, -1 without a grid.
int Region(CellStruct const & cell);
// (?) The same two again with the arguments on the stack (the region
// placers 0x579010, 0x57A430 and 0x57B440 call these).
void SetRegion2(CellStruct const * cell, int region);
int Region2(CellStruct const * cell);

// (?) Forgets the start positions (the count to 0).
void ClearStarts();
// (?) The count of start positions.
int CountStarts();
// (?) Start position `index` in screen tiles into `tile` (X, Y), (0, 0) for
// an index outside the count. A __fastcall (`tile` in ECX, `index` in EDX).
void StartTile(Point2D * tile, int index);

// (?) The scenario (ScenarioClass::Instance; nothing without one) takes the
// start positions: NumberStartingPoints the count, StartingPoints[i] the
// position's tile (StartTile, inline) and HouseHomeCells[i] its cell, for
// each one; then StartX, StartY, Width and Height the tile box (TileLeft,
// TileTop, TileWidth, TileHeight). The count is at most 8 (the finder
// stops there); the arrays are not checked.
void StartsToScenario();

// (?) The region of MapRegionClass::Array whose ArrayIndex is `index`, null
// when none.
MapRegionClass * FindRegion(int index);

// (?) Lays tile `tileIndex` of IsometricTileTypeClass::Array on the map
// with its first cell at `origin`: for each cell of the tile (CellsAcross
// by CellsDown) that is inside the map (IsInsideMap's test) and that the
// tile file has a picture for, the map cell takes the tile, the cell
// number and the picture's ramp; its level becomes the picture's height +
// `level` - 4 unless `level` is -1; and when there is a grid, the cell's
// record takes `region`. Nothing without a tile file. A __fastcall
// (`tileIndex` in ECX, `origin` in EDX, then `region` and `level` on the
// stack).
void PlaceTile(int tileIndex, CellStruct const & origin, int region, int level);

// (?) Whether the rectangle `rect` (the cells X .. X + Width - 1 by
// Y .. Y + Height - 1) can be paved over: its four corners are inside the
// map (IsInsideMap's test, inline: top left, top right, bottom left, bottom
// right), and every cell of it, row by row, is a paved road
// (CellClass::Tile_Is_PavedRoad) only when `roads`, a paved road end
// (Tile_Is_PavedRoadEnd) only when `roadEnds`, and otherwise blank, misc
// pavement or pavement (Tile_Is_Blank, Tile_Is_MiscPave, Tile_Is_Pave).
// A __fastcall (`rect` in ECX, `roads` in DL, `roadEnds` on the stack);
// the pavement placers (0x58F2C0, 0x594870, 0x5A5B50, ...) call it.
bool CanPaveRect(RectangleStruct const * rect, bool roads, bool roadEnds);

} // namespace RMG
