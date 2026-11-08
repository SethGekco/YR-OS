#pragma once

#include "cell/cellclass.h"
#include "runtime/structures.h"

class HouseClass;

// The map: its cells and bounds. Only the fields the converted functions
// touch are declared (names and original offsets from YRpp MapClass.h).
//
// Cells are indexed y * 512 + x. MapRect.Width is the map's size in cells
// along a diagonal; VisibleRect is the playable area inside it.
class MapClass
{
public:
	RectangleStruct MapRect{};                   // +0xEC
	RectangleStruct VisibleRect{};               // +0xFC
	int CellIterator_NextX = 0;                  // +0x10C
	int CellIterator_NextY = 0;                  // +0x110
	int CellIterator_CurrentY = 0;               // +0x114  YRpp's name; the code uses it as the number of cells left on the current diagonal
	CellClass ** CellIterator_NextCell = nullptr; // +0x118  points into Cells.Items
	CellClass ** CellItems = nullptr;            // +0x13C  Cells.Items (VectorClass<CellClass*> Cells at +0x138)
	int CellCapacity = 0;                        // +0x140  Cells.Capacity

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
};

// Size of the per-cell "surface" array the path finder keeps for the map
// in MapClass::Instance (YRpp: PriorityQueueClassNode::SurfaceDataCount).
int SurfaceDataCount();

// Index of a cell in that array (YRpp: PriorityQueueClassNode::ToSurfaceIndex).
int ToSurfaceIndex(CellStruct const & cell);
