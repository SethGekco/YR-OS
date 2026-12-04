#pragma once

#include "core/basicstructures.h"

// The random-map generator's dirt roads and its paving checks (wave 22b,
// middle range): the table of road pieces (one per dirt-road tile, the
// cells where a road leaves it), the dirt-road builder's queue entry, and
// the tile and rectangle tests the road and town passes run. Everything
// here is a Ghidra FUN_ function of the generator's code, named by
// behavior (?).

// (?) One joint of a road piece: the cell of the tile, from its origin,
// where a road leaves it, and the side it leaves by (a FacingType, 0 north
// clockwise). 8 bytes.
struct RMGRoadJoint
{
	// (?) The offset and side given (no caller).
	// gamemd 0x5A9920 RMGRoadJoint::RMGRoadJoint(CellStruct const &, int) (?)
	RMGRoadJoint(CellStruct const & offset, int side) : Offset(offset), Side(side) {}
	// (?) (0, 0), side -1: the element constructor the piece table's
	// arrays are built with (also inlined into the piece constructors).
	// gamemd 0x5A9940 RMGRoadJoint::RMGRoadJoint() (?)
	RMGRoadJoint() : Offset{0, 0}, Side(-1) {}
	// (?) The copy (no caller: copies are made in line).
	// gamemd 0x5A9960 RMGRoadJoint::RMGRoadJoint(RMGRoadJoint const &) (?)
	RMGRoadJoint(RMGRoadJoint const & other) = default;
	RMGRoadJoint & operator=(RMGRoadJoint const & other) = default;
	// Not a game function: a joint as the piece table's builder stores it.
	RMGRoadJoint(int x, int y, int side) : Offset{static_cast<short>(x), static_cast<short>(y)}, Side(side) {}

	CellStruct Offset; // +0x00
	int Side;          // +0x04
};
static_assert(sizeof(RMGRoadJoint) == 8, "a road piece's joint");

// (?) A road piece: the joints of one dirt-road tile and the tile's index.
// 12 bytes.
struct RMGRoadPiece
{
	// (?) Count 0, no joints; TileIndex is not written.
	RMGRoadPiece();
	// One to four joints: TileIndex 0, Count the number of joints, and an
	// array of that many default joints the arguments are copied into.
	RMGRoadPiece(RMGRoadJoint const & a);
	RMGRoadPiece(RMGRoadJoint const & a, RMGRoadJoint const & b);
	RMGRoadPiece(RMGRoadJoint const & a, RMGRoadJoint const & b, RMGRoadJoint const & c);
	RMGRoadPiece(RMGRoadJoint const & a, RMGRoadJoint const & b, RMGRoadJoint const & c, RMGRoadJoint const & d);
	// Frees the joints and forgets them.
	~RMGRoadPiece();

	RMGRoadPiece(RMGRoadPiece const &) = delete;
	RMGRoadPiece & operator=(RMGRoadPiece const &) = delete;

	int Count;             // +0x00
	RMGRoadJoint * Joints; // +0x04
	int TileIndex;         // +0x08  DirtRoadCurve + i (DirtRoadSlopes + i - 101 past 100), set by 0x5A5020
};
static_assert(sizeof(void *) != 4 || sizeof(RMGRoadPiece) == 12, "a road piece");

// (?) An entry of the dirt-road builder's queue (0x5A89D0, 20 bytes): a
// tile to lay and where, a second tile and cell, and a joint.
struct RMGRoadStep
{
	// 0xFFFF, (0, 0), 0xFFFF, (0, 0), -1.
	RMGRoadStep();
	// (?) The five fields given (no caller: the builder fills its entries
	// in line).
	RMGRoadStep(int tileIndex, CellStruct const & origin, int second, CellStruct const & secondCell, int joint);
	// (?) The copy (no caller: copies are made in line).
	// gamemd 0x5A99F0 RMGRoadStep::RMGRoadStep(RMGRoadStep const &) (?)
	RMGRoadStep(RMGRoadStep const & other) = default;
	RMGRoadStep & operator=(RMGRoadStep const & other) = default;

	int TileIndex;         // +0x00  0xFFFF none
	CellStruct Origin;     // +0x04
	int unknown_08;        // +0x08  0xFFFF none
	CellStruct unknown_0C; // +0x0C
	int Joint;             // +0x10  -1 none
};
static_assert(sizeof(RMGRoadStep) == 20, "a dirt-road queue entry");

struct RectangleStruct;
template<class T> class DynamicVectorClass; // runtime/vectorclass.h

namespace RMG {

// (?) The piece of DirtRoadPieces whose tile is `tile`: DirtRoadCurve and
// the 100 tiles after it are pieces 0 to 100, DirtRoadSlopes and the 7
// after it pieces 101 to 108; any other tile 0. A fastcall (the tile in
// ECX; no caller). Named by behavior.
int RoadPieceIndex(int tile);

// (?) Each piece's TileIndex: DirtRoadCurve + i for pieces 0 to 100,
// DirtRoadSlopes + i - 101 for the eight after (no caller: the road pass
// 0x5A5020 does it in line). Named by behavior.
void SetRoadPieceTiles();

// (?) The road pieces of the dirt-road tiles (0xABE370): 101 for the
// DirtRoadCurve set, then 8 for DirtRoadSlopes. Entries 50, 67, 83 and
// 100 have no joints.
extern RMGRoadPiece DirtRoadPieces[109];

// Not a game function: the pieces with `joints` joints (1..4) one of which
// leaves by `side` (0x82B534 and its counts 0x82B5B4: [side][joints - 1]).
int const * PieceList(int side, int joints, int * count);

// (?) Every cell of the map: unknown_28 0.005, unknown_20 0.001.
void SetCellWeights();

// (?) Whether none of the 14 x 14 cells from (X - 7, Y - 7) holds a cliff.
bool NoCliffsNear(CellStruct const * cell);

// (?) Clears the cells tile `tileIndex` at `origin` would cover (those
// inside the map and with a picture): tile 0xFFFF, sub-tile 0.
void ClearTile(int tileIndex, CellStruct const & origin);

// (?) Whether tile `tileIndex` fits at `origin`: each cell with a picture
// that is inside the map is blank or a ramp of the picture's ramp kind
// and, with `unmarked`, not marked (MarkTile); with `inside`, no cell
// outside the map.
bool TileFits(int tileIndex, CellStruct const & origin, bool unmarked, bool inside);

// (?) Whether the rectangle's corners are inside the map and its cells
// all pavement (Tile_Is_Pave or the eight MiscPaveTile tiles) with
// nothing standing on them.
bool IsPaved(RectangleStruct const * rect);

// (?) Whether the rectangle's corners are inside the map, the 3 x 3 cells
// from its corner are the first two PavedRoads tiles or a median, and the
// three cells below them can be paved over.
bool IsRoadSquare(RectangleStruct const * rect);

// (?) Walks from `from` by `direction` while the strip across the walk
// (1 x 9 going east (2), else 9 x 1) can be paved (with roads and road
// ends when going south (4)) and the cell is short of the rectangle's
// right and bottom edges plus one; answers the last cell before the walk
// stopped, moved back up to three more cells (a draw) when it went more
// than six.
CellStruct * PaveReach(CellStruct * result, CellStruct const * from, RectangleStruct const * rect, int direction);

// (?) Walks from `from` by `direction` to the first PaveTile cell, then on
// to the first cell whose strip (as PaveReach's) can be paved (with roads
// and road ends going south); from there steps back toward `from` by up to
// the distance walked (a draw) while the strip behind can be paved without
// roads. (0, 0) when the walk reaches the rectangle's right or bottom edge
// first.
CellStruct * PaveStart(CellStruct * result, CellStruct const * from, RectangleStruct const * rect, int direction);

// (?) Finds a road piece for the joint at `cell` that leaves by `side`:
// how many joints is drawn (2 to `maxJoints`, a normal deviate) and tried
// in turn; from a drawn place in that list, the first piece whose tile
// fits (TileFits, unmarked and inside) with its joint on `side` at `cell`.
// Answers the tile, its origin and the joint's index, or 0xFFFF, (0, 0)
// and -1.
bool FindRoadPiece(int side, CellStruct const & cell, int maxJoints, int * tileIndex, CellStruct * origin,
	int * joint);

// (?) Lays MiscPaveTile squares over paved rectangles: `cells.Count` / 50
// of them at most, tried ten times as often: at a drawn cell of `cells`,
// the first of five sizes (6 x 4, 4 x 6, 4 x 4, 4 x 2, 2 x 4) that is
// paved there (IsPaved), covered 2 x 2 at a time with one drawn tile of
// MiscPaveTile + 8 .. + 13.
void LayMiscPave(DynamicVectorClass<CellStruct> const & cells);

// The towns and dirt roads (src/mapseed/rmgtowns.cpp, wave 23a). The
// executable passes the generator's object in ECX to the town functions;
// none of them reads it.

// (?) Grows a town of up to `size` cells from `start`: the nearest blank
// cells first (the larger of the steps across and down, plus a draw of
// 0 .. 3), each paved (PaveTile), their blank neighbours inside the map
// with no overlay and not kept clear for a start (+0x45) queued. Kept
// when more than 100 cells were taken and they fill more than 1 / 1.6 of
// their bounding rectangle: the cells next to unpaved ones taken off the
// list, the rest kept clear (+0x45), Count / 3 MiscPaveTile pieces laid
// over them, and the list (new) answered. Else the pavement is taken back
// and null answered.
DynamicVectorClass<CellStruct> * GrowTown(CellStruct const * start, int size);

// (?) Lays a town's streets over its cells' rectangle: streets across
// (PavedRoads, road ends or junctions at the ends) every ten rows from the
// top plus 2 when a long enough paved stretch is found, then streets down
// from the left plus 5 with medians and side pieces.
void PaveTown(DynamicVectorClass<CellStruct> const & cells);

// (?) Places half of Count / 20 .. Count / 10 town buildings (CITY01 ..
// CITY18, "Neutral") on pavement at drawn cells of the town, each tried 60
// times, twice as many tries as buildings wanted.
void PlaceTownBuildings(DynamicVectorClass<CellStruct> const & cells);

// (?) Places 1 .. 5 civilians (CIV1 .. CIV3 infantry, PICK, WINI, BUS, CAR
// vehicles, "Neutral") at drawn empty cells of the town.
void PlaceTownPeople(DynamicVectorClass<CellStruct> const & cells);

// (?) Places 1 .. 4 civilians (as PlaceTownPeople, no BUS) at empty cells
// within 8 of `at`.
void PlaceRoadPeople(CellStruct const * at);

// (?) Lays a dirt road from a junction tile that fits at `at`, piece by
// piece through a ring of 1024 entries: each piece's joints get a road
// piece beyond them or an end piece. True when more than one entry was
// handled; false when no junction fits.
bool LayDirtRoad(CellStruct const * at);

} // namespace RMG
