#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

// One region of the random-map generator (YRpp Vault.h MapRegionClass,
// 0x50 bytes; no vtable). Field names are YRpp's; the others by behavior.
// Wave 17b declared the fields up to +0x24 for the region lookup and the
// rectangle test; wave 20a the rest with the constructor (0x58BF70) and the
// destructor (0x58C070).
class MapRegionClass
{
public:
	// The constructor (0x58BF70): a region starting at `cell`, numbered
	// with NextIndex (which then counts up), its Level the map cell's
	// level (signed byte +0x11B) and Wet whether the cell is wet
	// (CellClass::Tile_Is_Wet); unknown_bool_1B true, everything else zero;
	// Cells an empty list growing by 100000. The region appends itself to
	// Array (AddItem, inline: nothing happens when the list is full and may
	// not grow).
	explicit MapRegionClass(CellStruct cell);
	// The destructor (0x58C070): deletes SpareStarts (through its destructor),
	// takes the region out of Array (the first entry that is this one), and
	// frees Cells (VectorClass's destructor, inline).
	~MapRegionClass();

	// Not the game's: a region that is not listed nor numbered (the
	// members' defaults), for tests (wave 17b's use it).
	MapRegionClass() = default;

	MapRegionClass(MapRegionClass const &) = delete;
	MapRegionClass & operator=(MapRegionClass const &) = delete;

	// (?) The generator's regions (the static object at 0xABDF90 that the
	// initializer 0x58BC30 builds: an empty list growing by 10). Named by
	// behavior.
	static DynamicVectorClass<MapRegionClass *> Array; // 0xABDF90
	// (?) The number the next region takes (0xABED14): counted up by the
	// constructor, back to 0 when the generator drops all its regions.
	static int NextIndex; // 0xABED14

	// (?) Every region gone (0x58CE90): each grid record's region and
	// +0x3C first -1 (when there is a grid), then, from the last region of
	// Array down, each one's SpareStarts deleted, the region taken out of Array,
	// its cells freed and the region deleted; NextIndex back to 0. A
	// __thiscall whose `this` is not read.
	static void DeleteAll();

	// (?) The region's border (0x58D410): a new list (DynamicVectorClass,
	// growing by 10; the caller deletes it) of the map's cells, in the
	// map's cell order, that belong to this region by the generator's grid
	// and have a neighbour inside the generator's map (RMG::IsInsideMap's
	// test) that does not.
	DynamicVectorClass<CellStruct> * BorderCells() const;

	// (?) NumValidCells recounted from the generator's grid: the records
	// of this region (MapRegionIndex is ArrayIndex) whose coordinates are
	// not (0, 0). Named by behavior.
	void Count_Cells();

	// (?) Every map cell (MapClass::Instance's cell walk) that belongs to
	// this region by the grid (RMG::Region in line: -1 without a grid)
	// goes up by `amount` levels (a byte add, wrapping). Named by behavior.
	void Raise_Cells(char amount);

	// (?) The region's own cells at its edge (0x58E5D0): a new list (the
	// caller deletes it) growing by NumValidCells / 2, at least 10, of the
	// cells of Cells, from the last to the first, that have a neighbour
	// inside the generator's map in another region by the grid.
	DynamicVectorClass<CellStruct> * EdgeCells() const;

	// (?) Spreads the region `steps` rings out (0x58E740): from its border
	// (BorderCells), each round every neighbour of the round's cells that
	// is inside the generator's map at the region's Level and in no region
	// yet joins it (the record's region, the cell's level the region's)
	// when it is blank or green, and makes the next round (a list growing
	// by three times the round's count). A neighbour at that level that is
	// in another region, or in none but neither blank nor green, ends it
	// all with false; true after the last round.
	bool Spread(int steps);

	// (?) Floods the region outward from its border (0x58E9B0): every cell
	// reachable through the eight neighbours that is inside the generator's
	// map, in no region and whose record has unknown_bool_4B set joins the
	// region (a stack growing by 50000, the last cell first). Always true.
	bool Flood();

	// (?) Splits the region along a random cut (0x58D620); false at once
	// when unknown_bool_1A is set, else true. Every record of the region's
	// cells is marked -2 and a cut grows from one of its cells (drawn with
	// MapSeed_RandomRanged(0, count - 1)) for MapSeed_RandomRanged(
	// NumValidCells / 8, NumValidCells / 3) steps: a heap of cells keyed
	// on RMG::CutCost from the start cell against a heading (a raw draw
	// times 2 pi / (2^32 - 1), turned after each step by a MapSeedGaussian
	// deviate times pi / 8) takes the cheapest cell, marks it -3 and adds
	// its blank -2 neighbours north, east, south and west. The cells still
	// in the heap are marked -3 too; then each connected group of -2 or of
	// -3 cells (eight neighbours) becomes a new region. A new region
	// beside regions not merged away either joins the largest dry one
	// (at most 100 cells: its cells, count, level and map levels go over,
	// and it is marked merged, unknown_24) or takes a level from those of
	// its neighbours (more than 100 cells: lowest - 4 and highest + 4 when
	// they are one level, both when 4 apart, the middle when 8 apart;
	// without the zeros for MapSeedClass::MapType 3 and 4; one drawn with
	// MapSeed_RandomRanged), moving its cells' map levels by the change.
	// Merged regions other than this one are deleted at the end and
	// unknown_1C counts up; this region keeps its old cells.
	bool Split();

	// (?) Recounts every region and splits the large dry ones (0x58EBC0):
	// each region's Cells cleared, NumValidCells 0 and its box empty; the
	// records from the last to the first give each cell inside the
	// generator's map to the region at its number's position in Array
	// (cell, count and box); then, over and over from the first region,
	// one that is not yet done (unknown_bool_1A) nor wet and has more than
	// Ftol(2 * (RegionSize * 0.005 + 0.05) * unknown_184 * unknown_180)
	// cells is split (Split) and deleted, starting again; a smaller one is
	// marked done.
	static void SplitAll();

	// (?) Lists the regions beside this one (0x58F0C0): a new list of
	// numbers in Neighbours (growth 10; an earlier one is not deleted),
	// every region number other than this one's that a neighbour inside
	// the generator's map of a BorderCells cell has, in increasing order;
	// then NumValidCells recounted from the grid (the records of this
	// region with a cell other than (0, 0)).
	void FindNeighbours();

	// (?) Where this region lies around `cell` (0x590FD0): with `count`
	// = Ftol(10 * (1 - fraction) + 5), 0 and `ok` cleared unless the 5 x 5
	// square centred on `cell` has `count` cells of the region (RMG::
	// RectHasRegionCells, `unused` passed on); else the bits (0x40 north
	// west, 0x80 north, 0x01 north east, 0x20 west, 0x02 east, 0x10 south
	// west, 0x08 south, 0x04 south east; 0x82AF18) of the eight 5 x 5
	// squares around it that have as many.
	unsigned RampMask(CellStruct const * cell, bool * ok, int unused, float fraction) const;

	// (?) Whether the rectangle `rect` (the cells X .. X + Width - 1 by
	// Y .. Y + Height - 1) can be taken for this region: its four corners
	// lie in the map's usable area (MapClass::IsWithinUsableArea with the
	// level check: top left, top right, bottom left, bottom right), and
	// every cell of it belongs to this region (ArrayIndex) or to
	// `otherRegion` by the generator's grid (-1 without a grid) and has no
	// tile (CellClass::Tile_Is_Blank). The cells are walked row by row; the
	// first that fails answers false. Named by behavior; the generator's
	// placers (0x5910F0, 0x591740, 0x591D80, ...) call it.
	bool CanTakeRect(RectangleStruct const * rect, int otherRegion) const;

	// (?) The ramp placers (0x5910F0 .. 0x593AF0, src/mapseed/rmgramps.cpp):
	// each lays a ramp from this region down to region `other` between the
	// cells `from` and `to`. When the rectangle around them can be taken
	// (CanTakeRect) and the two ends fit the ramp's shape, the cells on
	// `other`'s side join it at its level, those on this side join this
	// region at Level, the slope-set tiles (IsometricTileTypeClass::
	// SlopeSetPieces + 0 .. 9) are laid at the ends (RMG::PlaceTile) and
	// the ramp cells get their slope (CellClass::SlopeIndex), level and
	// ramp tile (RampBase + slope - 1); true then. Named by the way the
	// ramp goes down. RampSouthEast (0x592AF0, the south-east corner
	// placer) has no caller: the dispatcher calls RampNorthEast in its
	// place.
	bool RampSouth(CellStruct const * from, CellStruct const * to, int other);     // 0x5910F0
	bool RampEast(CellStruct const * from, CellStruct const * to, int other);      // 0x591740
	bool RampNorth(CellStruct const * from, CellStruct const * to, int other);     // 0x591D80
	bool RampWest(CellStruct const * from, CellStruct const * to, int other);      // 0x592440
	bool RampSouthEast(CellStruct const * from, CellStruct const * to, int other); // 0x592AF0
	bool RampNorthEast(CellStruct const * from, CellStruct const * to, int other); // 0x593030
	bool RampNorthWest(CellStruct const * from, CellStruct const * to, int other); // 0x593550
	bool RampSouthWest(CellStruct const * from, CellStruct const * to, int other); // 0x593AF0

	// (?) Lays a ramp at `cell` from this region down to region `other`
	// (0x590970): RampMask (with `fraction`) picks the side, false when
	// the square at `cell` lacks this region or every side has it; the
	// corner placers are tried first, then the straight ones (each end
	// moved by a draw of 0 .. 1); with `fraction` above 0.5 and nothing
	// laid, the four straight ramps through `cell` are tried in turn.
	bool PlaceRamp(CellStruct const * cell, int other, float fraction);

	// (?) Bridges this water region between the dry regions `first` and
	// `second` (0x58F2C0): up to 200 times, from a random cell of this
	// region, three-cell strips are walked north and south and west and
	// east out of the water until they can be paved (RMG::CanPaveRect),
	// each with a 3 x 3 square beyond; a way whose ends lie in the two
	// regions and that is shorter than 8 + attempts / 25 (the shorter of
	// two, across on a tie) is laid when RMG::CanBuildOn takes it: bridge
	// overlays, road tiles or road ends at both ends, a repair hut beside
	// each end (RMG::PlaceRepairHut). True once one is laid.
	bool Bridge(MapRegionClass * first, MapRegionClass * second);

	// (?) Joins this region to its neighbours (0x5905D0): water bridges
	// pairs of its dry neighbours at its level (Bridge); land lays 1 to 3
	// ramps (PlaceRamp, 2 .. 3 when a draw of 0 .. 100 is below the seed's
	// Accessibility) from the higher of itself and each neighbour of a
	// higher number and another level, up to 100 tries at random border
	// cells of the higher one; unknown_bool_1B cleared when none is laid.
	void Connect();

	// (?) The spots for this region's starts (0x594F40): from `candidates`,
	// (TiberiumLayout / 100 * 12 / NumPlayers + 2) * unknown_20 of them (all
	// when unknown_20 is 0 or there are fewer; null when unknown_20 is 0
	// and there are none), in a new list the caller owns. The first is the
	// first cell of the farthest pair, each next the candidate farthest
	// from its nearest spot so far; the distance is the straight line
	// (Math::sqrt), 20 more between cells of two regions by the grid. With
	// fewer than two candidates the list holds the first, if any.
	DynamicVectorClass<CellStruct> * SpreadStarts(DynamicVectorClass<CellStruct> const * candidates) const;
	// (?) Places this region's unknown_20 starts (0x594870): up to 300 draws
	// of the region's cells gather candidates (up to 15 per start and 0 .. 2
	// more) whose 6 x 6 square round them can be paved (RMG::CanPaveRect)
	// and that lie 4 cells inside the map's VisibleRect; SpreadStarts picks
	// the spots; the waypoints `first` on are set to the first ones (their
	// cells flagged 4), ScenarioClass::HouseHomeCells cleared and refilled
	// from index 0 (quirk); the others become SpareStarts.
	void PlaceStarts(int first);
	// (?) Puts a random one of the rules' NeutralTechBuildings, owned by
	// "Neutral", on a random cell of this region (0x595400): up to 100
	// tries for a cell whose foundation cells are free, blank, at its
	// level, not rock, in the usable area and not kept clear for a start;
	// the building is deleted when it never fits.
	void PlaceTechBuilding();

	// Wave 26 (w26a10). No caller in the executable reaches these except
	// Mark_Rings (Mark_Interior calls it).

	// (?) Every region deleted (0x58C100, a __thiscall whose `this` is not
	// read): NextIndex back to 0 first, then from the last region of Array
	// down each one deleted (the destructor in line). The grid is left as
	// it is (compare DeleteAll). Named by behavior.
	static void Delete_Regions();

	// (?) A cell of this region drawn at random (0x58C320): MapSeed_DrawIndex
	// over the generator's grid until the record is this region's
	// (MapRegionIndex is ArrayIndex) and its Coords are not (0, 0). Named by
	// behavior.
	CellStruct * Random_Cell(CellStruct * result) const;

	// (?) As Random_Cell, until the map's cell there is blank (CellClass::
	// Tile_Is_Blank) (0x58C3B0): (0, 0) on the 201st record. Named by
	// behavior.
	CellStruct * Random_Blank_Cell(CellStruct * result) const;

	// (?) A blank cell of this region marked inside (unknown_bool_44) drawn
	// at random (0x58C4A0): each draw (MapSeed_DrawIndex) copies the drawn
	// record over the grid's first record (quirk kept) and answers that
	// copy's Coords when it is this region's, its Coords are not (0, 0),
	// unknown_bool_44 is set and the map's cell there is blank; (0, 0) on the
	// 100th draw. Named by behavior.
	CellStruct * Random_Inner_Cell(CellStruct * result) const;

	// (?) This region's records handed to region `region` (0x58D120): each
	// record of this region gets `region` and unknown_bool_4B cleared, the
	// map's cell there IsoTileTypeIndex 0 and SubTileIndex 0, and Level
	// `level` unless that is -1; NumValidCells 0. Named by behavior.
	void Hand_Over(int region, int level);

	// (?) The cells `rings` rings in from this region's border marked
	// region `region` (0x58D1C0): the border (BorderCells) is the first
	// ring; each ring's cells (last first) get `region` in their record
	// when there is a grid, and before the last ring the next one is made
	// (a new list growing by the ring's count): the neighbours, inside the
	// generator's map, of this region by the grid and not yet met (+0x3C
	// the ring's number + 1, set as they are met). Each list is deleted
	// once the next is made, the last at the end. With more than one ring
	// every record's +0x3C is -1 before and after. Named by behavior.
	void Mark_Rings(int rings, int region);

	// (?) The cells at least eight rings inside this region marked
	// (0x58EEA0): every record's unknown_bool_44 cleared, the outer eight
	// rings marked -2 (Mark_Rings), then the records still of this region
	// get unknown_bool_44 and those marked -2 come back to it. Named by
	// behavior.
	void Mark_Interior();

	// (?) The cells of `rect` (X .. X + Width - 1 by Y .. Y + Height - 1,
	// the bounds read again each step) that lie inside the generator's map
	// given to region `region` (0x594190, a __stdcall): the record's region
	// when there is a grid, and the map's cell the Level of the first region
	// of Array numbered `region` (with none, the executable reads a null
	// region: FIX RectRegionNone). Named by behavior.
	static void Give_Rect(RectangleStruct const * rect, int region);

	// (?) As Give_Rect, for this region (0x5942F0): its ArrayIndex and
	// Level. Named by behavior.
	void Take_Rect(RectangleStruct const * rect) const;

	// (?) YRpp: unknown_00. The region's start spots left over (PlaceStarts,
	// 0x594870): the spread-out candidates of SpreadStarts (0x594F40) less
	// the ones taken as starting points, a list the region owns (deleted
	// through its vtable, slot 0 with flag 1, by the destructor and by
	// PlaceStarts when it replaces it).
	DynamicVectorClass<CellStruct> * SpareStarts = nullptr; // +0x00
	// (?) The numbers of the regions beside this one (FindNeighbours,
	// 0x58F0C0); deleted by RMG::ConnectRegions (0x58EF10), not by the
	// destructor.
	DynamicVectorClass<int> * Neighbours = nullptr; // +0x04
	int ArrayIndex = 0;          // +0x08
	int NumValidCells = 0;       // +0x0C
	int Level = 0;               // +0x10
	bool Wet = false;            // +0x14
	bool GreenTile = false;      // +0x15
	CellStruct BaseCellCoords{}; // +0x16
	bool unknown_bool_1A = false; // +0x1A
	bool unknown_bool_1B = false; // +0x1B
	int unknown_1C = 0;          // +0x1C
	int unknown_20 = 0;          // +0x20
	bool unknown_24 = false;     // +0x24
	// YRpp: a DynamicVectorClass<CellStruct> of the region's cells (vtable
	// +0x28, Items +0x2C, Capacity +0x30, IsInitialized +0x34, IsAllocated
	// +0x35, Count +0x38, CapacityIncrement +0x3C).
	DynamicVectorClass<CellStruct> Cells; // +0x28
	// (?) The box around the region's cells that SplitAll works out: the
	// least X and Y, the width and the height (9999, 9999, 0, 0 empty).
	int unknown_40 = 0;          // +0x40
	int unknown_44 = 0;          // +0x44
	int unknown_48 = 0;          // +0x48
	int unknown_4C = 0;          // +0x4C
};
