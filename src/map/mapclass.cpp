#include "map/mapclass.h"

#include "house/houseclass.h"

MapClass MapClass::Instance;
CellClass MapClass::InvalidCell;
int MapClass::LevelHeight = 104;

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

// gamemd 0x578540 MapClass::IsWithinUsableArea(CellClass *, bool) const
bool MapClass::IsWithinUsableArea(CellClass const * cell, bool checkLevel) const
{
	int const x = cell->MapCoords.X;
	int const y = cell->MapCoords.Y;
	int const width = MapRect.Width;

	int level = 0;
	if (checkLevel) {
		level = cell->Level;
		if (cell->SlopeIndex != 0 && x + y < width + 4 + VisibleRect.Y * 2 + level) {
			++level;
		}
	}

	return width + VisibleRect.Y * 2 + level < x + y
		&& x + y <= width + 2 + (VisibleRect.Height + VisibleRect.Y) * 2 + level
		&& x - y < (VisibleRect.Width + VisibleRect.X) * 2 - width
		&& y - x < width - VisibleRect.X * 2;
}

// gamemd 0x5785F0 MapClass::IsWithinUsableArea(CoordStruct const &) const
bool MapClass::IsWithinUsableArea(CoordStruct const & coords) const
{
	// Leptons to cells, rounding toward zero (as GetTargetCell), then the
	// cell test with the level check on.
	CellStruct const cell{
		static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8)};
	return IsWithinUsableArea(cell, true);
}

// gamemd 0x578390 MapClass::InLocalRadar(RectangleStruct *, bool) const
bool MapClass::InLocalRadar(RectangleStruct const * cells, bool checkLevel) const
{
	// The rectangle's ints are used as shorts.
	short const left = static_cast<short>(cells->X);
	short const top = static_cast<short>(cells->Y);
	short const right = static_cast<short>(cells->X + cells->Width - 1);
	short const bottom = static_cast<short>(cells->Y + cells->Height - 1);
	return IsWithinUsableArea(CellStruct{left, top}, checkLevel)
		&& IsWithinUsableArea(CellStruct{right, top}, checkLevel)
		&& IsWithinUsableArea(CellStruct{left, bottom}, checkLevel)
		&& IsWithinUsableArea(CellStruct{right, bottom}, checkLevel);
}

// gamemd 0x5865E0 MapClass::IsLocationFogged(CoordStruct const &) const
bool MapClass::IsLocationFogged(CoordStruct const &) const
{
	return false;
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

// gamemd 0x56BCD0 MapClass::GetThreatPosed(const CellStruct&, HouseClass*)
unsigned MapClass::GetThreatPosed(CellStruct const & cell, HouseClass * house) const
{
	// GetCellAt inlined: the coordinates come back from the cell found (or
	// from InvalidCell, which has just been given them).
	CellStruct const coords = GetCellAt(cell)->MapCoords;
	// Divided by four toward zero; the executable adds one to each index
	// through the base offset 0x59F0.
	int const column = static_cast<int>(coords.X) / 4;
	int const row = static_cast<int>(coords.Y) / 4;
	return house->ThreatPosedEstimates[row + 1][column + 1];
}

// gamemd 0x56BC50 MapClass::GetThreatPosedIndex(CellStruct const &) (?)
int MapClass::GetThreatPosedIndex(CellStruct const & cell)
{
	// Each coordinate divided by four toward zero (three added to a
	// negative one before the shift); (row + 1) * 130 + column + 1, the
	// +131 folded into the constant 0x83.
	int const x = cell.X;
	int const y = cell.Y;
	return ((x + ((x >> 31) & 3)) >> 2) + 0x83 + ((y + ((y >> 31) & 3)) >> 2) * 0x82;
}

// gamemd 0x586360 MapClass::IsLocationShrouded(const CoordStruct&)
bool MapClass::IsLocationShrouded(CoordStruct const & coords) const
{
	// The height in levels (truncating; the level height is this file's
	// copy of the constant), halved; an odd count moves one cell further
	// and tests the neighbour too.
	unsigned const levels = static_cast<unsigned>(coords.Z / LevelHeight);
	short const back = static_cast<short>(static_cast<int>(levels) / 2) + ((levels & 1) != 0 ? 1 : 0);
	CellStruct const cell{
		static_cast<short>(static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8) - back),
		static_cast<short>(static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8) - back)};
	// GetCellAt inlined on the global map (not `this`).
	CellClass const * found = Instance.GetCellAt(cell);
	if ((levels & 1) != 0) {
		if ((found->AltFlags & static_cast<unsigned>(AltCellFlag::Mapped)) != 0) {
			return false;
		}
		found = found->GetNeighbourCell(FacingType::SouthEast);
	}
	return (found->AltFlags & static_cast<unsigned>(AltCellFlag::Mapped)) == 0;
}

// gamemd 0x568350 MapClass::CoordinatesLegal(CoordStruct const &) const (?)
bool MapClass::CoordinatesLegal(CoordStruct const & coords) const
{
	int const width = MapRect.Width;
	// Leptons to cells as shorts, divided by 256 toward zero.
	int const x = static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8);
	int const y = static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8);
	return width < x + y
		&& x - y < width
		&& y - x < width
		&& x + y <= width + MapRect.Height * 2;
}

// gamemd 0x56D430 MapClass::GetLevelAndPassabilityIndexUnchecked(CellStruct const &) const (?)
int MapClass::GetLevelAndPassabilityIndexUnchecked(CellStruct const & cell) const
{
	return (MapRect.Width + 1 + MapRect.Height) * cell.Y + cell.X;
}

// gamemd 0x56D3F0 MapClass::GetLevelAndPassabilityIndex(CellStruct const &) const (?)
int MapClass::GetLevelAndPassabilityIndex(CellStruct const & cell) const
{
	int const index = (MapRect.Width + 1 + MapRect.Height) * cell.Y + cell.X;
	if (index < 0) {
		return 0;
	}
	if (index >= ValidMapCellCount) {
		return ValidMapCellCount - 1;
	}
	return index;
}

// gamemd 0x56DA10 MapClass::FindZoneConnection(CellStruct const &, int, int) const (?)
int MapClass::FindZoneConnection(CellStruct const & cell, int tolerance, int start) const
{
	for (int index = start; index < ZoneConnections.Count; ++index) {
		ZoneConnectionClass const & connection = ZoneConnections.Items[index];
		if (connection.Cell != nullptr) {
			continue;
		}
		CellStruct const & from = connection.FromMapCoords;
		CellStruct const & to = connection.ToMapCoords;
		int distance;
		if (from.X == to.X) {
			// A north-south segment: the cell's Y within it, its X near.
			if (!(from.Y <= cell.Y && cell.Y <= to.Y)) {
				continue;
			}
			distance = cell.X - from.X;
		} else {
			// Otherwise the cell's X within it (the segment is taken as
			// east-west), its Y near.
			if (!(from.X <= cell.X && cell.X <= to.X)) {
				continue;
			}
			distance = cell.Y - from.Y;
		}
		if (distance < 0) {
			distance = -distance;
		}
		if (distance <= tolerance) {
			return index;
		}
	}
	return -1;
}

// gamemd 0x5654A0 MapClass::GetCellFromVisibleCoords(Point2D *, Point2D const *) const (?)
Point2D * MapClass::GetCellFromVisibleCoords(Point2D * result, Point2D const * visible) const
{
	int const width = MapRect.Width;
	int const column = visible->X + VisibleRect.X;
	int const row = visible->Y + VisibleRect.Y;
	// Arithmetic shifts: floor division by two.
	result->X = ((row + 1) >> 1) + column;
	result->Y = width + (row >> 1) - column;
	return result;
}

// gamemd 0x5657E0 MapClass::IsCellAllocated(CellStruct const &) const (?)
bool MapClass::IsCellAllocated(CellStruct const & cell) const
{
	int const index = cell.Y * 0x200 + cell.X;
	if (index < 0 || index > 0x3FFFF) {
		return false; // deliberate: the original reads outside the array
	}
	return CellItems[index] != nullptr;
}

// gamemd 0x578850 MapClass::ZoneIteratorReset() (?)
void MapClass::ZoneIteratorReset()
{
	ZoneIterator_X = VisibleRect.X + 1 + VisibleRect.Y;
	ZoneIterator_Y = MapRect.Width - VisibleRect.X + VisibleRect.Y;
}

// gamemd 0x578080 MapClass::GetZPos(CoordStruct*)
int MapClass::GetZPos(CoordStruct const & coords) const
{
	// GetTargetCell inlined on the global map's cells (Cells.Items and
	// Cells.Capacity at 0x87F924 / 0x87F928, not `this`); a position off
	// the map asks InvalidCell, whose coordinates were just set.
	Point2D const position{coords.X, coords.Y};
	CellClass const * cell = Instance.GetTargetCell(position);
	return cell->GetFloorHeight(position);
}

#include "tactical/tacticalclass.h"

// gamemd 0x4F42F0 MapClass::RedrawSidebar(int)
void MapClass::RedrawSidebar(int mode)
{
	if (TacticalClass::Instance != nullptr) {
		TacticalClass::Instance->Redrawing = true;
	}
	if (mode != 0) {
		if (RedrawBitfield != 2) {
			RedrawBitfield = mode;
		}
		// 0x578AC0, a byte increment of +0x1158, inlined here.
		++Redraws;
	}
}
