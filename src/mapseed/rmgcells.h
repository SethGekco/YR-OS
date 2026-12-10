#pragma once

#include "core/basicstructures.h"
// UndoInfoStruct whole, not declared: VC6 builds DynamicVectorClass's
// virtual members wherever CornerUndo's declaration meets the template.
#include "runtime/uppervectors.h"

class CellClass;
class MapClass;
class MapRegionClass;

// The random-map generator's view of the map (wave 17b, middle range): a
// grid of RMGCellDataStruct records over the map's cells, the map's size as
// the generator copied it, and the players' start positions it found. The
// functions are Ghidra FUN_ functions of the generator's code
// (0x58B7D0-0x5AC264), named by behavior (?); the record's name and its
// region field are YRpp's (Vault.h).

// The generator's record of one cell (0x50 bytes). Only the fields the
// converted code touches are named.
enum class MovementZone : int; // map/mapclass.h

struct RMGCellDataStruct
{
	// (?) What the grid's builders (0x578E60, 0x57A0C0) run on each record
	// of a new grid: everything zero but unknown_40 (-1) and
	// unknown_bool_4A (true); +0x04 and +0x4C are not written.
	RMGCellDataStruct();

	CellStruct Coords;      // +0x00
	int unknown_04;         // +0x04  left as it was
	// Six doubles (YRpp lists twelve dwords; the generator's passes read
	// and write them as doubles, wave 20a). The constructor zeroes them.
	double unknown_08;      // +0x08
	double unknown_10;      // +0x10
	double unknown_18;      // +0x18
	double unknown_20;      // +0x20
	double unknown_28;      // +0x28
	double unknown_30;      // +0x30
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

// The hills' corner grid (src/mapseed/rmghills.cpp), named by behavior:
// one entry for each corner of the map's cells, (Right + 1) by (Bottom + 1)
// of MapClass::MapCoordBounds, a cell's corners at (x, y), (x + 1, y),
// (x + 1, y + 1) and (x, y + 1) less (Left, Top). 8 bytes.
struct RMGCornerStruct
{
	int Height;       // +0x00  15 a level
	bool Locked;      // +0x04  may not move (a cell round it may not be reshaped)
	bool Changed;     // +0x05  moved: its cells get their slopes again
	bool unknown_06;  // +0x06  lets a forced spread move a locked corner; never set
};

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

// (?) The four getters of that box (0x58B7E0 TileLeft, 0x58B7F0 TileTop,
// 0x58B800 TileWidth, 0x58B810 TileHeight). Named by behavior.
int Get_Tile_Left();
int Get_Tile_Top();
int Get_Tile_Width();
int Get_Tile_Height();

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
// (?) Set_Unknown_3C and Get_Unknown_3C again with the arguments on the
// stack (no caller). Named by behavior.
void Set_Unknown_3C2(CellStruct const * cell, int value);
int Get_Unknown_3C2(CellStruct const * cell);

// (?) The record word +0x3C cleared for every cell the map's cell
// iterator walks (the grid not checked; no caller). Named by behavior.
void Clear_Unknown_3C_Of_Map();
// (?) Every cell the map's cell iterator walks whose record's region (-1
// without a grid) is not `region` raised by `amount` (a byte add; no
// caller): MapRegionClass::Raise_Cells the other way round. Named by
// behavior.
void Raise_Cells_Outside(char amount, int region);
// (?) The cells of region `region` (-1 without a grid) the map's cell
// iterator walks: their Level set to `level`, or raised by `amount` (a
// byte add; no caller of either). Named by behavior.
void Set_Region_Level(int region, char level);
void Raise_Region(int region, char amount);

// (?) The patch passes' node keys as functions of their own (no caller:
// the passes compute them in line, rounded to a float): the straight-line
// distance from `from` to `cell` (Math::sqrt of the squares' sum) plus a
// draw of MapSeedRandomizer times 5 / (2^32 - 1), for the tiberium
// patches (0x5A2ED0, src/mapseed/rmgtiberium.cpp), the trees (0x5A4AE0)
// and the tile patches (0x5A4FA0, src/mapseed/rmglats.cpp); and for the
// towns (0x5A5AE0, src/mapseed/rmgtowns.cpp) the larger of the two
// distances along the axes plus a draw times 3 / (2^32 - 1). Named by
// behavior.
double Tiberium_Patch_Cost(CellStruct const * from, CellStruct const * cell);
double Tree_Patch_Cost(CellStruct const * from, CellStruct const * cell);
double Tile_Patch_Cost(CellStruct const * from, CellStruct const * cell);
double Town_Cost(CellStruct const * from, CellStruct const * cell);
// (?) A lake's node key as a function of its own (0x59D480,
// src/mapseed/rmgwater.cpp; no caller: SeedLake computes it in line): the
// distance (Math::sqrt, rounded to a float) times 0.5, plus a draw times
// 10 / (2^32 - 1), less 0.02 (a float) a step. Named by behavior.
double Lake_Cost(CellStruct const * from, CellStruct const * cell, int steps);

// (?) The record flags at +0x45 (set where a start keeps the ground
// clear) and +0x44 of `cell`'s record (a __thiscall on the cell; neither
// the cell nor the grid is checked): whether +0x45 is clear, +0x44, +0x45
// set and cleared. Clear_Reserved means to clear +0x45 in every record but
// writes the same byte, the one past the last record, count times (FIX
// RMGClearReservedPastEnd clears each record's instead). Named by behavior.
bool Is_Unreserved(CellStruct const & cell);
bool Flag_44(CellStruct const & cell);
void Reserve(CellStruct const & cell);
void Unreserve(CellStruct const & cell);
void Clear_Reserved();

// (?) The record word +0x3C: -1 in every record; set (a __fastcall, the
// value in EDX) and read for `cell` (neither checked). Named by behavior.
void Reset_Unknown_3C();
void Set_Unknown_3C(CellStruct const & cell, int value);
int Get_Unknown_3C(CellStruct const & cell);

// (?) Finds the players' start positions (0x58B820): the count to 0;
// without a scenario or a tactical view nothing more. Otherwise the
// scenario's waypoints 0 .. 7, up to the first one not defined, each its
// cell and its cell centre's pixel position in tiles (x / 60, y / 30,
// TacticalClass::LeptonsToPixels); then the box round every cell of the
// map's usable area (with the level check) in the same tiles: TileLeft
// and TileTop the smallest (from 10000), TileWidth and TileHeight the
// largest (from 0) less them; then the scenario takes them
// (StartsToScenario, in line).
void FindStarts();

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

// (?) PlaceTile's walk without laying anything: for each cell of the tile
// type `tileIndex` at `origin` that is inside the map (IsInsideMap's
// test) and that the tile file has a picture for, the grid record's flag
// +0x46 takes `value` (the grid is not tested). Nothing without a tile
// file. A __fastcall (`tileIndex` in ECX, `origin` in EDX, `value` on the
// stack). Named by behavior.
void MarkTile(int tileIndex, CellStruct const & origin, bool value);

// (?) The box round `cells`: X and Y the smallest coordinates, Width and
// Height the largest less the smallest plus one, as signed 16-bit words
// against a start of 999 for the smallest and 0 for the largest (an empty
// list gives 999, 999, -998, -998; coordinates below 0 never raise the
// largest above 0). Written into `result`, which is the answer. A
// __fastcall (`result` in ECX, `cells` in EDX). Named by behavior.
RectangleStruct * CellsRect(RectangleStruct * result, DynamicVectorClass<CellStruct> const & cells);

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

// --- The cliff and shore passes (wave 20a, rmggrid.cpp) -------------------
//
// Masks of the eight neighbours of a cell, one bit each: (X - 1, Y - 1)
// 0x40, (X, Y - 1) 0x80, (X + 1, Y - 1) 0x01, (X - 1, Y) 0x20, (X + 1, Y)
// 0x02, (X - 1, Y + 1) 0x10, (X, Y + 1) 0x08, (X + 1, Y + 1) 0x04.

// (?) The tiles of the cliff set (40) and of the shore pieces (40), each
// number's place relative to the cell the pass works on (the cliff pieces
// all at the cell but number 32, one cell on in X; the shore pieces up to
// two cells back in X and Y). Index 0 is not used. The static initializers
// 0x579320 (1 .. 40) and 0x57A9C0 (1 .. 42) fill them; the pseudocode's
// values.
extern CellStruct const CliffOffsets[41]; // 0xABDDA4
extern CellStruct const ShoreOffsets[43]; // 0xABDB64
// (?) Two numbers for each of the 42 shore pieces (0x82A7F4: the piece's
// group, 0 .. 25; 0x82A89C: its direction, 0 .. 7), constants of the
// executable's data section.
extern int const ShoreGroups[42];     // 0x82A7F4
extern int const ShoreDirections[42]; // 0x82A89C

// (?) The cliff mask of `cell` (0x579B70): a neighbour's bit is set when it
// lies on the map (MapClass::CoordinatesLegal; for (X - 1, Y - 1) the same
// test in line) four levels above `cell` and is no cliff
// (CellClass::Tile_Is_Cliff). 0 when `cell` is not on the map or its record
// is closed (unknown_bool_4A false). A __thiscall whose `this` is not read.
unsigned CliffMask(CellClass const * cell);

// (?) The shore mask of `cell` (0x57B210, a MapClass __thiscall: `map`):
// 0 when `cell` is not inside the generator's map (IsInsideMap's test), or
// with `mode` 0 has a tile (CellClass::Tile_Is_Blank false), or with `mode`
// 1 is a water tile (WaterSet .. WaterSet + 13), or its record is closed;
// the record's unknown_40 when that is not negative; otherwise each
// neighbour's bit is set when the neighbour is water (Tile_Is_Water), a
// missing neighbour counting as `cell`'s own water.
unsigned ShoreMask(MapClass const & map, CellClass const * cell, int mode);

// (?) Lays the tile DisplayClass::CurrentBuildingType names (an
// IsometricTileTypeClass; nothing otherwise) with its first cell at
// CurrentFoundation_CenterCell (0x57B440, a MapClass __thiscall). Each cell
// of the tile that lies on the map and has a picture is checked against
// the generator's regions and the tile already there, and laid
// (IsoTileTypeIndex, SubTileIndex, Level = the picture's height + `level`)
// when it is blank or its tile lies in `low` .. `high`. A conflict ends the
// walk with false (and *ok false for most of them; see the body). True
// when every cell passed, or at once for a cell of another region whose
// shore piece is of the same group. With `anyRegion` the region is not
// read and taken as 0.
bool LayTile(MapClass & map, int low, int high, int level, int region, bool * ok, bool anyRegion);

// (?) Raises `cell` by four levels when its cliff mask says it is a gap in
// a cliff (0x579010): two opposite sides, or one of the shapes the body
// lists, or a neighbour on the same line that is the same; the record
// takes `region`, and the eight neighbours are looked at again
// (recursively). False when the cell belongs to another region (and
// `region` is not -1); true otherwise.
bool RaiseCliffGap(CellClass * cell, int region);

// (?) Lays a cliff piece at `cell` for its cliff mask (0x579620, a MapClass
// __thiscall): the piece is chosen from the mask, the masks of two
// neighbours and a draw MapSeed_RandomRanged(0, 5); LayTile lays it at
// `cell`'s level. True when no piece fits or it was laid.
bool PlaceCliffPiece(MapClass & map, CellClass * cell, int region);

// (?) The cliff pass (0x578E60, a MapClass __thiscall; `unused` is not
// read): with a grid of its own while there is none (freed again at the
// end), every record open (unknown_bool_4A), no foundation shown; first
// every cell gets RaiseCliffGap, then every flat blank cell
// PlaceCliffPiece, each walk stopping at the first false. The placement
// state is cleared at the end (CurrentBuildingType null, CurrentBuilding
// deleted). Returns the last answer.
bool BuildCliffs(MapClass & map, int unused, int region);

// (?) Fills `cell` with water when its shore mask says it is a gap in a
// shore (0x57A430, a MapClass __thiscall; the same shapes as
// RaiseCliffGap's, read from shore masks): the cell takes the first water
// tile, the record `region` (0 with `anyRegion`), and the eight neighbours
// are looked at again (recursively). False when the cell belongs to another
// region (without `anyRegion`).
bool FillShoreGap(MapClass & map, CellClass * cell, int region, bool anyRegion);

// (?) Takes a lone water tile out again (0x57A320, a MapClass __thiscall):
// a cell of the water set whose shore mask is one of eight thin shapes
// gets no tile (0xFFFF), its record `region` when `setRegion`, and its
// neighbours' masks worked out again.
void ClearThinWater(MapClass & map, CellClass * cell, int region, bool setRegion);

// (?) Marks the area reached from `start` (0x585930, a MapClass
// __thiscall; src/mapseed/rmgarea.cpp): every record's +0x49 and +0x4A
// cleared, then the legal cells joined to `start` through the eight
// neighbours that are blank and of the start cell's level (wet, with
// `water`) get +0x49, and every legal cell within one of them (or of
// `start`) +0x4A.
void MarkArea(MapClass & map, CellStruct const * start, bool water);

// (?) Lays a shore piece at `cell` (0x57ACF0, a MapClass __thiscall):
// `mode` 1 for a blank cell beside water (ShoreMask mode 0; the piece laid
// over blank cells only), 2 for any cell that is not a water tile
// (ShoreMask mode 1; the piece may replace shore pieces); the piece is chosen from the shore mask, the
// water along the coast and a draw MapSeed_RandomRanged(0, 5). True when no
// piece fits or it was laid.
bool PlaceShorePiece(MapClass & map, CellClass * cell, int mode, int region, bool anyRegion);

// (?) The shore pass (0x57A0C0, a MapClass __thiscall): with a grid of its
// own while there is none, every record's shore mask forgotten, no
// foundation shown; then FillShoreGap, ClearThinWater, and PlaceShorePiece
// in modes 1 and 2 over every cell, each walk stopping at the first false
// (and the later walks not run after one). The placement state is cleared
// at the end. Returns the last answer.
bool BuildShores(MapClass & map, int region, bool anyRegion);

// --- The regions (wave 20a, rmgregions.cpp) -------------------------------

// (?) The level a merged cell gets when its neighbour's level is -1
// (0xABE2E4; nothing in the executable writes it, so 0).
extern int DefaultLevel;

// (?) Grows a region from `start` (0x58C800, a CellClass __thiscall): the
// cells reachable through the eight neighbours that are inside the
// generator's map, in no region yet, at `start`'s level and of its kind
// (wet or green, or neither) take the next region number (each record's
// region and unknown_3C). More than 74 cells, or a wet or green area,
// make a new MapRegionClass (its Level and Wet those of `start`, its
// NumValidCells the records of the region but the one at (0, 0)), which
// is returned. A smaller dry area is merged instead and null returned:
// region 0 (the first) has its cells put back to no region at the level
// of a lower or higher dry neighbour of a random border cell (a region is
// made after all when there is none); a later one goes to the region of
// the cell west of `start` (or north, when that is outside), its cells
// without a tile at that cell's level.
MapRegionClass * GrowRegion(CellClass * start);

// (?) Grows a region (GrowRegion) from every wet or green cell in no
// region yet, in record order, the record at (0, 0) passed over (0x58CF90;
// a __thiscall whose `this` is not read).
void GrowWetRegions();

// (?) Grows a region from every cell still in no region, in record order,
// the record at (0, 0) passed over; each region made gets
// unknown_bool_1A = `flag` (0x58D010, a __fastcall: `flag` in CL).
void GrowAllRegions(bool flag);

// (?) The cost of a cut through a region stepping from `from` to `to`
// (0x58C6F0, __stdcall): 0.15 times the distance (Math::sqrt), plus 1.5
// times how far the direction from `from` to `to` turns from `heading`
// (radians, folded into 0 .. pi), plus a draw in [0, 2.5] from
// MapSeedRandomizer (a raw draw times about 1 / (2^32 - 1)); every step rounded toward zero (FPU). The direction
// is atan(-dY / dX), pi more when dX < 0; with dX = 0 it is pi / 2 for
// either sign of dY (quirk: straight down counts as straight up).
double CutCost(CellStruct const * from, CellStruct const * to, double heading);
// (?) The sea cliff's band key (0x5A1190, __stdcall; no caller in the
// executable: MapSeedClass::GrowBand has it in line twice and keeps it as
// a float): how far the direction from `from` to `cell` turns from
// `heading` (atan(-dY / dX), pi more when dX < 0, pi / 2 for dX = 0 either
// way), folded into 0 .. pi, times 1.5, plus a draw in [0, 2] from
// MapSeedRandomizer; the double on the FPU, every step rounded toward zero.
double BandKey(CellStruct const * from, CellStruct const * cell, double heading);
// (?) The clear sides of each shore cell turn green (0x59B6D0; no caller in
// the executable: SeedWater has it in line): each map cell whose tile is a
// shore, its four neighbours north, east, south and west whose tile is
// blank made GreenTile.
void GreenShoreSides();
// (?) The cliff gaps raised over the whole map (0x5A1F60; no caller in the
// executable, BuildCliffs has the loop in line): no active foundation,
// then RaiseCliffGap(cell, -1) on each map cell while it answers true;
// the last answer (true for a map without cells).
bool RaiseCliffGaps();

// (?) Whether at least `count` cells of `rect` (X and Y as shorts) inside
// the generator's map belong to `region` by the grid (-1 without one),
// row by row (0x5A1E50, a __fastcall: `rect` in ECX, `region` in EDX;
// `unused` is a stack argument it does not read).
bool RectHasRegionCells(RectangleStruct const * rect, int region, int unused, int count);

// (?) Whether `rect`'s four corners are inside the generator's map and
// every cell of it is at the level of its top left cell and either a
// paved road or road end (only when `paved`), or blank, other paving
// (Tile_Is_MiscPave) or pave (0x5A7440, a __fastcall: `rect` in ECX,
// `paved` in DL).
bool IsFlatRect(RectangleStruct const * rect, bool paved);

// (?) Whether a building may stand on `rect` (0x5902C0): its four corners
// inside the generator's map, and every cell of it and of one row and one
// column more (quirk) without overlay, at the level of its top left cell,
// and blank or wet.
bool CanBuildOn(RectangleStruct const * rect);

// (?) Puts a "CABHUT" of house "Neutral" (a bridge repair hut) on the
// first cell of `rect` and one row and column more (row by row) that has
// no overlay, is blank and has no object; false when there is none
// (0x5904B0). The hut is unlimboed at the cell's centre facing 0.
bool PlaceRepairHut(RectangleStruct const * rect);

// (?) Joins the regions (0x58EF10): DisplayClass::SetActiveFoundation
// (nullptr), RaiseCliffGap(cell, -1) over the map's cells while it
// succeeds, every region dropped (as MapRegionClass::DeleteAll) and grown
// again (GrowRegion, unknown_bool_1A cleared) from the cells left without
// one; then, when every gap was raised, the neighbours found (Find
// Neighbours), the regions connected (Connect) and the lists deleted.
// Always true.
bool ConnectRegions();

// The passes between the generator's larger stages (src/mapseed/
// rmgstages.cpp), named by behavior.
// (?) Water variety (0x59C630): each first cell of a WaterSet tile whose
// east, south and south-east cells are also first WaterSet cells becomes,
// nine times in ten (a draw of 1 .. 10 other than 1), a 2 x 2 water piece
// (WaterSet + 0 .. 5, + 6 or + 7 rarely) laid with PlaceTile; any other
// first WaterSet cell gets a single-cell piece WaterSet + 8 .. 13. A
// __thiscall on the seed whose `this` is not read.
void VaryWater();
// (?) A cliff piece's variant (0x5A1350, __stdcall): CliffSet pieces
// 4 .. 6, 8 .. 10, 11 .. 13, 14 .. 16, 22 .. 24 and 34 .. 36 become another
// of their three at random, 28 and 29 swap, any other tile stays.
int CliffVariant(int tile);
// (?) Cliff variety (0x5A17F0): a CliffSet cell whose south, then east,
// neighbour is a smaller cell of the same tile has that tile laid again
// as its variant (CliffVariant) from the tile's first cell.
void VaryCliffs();
// (?) Single-cell cliff fixes (0x5A19E0): by CliffMask, a blank east (0x83)
// or west (0x38) cell beside two cliff cells in a row goes down 4 into the
// cell's region half the time; a blank notch cell (0xE0 with its south-west
// and north-east neighbours) goes up 4 into its west neighbour's region.
void FixCliffCorners();
// (?) Spreads green ground (0x59B740): the blank cells beside green ones
// listed; a third of them (at most 1000), each picked at random and taken
// out, turn GreenTile and add their own blank neighbours.
void SpreadGreen();

// The starting points (src/mapseed/rmgstarts.cpp), named by behavior.
// (?) The cell the starting positions of the scenario are cleared to
// (0xABE300; its static initializer, 0x58B6D0, makes it 0, 0).
extern CellStruct NoCell; // 0xABE300
// (?) A new region from `start` (0x594420, a __fastcall: `start` in ECX,
// `zoneType` in EDX): every cell reachable through the eight neighbours
// that is inside the generator's map, passable (CellClass::Passability 0)
// and in zone `zone` of `zoneType` (MapClass::GetMovementZoneType without
// the bridge) joins it (the record's +0x38, the region's count and cells),
// +0x3C marking the cells met; the last cell met is visited first.
void GrowZoneRegion(CellClass * start, MovementZone zoneType, int zone);
// (?) The starting points (0x594B50): the regions remade from the largest
// zone of the MapType's ground zone type (GrowZoneRegion from every cell
// of it in no region), those under 3 % of the map's cells (at least 400)
// dropped, NumPlayers shared out over the rest by size (the largest first,
// each its rounded part by the running total of cells, the last the
// rest; MapRegionClass::unknown_20), each region's starts placed
// (PlaceStarts, the waypoints numbered on), half the regions without one
// given a tech building on MapType 0 (PlaceTechBuilding), and the starts
// found again (FindStarts). Always true.
bool CreateStarts();

// The hills' corner grid (RMGCornerStruct above).
extern RMGCornerStruct * Corners;  // 0xB0B6EC  (?)
extern int CornerRows;             // 0x8759A0  (?) Bottom + 1
extern int CornerColumns;          // 0x8759A4  (?) Right + 1
extern int CornerLeft;             // 0x8759A8  (?) MapCoordBounds.Left
extern int CornerTop;              // 0x8759AC  (?) MapCoordBounds.Top
// (?) The corners a move changed, {x, y, old height}, to take it back.
extern DynamicVectorClass<UndoInfoStruct> CornerUndo; // 0xB0B650
// (?) A corner's old height listed in CornerUndo (0x6B2430, a __fastcall:
// the corner's grid x and y in ECX, the height in EDX; SpreadCorner and
// MoveCorners hold it in line): {x, y, height} appended (AddItem in line:
// a full list grows by its increment when its storage is its own or it
// has none; one that cannot grow drops the entry). Nothing calls it.
// Named by behavior.
void RememberCorner(Point2D const & corner, int height);
// (?) The changes in CornerUndo taken back (0x6B24A0; MoveCorners holds it
// in line): from the last, each corner's Height set back, then the list
// emptied (Count 0, its storage freed when its own, Capacity 0). Nothing
// calls it. Named by behavior.
void UndoCorners();
// (?) The corner grid made again for a hill at `cell` (0x6B2700, a
// __fastcall: `flag` in CL, handed on in DL to CanReshapeOccupied, which
// does not read it; the cell on the stack). The old grid freed and a new
// one of (Bottom + 1) x (Right + 1) corners made (Height, Locked and
// Changed zeroed), the grid's size and corner set as BuildCorners sets
// them. Then only the corners from (X - 14, Y - 14) to (X + 14, Y + 14)
// of `cell`, held to 0 and Right - Left / Bottom - Top (quirk kept: the
// cell's own coordinates are used as grid indices, which are relative to
// CornerLeft and CornerTop), are filled: Locked, Changed and unknown_06
// cleared, the height -1 unless the corner's cell (grid index plus
// CornerLeft / CornerTop) is within MapCoordBounds (Left .. Left + Right,
// Top .. Top + Bottom); then its slope's top corner plus 15 a level, and
// the corner Locked when that cell, or the one north, north west or west
// of it, may not be reshaped with units on it (CanReshapeOccupied, the
// first that fails ends the test). The four corners of `cell` (its own
// and those one east, south east and south) get unknown_06, which lets a
// forced spread move them. Named by behavior; its one caller is
// MoveCornersAround (0x6B3CD0).
void BuildCornersAround(bool flag, CellStruct cell);
// (?) The corner grid laid onto the live map round `cell` (0x6B2F30, a
// __fastcall: `flag` in CL, handed to CanReshapeOccupied in DL and not
// read; ret 4), over BuildCornersAround's window (the cell's coordinates
// as grid indices, held to the grid). Each cell there that may be
// reshaped with units on it (CanReshapeOccupied), has a Changed corner and
// corners within a level: its objects are marked up, its Level set to the
// lowest corner's (signed / 15; Lower_Lowest_Level told, the fogged
// objects cleared when it changed) and the cell worked out again
// (RecalcAttributes -1); a smudge on it goes from every cell of the smudge;
// the radar is told; the slope matching its corners (SlopeCorners) gives
// SlopeIndex and the clear or ramp tile, worked out again and the radar
// told (no match: neither); its old and new rectangles (GetTileRect) are
// joined to the rest (Drawing::Union's arithmetic) and its objects marked
// down and put on the ground (SetHeight 0). Then the grid is freed (Corners
// null), the joined rectangle redrawn (quirk: only its Y moved into the
// view) and every cell one round the radar-told cells' box gets its
// transitions again (SetupLAT), one that changed redrawn. Always true. Its
// caller MoveCornersAround (0x6B3CD0) moves the corners first. Named by
// behavior.
bool ApplyCornersAround(bool flag, CellStruct cell);

// (?) Whether the hills may reshape `cell` (0x6B2520, a thiscall on the
// cell): inside the generator's map, no overlay, no object, its record's
// +0x45 clear, and a tile that is none, out of the tile list, or Morphable.
bool CanReshape(CellClass const * cell);
// (?) Whether the hills may reshape `cell` with units and infantry on it
// (0x6B25C0, a thiscall on the cell; BuildCornersAround and
// ApplyCornersAround call it): every live object standing on it a unit or an
// infantry, nothing on its bridge, no bridge head or body on it (flags
// 0x500), its north neighbour (AdjacentCell[0]) no bridge running the
// other way (0x500 with 0x800) and its west neighbour (AdjacentCell[6])
// no bridge running this way (0x500 without 0x800), no overlay, a cell
// the map has (CoordinatesLegal), and a tile that is none, out of the tile
// list, or Morphable.
bool CanReshapeOccupied(CellClass const * cell);
// (?) The corner grid made again (0x6B2A70) from the map's cells: each
// corner's height from the first of its cell and the cells north, north
// west and west of it inside the generator's map (that cell's slope's top
// corner plus 15 a level), locked when none is inside or one of those
// inside may not be reshaped.
void BuildCorners();
// (?) The level `cell` stands at by its corners (0x6B4100): the lowest
// corner's level when it may be reshaped, else its own Level.
int CornerBase(CellClass const * cell);
// (?) The corners of `cell` to move one level (0x6B4240, a fastcall:
// `direction` in EDX): bit k for SlopeCorners' corner k, unlocked ones
// only: all on a flat cell, else the low ones going up (`direction` > 0)
// or the high ones going down.
unsigned CornerMask(CellClass const * cell, int direction);
// (?) Brings the eight corners round (x, y) to within a level of it
// (0x6B3A80, `direction` in ECX, `force` in DL; recursive), each one moved
// listed in CornerUndo. False when a neighbour is off the grid or locked
// more than a level away (unless forced).
bool SpreadCorner(int x, int y, int direction, bool force);
// (?) Moves the corners of `cell` in `mask` a level up (`direction` 1) or
// down (-1), heights kept within 0 .. 180, and spreads each (0x6B3E60,
// `direction` in ECX, `force` in DL); a locked corner or a failed spread
// takes the whole move back (CornerUndo) and gives false.
bool MoveCorners(CellStruct cell, unsigned mask, int direction, bool force);
// (?) A one-cell reshape round `cell` (0x6B3CD0, `direction` in ECX,
// `force` in DL, ret 8; nothing calls it): CornerUndo emptied, the grid
// made again round the cell (BuildCornersAround), the corners of `cell` in
// `mask` moved a level up (`direction` 1) or down (-1) as MoveCorners
// moves them (heights kept within 0 .. 180, each spread) but: a locked
// corner fails only when not forced (a forced one moves), and a failure
// frees the grid (Corners null) and gives false without taking the move
// back. Then the grid laid onto the map round the cell
// (ApplyCornersAround) and its answer given. Named by behavior.
bool MoveCornersAround(CellStruct cell, unsigned mask, int direction, bool force);
// (?) The cells with a changed corner reshaped from the grid (0x6B3850):
// those whose corners lie within a level (and that may be reshaped) take
// the lowest corner's level and the matching slope and ramp tile; then the
// grid is freed. Always true.
bool ApplyCorners();

// The water layouts' geometry (src/mapseed/rmgwater.cpp, wave 20b), named
// by behavior. Their rectangles are in the map's screen frame: a cell
// (X, Y) lies at X - Y + MapRect.Width - 1 across and X + Y down (both
// in half cells), so a rectangle's centre cell is
// (W / 2 + H / 2 + X + Y + 1, H / 2 - W / 2 - X + MapRect.Width + Y).

// (?) NoRect, the rectangle that means "anywhere" to the layouts
// (0xABE2F0 .. 0xABE2FC; its static initializer, 0x58B720, makes it all
// zero and nothing writes it: InitialValues::g_abe2f0 .. g_abe2fc).

// (?) Whether `cell` lies in `rect` (0x59BAB0, __stdcall): always for
// NoRect; with `ellipse`, inside the ellipse the rectangle bounds (the
// cell's place in the screen frame against the rectangle's centre, the
// squares weighted by `inverseWidth2` and `inverseHeight2`, below 1);
// otherwise X in X .. X + Width - 1 and Y in Y .. Y + Height - 1 as
// cell coordinates.
bool InLayoutRect(CellStruct const * cell, RectangleStruct const * rect, bool ellipse,
	double inverseWidth2, double inverseHeight2);

// (?) The cost of `cell` for land grown round `centre` (0x59B940,
// __stdcall): the straight-line distance from `drift` for NoRect;
// otherwise 0 at `centre`'s own place, else the larger of `cell`'s X and
// Y distances from `drift` times the direction from `centre` to `cell`
// (in the screen frame, made a unit) weighted by `across` and `along`.
double LandCost(CellStruct const * drift, CellStruct const * cell, RectangleStruct const * rect,
	CellStruct const * centre, float across, float along);

// (?) Splits `area` into `count` rectangles in rows (0x59A8F0, __stdcall):
// n by n or n by n + 1 or (n + 1) by (n + 1) cells for n the square root
// of `count` truncated, the rows running across or down at random, rows
// drawn at random one rectangle short until the count fits, a short row
// moved half a rectangle on; each is added to `rects` 2 in from its slot
// on every side.
void SplitArea(DynamicVectorClass<RectangleStruct> & rects, int count, RectangleStruct const * area);

// (?) What the generator calls between its stages to let the game breathe
// (0x82AF14, a function pointer; Game::CallBack_False, 0x48D1D0, at start;
// the generator's dialog sets it, 0x595BC0 and 0x595FB0). Null calls
// nothing.
extern bool (*IdleCallBack)();

// (?) A new grid (not a game function: the builders' allocation, inline):
// Dim * Dim records (AStarClass::MapCellDimension) from operator new, each
// constructed.
RMGCellDataStruct * NewGrid();
// (?) Frees a grid NewGrid made (operator delete, 0x7C8B3D).
void DeleteGrid(RMGCellDataStruct * grid);

// Wave 26 (w26a10). No caller in the executable reaches these.

// (?) How far a shore runs beside `cell` (0x57A900, a __fastcall: `cell`
// in ECX, `direction` in EDX): `side` is 2 or 4 by direction / 2 (2, 4,
// 2, 4); A is cell's neighbour toward `side` and B A's toward
// `direction`; while A is not water (CellClass::Tile_Is_Water) and B is,
// both step on toward `side` and the count (1 at first) goes up. Both
// are asked each round. Named by behavior.
int ShoreRunLength(CellClass * cell, int direction);

// (?) The shore pass from a start (0x5856B0, a MapClass __thiscall):
// no foundation shown; a grid of its own while there is none (freed at
// the end); every record open (unknown_bool_4A) with no +0x40 (-1);
// over the global map's cell walk FillShoreGap(region 0) on every cell
// while it answers true, then ClearThinWater while the last answer is
// true, the area of `start` marked (MarkArea, water), then
// PlaceShorePiece modes 1 and 2 each while the last answer is true; the
// placement cleared, every record open again. The last answer. Named by
// behavior.
bool BuildShoresFrom(MapClass & map, CellStruct const * start);

// (?) The cliff pass from a start (0x585D00, a MapClass __thiscall): a
// grid of its own while there is none (freed at the end; an existing
// one's records opened, unknown_bool_4A), no foundation shown; over the
// global map's cell walk RaiseCliffGap(region 0) on every cell while it
// answers true, the area of `start` marked (MarkArea, not water), then
// PlaceCliffPiece(region 0) on each flat blank cell while the last answer
// is true; the placement cleared, every record open again. The last
// answer. Named by behavior.
bool BuildCliffsFrom(MapClass & map, CellStruct const * start);

// (?) The cell of a record drawn at random (0x58BE20, a __fastcall with
// the answer's place in ECX): MapSeed_DrawIndex over the grid until a
// record's Coords are not (0, 0). Named by behavior.
CellStruct RandomGridCell();

// (?) As RandomGridCell, until the map's cell there (GetCellAt) is blank
// (CellClass::Tile_Is_Blank) (0x58BEA0): (0, 0) on the 201st record.
// Named by behavior.
CellStruct RandomBlankGridCell();

// (?) A blank cell of zone `zone` drawn at random (0x58C5A0, a __fastcall:
// the answer's place in ECX, `zone` in EDX): each draw (MapSeed_DrawIndex)
// copies the drawn record over record 0 of the grid (quirk kept) and
// answers that copy's Coords when they are not (0, 0), the map's cell
// there (looked up first) is in zone `zone` of MovementZone::Normal
// (GetMovementZoneType, no bridge), blank, and in region `region` (any
// for -1); (0, 0) on the 100th draw. Named by behavior.
CellStruct RandomZoneCell(int zone, int region);

// (?) Every region dropped (MapRegionClass::DeleteAll, in line) and made
// again from the cells of zone `zone` of `zoneType` (0x594700, a
// __fastcall: `zoneType` in ECX, `zone` in EDX): GrowZoneRegion from
// every cell of the map's walk inside the generator's map, in no region
// yet, passable (Passability 0) and in that zone (no bridge). Named by
// behavior.
void RegrowZoneRegions(MovementZone zoneType, int zone);

} // namespace RMG
