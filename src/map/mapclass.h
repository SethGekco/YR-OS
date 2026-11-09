#pragma once

#include "cell/cellclass.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class HouseClass;

// A link between two path-finding zones (YRpp MapClass.h,
// ZoneConnectionClass), 0x10 bytes: the cells on either side.
struct ZoneConnectionClass
{
	CellStruct FromMapCoords;  // +0x00
	CellStruct ToMapCoords;    // +0x04
	bool unknown_bool_08;      // +0x08  YRpp's name
	CellClass * Cell;          // +0x0C
};

// Equality for DynamicVectorClass<ZoneConnectionClass>::FindItemIndex
// (YRpp defines it as a member); every field must match.
inline bool operator==(ZoneConnectionClass const & left, ZoneConnectionClass const & right)
{
	return left.FromMapCoords == right.FromMapCoords && left.ToMapCoords == right.ToMapCoords
		&& left.unknown_bool_08 == right.unknown_bool_08 && left.Cell == right.Cell;
}

// The map: its cells and bounds. Only the fields the converted functions
// touch are declared (names and original offsets from YRpp MapClass.h).
//
// Cells are indexed y * 512 + x. MapRect.Width is the map's size in cells
// along a diagonal; VisibleRect is the playable area inside it.
class MapClass
{
public:
	// (?) YRpp GScreenClass::Bitfield ("default is 2"): the redraw mode
	// RedrawSidebar records while it is not 2. The map object begins with
	// the GScreenClass part in the executable.
	int RedrawBitfield = 2;                      // +0x0C
	DynamicVectorClass<ZoneConnectionClass> ZoneConnections;  // +0x50
	int ValidMapCellCount = 0;                   // +0x6C  entries of the per-cell level/passability array
	RectangleStruct MapRect{};                   // +0xEC
	RectangleStruct VisibleRect{};               // +0xFC
	int CellIterator_NextX = 0;                  // +0x10C
	int CellIterator_NextY = 0;                  // +0x110
	int CellIterator_CurrentY = 0;               // +0x114  YRpp's name; the code uses it as the number of cells left on the current diagonal
	CellClass ** CellIterator_NextCell = nullptr; // +0x118  points into Cells.Items
	int ZoneIterator_X = 0;                      // +0x11C
	int ZoneIterator_Y = 0;                      // +0x120
	CellClass ** CellItems = nullptr;            // +0x13C  Cells.Items (VectorClass<CellClass*> Cells at +0x138)
	int CellCapacity = 0;                        // +0x140  Cells.Capacity
	unsigned char Redraws = 0;                   // +0x1158 YRpp declares BOOL; the executable counts it up a byte at a time

	// Asks for the screen to be redrawn: the tactical view is flagged as
	// redrawing (when it exists); a non-zero `mode` is recorded as the
	// redraw mode unless it is already 2, and one more redraw counted.
	void RedrawSidebar(int mode);

	// (?) The shroud code's own copy of Unsorted::LevelHeight (0xAC13C8):
	// the static initializer at 0x5617E0 computes it by the same formula
	// (104). Named after that variable.
	static int LevelHeight; // 0xABDE88

	// The one map. In the game this object is the most derived of the
	// GScreen/Display/Radar/... hierarchy (MERGE when those exist).
	static MapClass Instance; // 0x87F7E8

	// Returned for positions off the map; its MapCoords are set to the
	// position asked for.
	static CellClass InvalidCell; // 0xABDC50

	// The cell at a map position, or InvalidCell.
	CellClass * GetCellAt(CellStruct const & cell) const;

	// The cell under a lepton position (X and Y of a CoordStruct), or
	// InvalidCell. YRpp's name; it is GetCellAt for coordinates.
	CellClass * GetTargetCell(Point2D const & leptons) const;

	// Walks every cell of the map diagonal by diagonal: Reset, then Next
	// until the map is exhausted.
	void CellIteratorReset();
	CellClass * CellIteratorNext();

	// The ground height in leptons under a lepton position: the floor
	// height (CellClass::GetFloorHeight) of the cell under it, InvalidCell's
	// (its level) off the map. Looks the cell up on the global map, not
	// `this`.
	int GetZPos(CoordStruct const & coords) const;

	// Whether the position lies inside the playable area (VisibleRect).
	// With `checkLevel` the cell's height raises it on the map's far edge.
	bool IsWithinUsableArea(CellStruct const & cell, bool checkLevel) const;

	// The same test on a cell object (its own coordinates and level).
	bool IsWithinUsableArea(CellClass const * cell, bool checkLevel) const;

	// The same test on a lepton position, with the level check.
	bool IsWithinUsableArea(CoordStruct const & coords) const;

	// Whether all four corner cells of a cell rectangle (X, Y, Width,
	// Height in cells) are within the usable area. YRpp's name.
	bool InLocalRadar(RectangleStruct const * cells, bool checkLevel) const;

	// Always false in this build (the fog of war is compiled out).
	bool IsLocationFogged(CoordStruct const & coords) const;

	// Whether the position lies inside the map's diamond.
	bool CoordinatesLegal(CellStruct const & cell) const;

	// The house's threat estimate for the 4x4 block the cell lies in (its
	// map coordinates; InvalidCell's for a position off the map).
	unsigned GetThreatPosed(CellStruct const & cell, HouseClass * house) const;

	// (?) The flat index into HouseClass::ThreatPosedEstimates of the 4x4
	// block a cell lies in (row + 1, column + 1 of the 130-wide array); a
	// free function of this file in the executable. Named by behavior.
	static int GetThreatPosedIndex(CellStruct const & cell);

	// Whether the cell under a position is still shrouded for the player:
	// the cell is moved up the map by half the position's height in
	// levels (one more, and its south-eastern neighbour is tested too,
	// when the height is an odd number of levels); shrouded unless the
	// cell is Mapped.
	bool IsLocationShrouded(CoordStruct const & coords) const;

	// (?) CoordinatesLegal for a lepton position (the cell under it).
	bool CoordinatesLegal(CoordStruct const & coords) const;

	// (?) The index of a cell in the per-cell level/passability array:
	// (MapRect.Width + 1 + MapRect.Height) * y + x. GetLevelAndPassability-
	// Index clamps it to 0 .. ValidMapCellCount - 1. Named by behavior
	// after YRpp's LevelAndPassability.
	int GetLevelAndPassabilityIndexUnchecked(CellStruct const & cell) const;
	int GetLevelAndPassabilityIndex(CellStruct const & cell) const;

	// (?) The index of the first zone connection from `start` on that has
	// no cell yet and whose straight segment (same X or same Y at both
	// ends) covers `cell` along it within `tolerance` across it; -1 when
	// none. Named by behavior.
	int FindZoneConnection(CellStruct const & cell, int tolerance, int start) const;

	// (?) The cell a position in the visible area's diamond coordinates
	// (column, row relative to VisibleRect) stands for. Named by behavior.
	Point2D * GetCellFromVisibleCoords(Point2D * result, Point2D const * visible) const;

	// (?) Whether a cell object exists at the position (no bounds check in
	// the original; here a position off the 512 x 512 layout answers
	// false).
	bool IsCellAllocated(CellStruct const & cell) const;

	// (?) Starts the zone iterator at the top of the visible area.
	void ZoneIteratorReset();
};

// Size of the per-cell "surface" array the path finder keeps for the map
// in MapClass::Instance (YRpp: PriorityQueueClassNode::SurfaceDataCount).
int SurfaceDataCount();

// Index of a cell in that array (YRpp: PriorityQueueClassNode::ToSurfaceIndex).
int ToSurfaceIndex(CellStruct const & cell);
