#include "map/mapclass.h"

MapClass MapClass::Instance;
CellClass MapClass::InvalidCell;

// gamemd 0x5657A0 MapClass::GetCellAt(CellStruct const &) const
CellClass * MapClass::GetCellAt(CellStruct const & cell) const
{
	int const index = cell.Y * 0x200 + cell.X;
	CellClass * found = nullptr;
	// The bound is the fixed 512 x 512 layout, not Cells.Capacity (compare
	// GetTargetCell).
	if (index >= 0 && index <= 0x3FFFF) {
		found = CellItems[index];
	}
	if (found == nullptr) {
		InvalidCell.MapCoords = cell;
		found = &InvalidCell;
	}
	return found;
}

// gamemd 0x565730 MapClass::GetTargetCell(Point2D const &) const
CellClass * MapClass::GetTargetCell(Point2D const & leptons) const
{
	// Leptons to cells: divide by 256 rounding toward zero (the original
	// adds 255 to negative values before the shift).
	int const x = (leptons.X + ((leptons.X >> 31) & 0xFF)) >> 8;
	int const y = (leptons.Y + ((leptons.Y >> 31) & 0xFF)) >> 8;
	int const index = y * 0x200 + x;
	if (index >= 0 && index < CellCapacity) {
		CellClass * found = CellItems[index];
		if (found != nullptr) {
			return found;
		}
	}
	InvalidCell.MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
	return &InvalidCell;
}

// gamemd 0x578350 MapClass::CellIteratorReset()
void MapClass::CellIteratorReset()
{
	int const width = MapRect.Width;
	CellIterator_NextX = 1;
	CellIterator_NextY = width;
	CellIterator_CurrentY = width - 1;
	CellIterator_NextCell = CellItems + (width * 0x200 + 1);
}

// gamemd 0x578290 MapClass::CellIteratorNext()
CellClass * MapClass::CellIteratorNext()
{
	CellClass ** const at = CellIterator_NextCell;

	if (CellIterator_CurrentY != 0) {
		// Along a diagonal: one cell east and one north, index -511.
		++CellIterator_NextX;
		--CellIterator_CurrentY;
		--CellIterator_NextY;
		CellIterator_NextCell = at - 0x1FF;
		return *at;
	}

	// Start the next diagonal: the start X and Y swap, then one of them
	// steps by one depending on which diagonal this is.
	int const x = CellIterator_NextY;
	int const y = CellIterator_NextX;
	int const width = MapRect.Width;
	CellIterator_NextX = x;
	CellIterator_NextY = y;
	int left;
	if (((x - width - 1 + y) & 1) == 0) {
		left = width - 2;
		CellIterator_NextX = x + 1;
	} else {
		left = width - 1;
		CellIterator_NextY = y + 1;
	}
	CellIterator_CurrentY = left;
	CellIterator_NextCell = CellItems + (CellIterator_NextY * 0x200 + CellIterator_NextX);
	// The cell under the old pointer is returned without a bounds check,
	// as in the original.
	return *at;
}

// gamemd 0x578460 MapClass::IsWithinUsableArea(CellStruct const &, bool) const
bool MapClass::IsWithinUsableArea(CellStruct const & cell, bool checkLevel) const
{
	int const x = cell.X;
	int const y = cell.Y;
	int const width = MapRect.Width;

	int level = 0;
	if (checkLevel) {
		// The cell comes from the global map's array, not from `this` (in
		// the game both are the same object); GetCellAt inlined.
		int const index = y * 0x200 + x;
		CellClass * found = nullptr;
		if (index >= 0 && index <= 0x3FFFF) {
			found = Instance.CellItems[index];
		}
		if (found == nullptr) {
			InvalidCell.MapCoords = cell;
			found = &InvalidCell;
		}
		level = found->Level;
		if (found->SlopeIndex != 0 && x + y < width + 4 + VisibleRect.Y * 2 + level) {
			++level;
		}
	}

	return width + VisibleRect.Y * 2 + level < x + y
		&& x + y <= width + 2 + (VisibleRect.Height + VisibleRect.Y) * 2 + level
		&& x - y < (VisibleRect.Width + VisibleRect.X) * 2 - width
		&& y - x < width - VisibleRect.X * 2;
}

// gamemd 0x568300 MapClass::CoordinatesLegal(CellStruct const &) const
bool MapClass::CoordinatesLegal(CellStruct const & cell) const
{
	int const width = MapRect.Width;
	int const x = cell.X;
	int const y = cell.Y;
	return width < x + y
		&& x - y < width
		&& y - x < width
		&& x + y <= width + MapRect.Height * 2;
}

// gamemd 0x42B1F0 PriorityQueueClassNode::SurfaceDataCount()
int SurfaceDataCount()
{
	MapClass const & map = MapClass::Instance;
	return (map.MapRect.Height + 4) * map.MapRect.Width * 2;
}

// gamemd 0x42B1C0 PriorityQueueClassNode::ToSurfaceIndex(CellStruct const &)
int ToSurfaceIndex(CellStruct const & cell)
{
	int const width = MapClass::Instance.MapRect.Width;
	int const x = cell.X;
	int const y = cell.Y;
	// The second term is an arithmetic shift of a possibly negative value
	// (floor division by two).
	return (x - width - 1 + y) * width + ((x - y - 1 + width) >> 1);
}
