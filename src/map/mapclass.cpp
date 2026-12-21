#include "map/mapclass.h"

#include "display/displayclass.h"
#include "game/fpscounter.h"
#include "game/gameoptionsclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "library/alpha2.h"
#include "library/alpha4.h"
#include "library/beta4.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma10.h"
#include "library/gamma11.h"
#include "library/gamma2.h"
#include "library/gamma3.h"
#include "library/gamma4.h"
#include "library/gamma5.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "map/cellspread.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "session/sessionclass.h"
#include "spotlight/spotlightclass.h"
#include "tactical/tacticalclass.h"
#include "types/warheadtypeclass.h"

#include <new>

// gamemd 0x565060 MapClass::InvalidCell initializer (?)
// The cell made by CellClass's constructor (0x47BBF0), its destructor
// (0x47BB60, through the stub 0x565080) registered with atexit.
// gamemd 0x565080 MapClass::InvalidCell exit routine (?)
CellClass MapClass::InvalidCell; // 0xABDC50
int MapClass::LevelHeight = 104;

// gamemd 0x5657A0 MapClass::GetCellAt(CellStruct const &) const
CellClass * MapClass::GetCellAt(CellStruct const & cell) const
{
	int const index = cell.Y * 0x200 + cell.X;
	CellClass * found = nullptr;
	// The bound is the fixed 512 x 512 layout, not Cells.Capacity (compare
	// GetTargetCell).
	if (index >= 0 && index <= 0x3FFFF) {
		found = Cells.Items[index];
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
	if (index >= 0 && index < Cells.Capacity) {
		CellClass * found = Cells.Items[index];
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
	CellIterator_NextCell = Cells.Items + (width * 0x200 + 1);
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
	CellIterator_NextCell = Cells.Items + (CellIterator_NextY * 0x200 + CellIterator_NextX);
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
			found = Instance.Cells.Items[index];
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

// gamemd 0x578640 MapClass::IsWithinRect(RectangleStruct const &, CellStruct const &, bool) const (?)
bool MapClass::IsWithinRect(RectangleStruct const & rect, CellStruct const & cell, bool checkLevel) const
{
	int const x = cell.X;
	int const y = cell.Y;
	int level = 0;
	if (checkLevel) {
		// GetCellAt inlined, on the global map's array.
		int const index = y * 0x200 + x;
		CellClass * found = nullptr;
		if (index >= 0 && index < 0x40000) {
			found = Instance.Cells.Items[index];
		}
		if (found == nullptr) {
			InvalidCell.MapCoords = cell;
			found = &InvalidCell;
		}
		level = found->Level; // +0x11B
		if (found->SlopeIndex != 0 && x + y < MapRect.Width + 4 + rect.Y * 2 + level) { // +0x11C
			++level;
		}
	}
	int const width = MapRect.Width; // +0xF4
	return width + rect.Y * 2 + level < x + y
		&& x + y <= width + 2 + (rect.Height + rect.Y) * 2 + level
		&& x - y < (rect.Width + rect.X) * 2 - width
		&& y - x < width - rect.X * 2;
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

// gamemd 0x5864A0 MapClass::IsLocationGapCovered(CoordStruct const &) const (?)
// (Ghidra's FUN_005864A0: IsLocationShrouded's instructions with the test
// of the Mapped bit replaced by "unknown_13C < 1".)
bool MapClass::IsLocationGapCovered(CoordStruct const & coords) const
{
	unsigned const levels = static_cast<unsigned>(coords.Z / LevelHeight); // 0xABDE88
	short const back = static_cast<short>(static_cast<int>(levels) / 2) + ((levels & 1) != 0 ? 1 : 0);
	CellStruct const cell{
		static_cast<short>(static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8) - back),
		static_cast<short>(static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8) - back)};
	// GetCellAt inlined on the global map (not `this`).
	CellClass const * found = Instance.GetCellAt(cell);
	if ((levels & 1) != 0) {
		if (found->unknown_13C < 1) { // +0x13C
			return false;
		}
		found = found->GetNeighbourCell(FacingType::SouthEast); // 0x481810 with 3
	}
	return found->unknown_13C >= 1;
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

// gamemd 0x565520 MapClass::GetVisibleCoordsFromCell(Point2D *, Point2D const *) const (?)
Point2D * MapClass::GetVisibleCoordsFromCell(Point2D * result, Point2D const * cell) const
{
	int const width = MapRect.Width; // +0xF4
	int const x = cell->X;
	int const y = cell->Y;
	int const diagonal = (width & 1) != 0 ? x - y + 1 : x - y;
	// An arithmetic shift for the diagonal, a division truncating toward
	// zero for the width.
	result->X = (diagonal >> 1) + width / 2 - VisibleRect.X; // +0xFC
	result->Y = y - width + x - VisibleRect.Y;              // +0x100
	return result;
}

// gamemd 0x565660 MapClass::GetVisibleCoordsFromCell(CellStruct *, CellStruct const *) const (?)
CellStruct * MapClass::GetVisibleCoordsFromCell(CellStruct * result, CellStruct const * cell) const
{
	int const width = MapRect.Width;
	int const x = cell->X;
	int const y = cell->Y;
	int const diagonal = (width & 1) != 0 ? x - y + 1 : x - y;
	result->X = static_cast<short>((diagonal >> 1) + width / 2 - VisibleRect.X);
	result->Y = static_cast<short>(y - width + x - VisibleRect.Y);
	return result;
}

// gamemd 0x565470 MapClass::GetCellFromRectCoords(Point2D *, Point2D const *) const (?)
Point2D * MapClass::GetCellFromRectCoords(Point2D * result, Point2D const * coords) const
{
	int const width = MapRect.Width; // +0xF4
	int const column = coords->X;
	int const row = coords->Y;
	result->X = ((row + 1) >> 1) + column;
	result->Y = (row >> 1) + width - column;
	return result;
}

// gamemd 0x5654E0 MapClass::GetRectCoordsFromCell(Point2D *, Point2D const *) const (?)
Point2D * MapClass::GetRectCoordsFromCell(Point2D * result, Point2D const * cell) const
{
	int const width = MapRect.Width; // +0xF4
	int const x = cell->X;
	int const y = cell->Y;
	int const diagonal = (width & 1) != 0 ? x - y + 1 : x - y;
	result->X = (diagonal >> 1) + width / 2;
	result->Y = y - width + x;
	return result;
}

// gamemd 0x565580 MapClass::GetCellFromRectCoords(CellStruct *, CellStruct const *) const (?)
CellStruct * MapClass::GetCellFromRectCoords(CellStruct * result, CellStruct const * coords) const
{
	int const width = MapRect.Width; // +0xF4
	int const column = coords->X;
	int const row = coords->Y;
	result->X = static_cast<short>(((row + 1) >> 1) + column);
	result->Y = static_cast<short>((row >> 1) + width - column);
	return result;
}

// gamemd 0x5655C0 MapClass::GetCellFromVisibleCoords(CellStruct *, CellStruct const *) const (?)
CellStruct * MapClass::GetCellFromVisibleCoords(CellStruct * result, CellStruct const * visible) const
{
	int const width = MapRect.Width;               // +0xF4
	int const column = visible->X + VisibleRect.X; // +0xFC
	int const row = visible->Y + VisibleRect.Y;    // +0x100
	result->X = static_cast<short>(((row + 1) >> 1) + column);
	result->Y = static_cast<short>(width + (row >> 1) - column);
	return result;
}

// gamemd 0x565610 MapClass::GetRectCoordsFromCell(CellStruct *, CellStruct const *) const (?)
CellStruct * MapClass::GetRectCoordsFromCell(CellStruct * result, CellStruct const * cell) const
{
	int const width = MapRect.Width; // +0xF4
	int const x = cell->X;
	int const y = cell->Y;
	int const diagonal = (width & 1) != 0 ? x - y + 1 : x - y;
	result->X = static_cast<short>((diagonal >> 1) + width / 2);
	result->Y = static_cast<short>(y - width + x);
	return result;
}

// gamemd 0x578D60 MapClass::IsShoreTile(int) (?)
bool MapClass::IsShoreTile(int tile)
{
	// The tile arrives in ECX.
	int const first = IsometricTileTypeClass::ShorePieces; // 0xABAD28
	return tile >= first && tile < first + 42;
}

// gamemd 0x578D80 MapClass::IsCliffTile(int, int) (?)
bool MapClass::IsCliffTile(int tile, int side)
{
	// The tile arrives in ECX, the side in EDX.
	if (tile >= IsometricTileTypeClass::CliffSet && tile < IsometricTileTypeClass::CliffSet + 40) { // 0xAA1020
		return true;
	}
	// The four waterfall sets: the first and last tile of a set are open on
	// two sides.
	struct Waterfall
	{
		int Start;
		int OpenA;
		int OpenB;
	};
	Waterfall const waterfalls[4] = {
		{IsometricTileTypeClass::WaterfallEast, 0, 4},  // 0xAA073C
		{IsometricTileTypeClass::WaterfallWest, 1, 3},  // 0xABB110
		{IsometricTileTypeClass::WaterfallSouth, 0, 1}, // 0xAA1050
		{IsometricTileTypeClass::WaterfallNorth, 2, 3}, // 0xAA10A0
	};
	for (Waterfall const & set : waterfalls) {
		if (tile >= set.Start && tile < set.Start + 4) {
			if (tile != set.Start && tile != set.Start + 3) {
				return true;
			}
			return side != set.OpenA && side != set.OpenB;
		}
	}
	return tile >= IsometricTileTypeClass::CliffRamps && tile < IsometricTileTypeClass::CliffRamps + 20; // 0xABBEBC
}

// gamemd 0x584030 MapClass::IsAllWater(RectangleStruct const &) (?)
bool MapClass::IsAllWater(RectangleStruct const & rect)
{
	int const width = rect.Width;   // read once
	int const height = rect.Height;
	for (int j = 0; j < height; ++j) {
		for (int i = 0; i < width; ++i) {
			CellStruct const at{static_cast<short>(rect.X + i), static_cast<short>(rect.Y + j)};
			// GetCellAt inlined, on the global map's array.
			int const index = at.Y * 0x200 + at.X;
			CellClass * cell = nullptr;
			if (index >= 0 && index < 0x40000) {
				cell = Instance.Cells.Items[index];
			}
			if (cell == nullptr) {
				InvalidCell.MapCoords = at;
				cell = &InvalidCell;
			}
			if (cell->Passability != 4 && cell->Passability != 3) { // +0x4C Water, Beach
				return false;
			}
		}
	}
	return true;
}

// gamemd 0x5862C0 MapClass::AnyObjectNear(CellStruct const &, int) (?)
bool MapClass::AnyObjectNear(CellStruct const & center, int radius)
{
	// The bounds are read from `center` again after every cell.
	for (int y = center.Y - radius; y <= center.Y + radius; ++y) {
		for (int x = center.X - radius; x <= center.X + radius; ++x) {
			CellStruct const at{static_cast<short>(x), static_cast<short>(y)};
			int const index = at.Y * 0x200 + at.X;
			CellClass * cell = nullptr;
			if (index >= 0 && index < 0x40000) {
				cell = Instance.Cells.Items[index];
			}
			if (cell == nullptr) {
				InvalidCell.MapCoords = at;
				cell = &InvalidCell;
			}
			if (cell->FirstObject != nullptr) { // +0xE4
				return true;
			}
		}
	}
	return false;
}

// gamemd 0x5657E0 MapClass::IsCellAllocated(CellStruct const &) const (?)
bool MapClass::IsCellAllocated(CellStruct const & cell) const
{
	int const index = cell.Y * 0x200 + cell.X;
	if constexpr (Fixes::Enabled) {
		// FIX MapCellAllocatedBound: the executable reads Cells.Items at any
		// index (outside the array for a cell off the 512 x 512 grid); this
		// answers false outside it.
		if (index < 0 || index > 0x3FFFF) {
			return false;
		}
	}
	return Cells.Items[index] != nullptr; // +0x13C, unchecked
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

#include "game/globals.h"
#include "graphics/surface.h"
#include "messagelist/messagelistclass.h"
#include "runtime/pending.h"
#include "sidebar/sidebarclass.h"
#include "super/chronoscreeneffect.h"
#include "ui/gadgetclass.h"
#include "ui/tooltipmanager.h"
#include "ui/wwmouseclass.h"

bool MapClass::SidebarCursorPending = false;

// gamemd 0x4F4480 GScreenClass::Render()
void MapClass::Render()
{
	Surface * const saved = DSurface::Temp; // 0x887314
	DSurface::Temp = DSurface::Composite;   // 0x88731C
	WWMouseClass::Instance->func_40(DSurface::Composite, false); // slot 16 on 0x887640
	int const flag = RedrawBitfield; // +0x0C
	RedrawBitfield = 0;
	bool const any = flag != 0;
	bool const full = flag == 2;
	if (!ChronoScreenEffect::IsActive()) { // 0x53BAE0
		// The composite surface is read again for each pass.
		TacticalClass::Instance->Render(DSurface::Composite, any, 0); // 0x6D3D10 on 0x887324
		TacticalClass::Instance->Render(DSurface::Composite, any, 1);
		// Slot 16 (+0x40) of `this`: TabClass's override, reached through
		// the tab layer's Instance, the one map object (map/mouseclass.h).
		TabClass::Instance.Draw(full); // 0x6D0A20
		TacticalClass::Instance->Render(DSurface::Composite, any, 2);
	}
	if (SidebarCursorPending && !Unsorted::ArmageddonMode) { // 0xB0B519, 0xA8ED6B
		WWMouseClass::Instance->func_40(DSurface::Sidebar, true); // 0x887300
		SidebarCursorPending = false;
	}
	if (DisplayClass::Buttons != nullptr) { // 0xA8EF54
		DisplayClass::Buttons->DrawAll(false); // slot 11
	}
	MessageListClass::Instance.Draw(); // 0x5D49A0 on 0xA8BC60
	if constexpr (Library::Points) {
		// LIBRARY Gamma3 FPS counter (0.3).
		Library::Gamma3::Draw_Fps(DSurface::Composite);
		// LIBRARY Gamma4 release note (0.4).
		Library::Gamma4::Draw_Release_Note(DSurface::Composite);
		// LIBRARY Gamma7 ProduceCashDisplay= (Ares 0.B).
		Library::Gamma7::Draw_Cash_Texts(DSurface::Composite);
	}
	if (ToolTipManager::GameInstance != nullptr) { // 0x887368
		ToolTipManager::GameInstance->Draw(false); // slot 3
	}
	if (Unsorted::EnableMPDebug) { // 0xA8B8B4
		// CL is cleared before the call; the callee takes no notice of it.
		Unsorted::DrawMPDebugInfo(); // 0x55F1E0
	}
	WWMouseClass::Instance->func_3C(DSurface::Composite, false); // slot 15
	vt_entry_44(); // slot 17 (+0x44)
	DSurface::Temp = saved;
}

// The map object's slot 17 (+0x44): its entry is GScreenClass's body,
// 0x4F45B0, converted by the display layer as the static
// DisplayClass::vt_entry_44 (display/displaybuttons.cpp, which holds the
// marker); this member only calls it.
void MapClass::vt_entry_44()
{
	DisplayClass::vt_entry_44(); // 0x4F45B0
}

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "object/objectclass.h"
#include "types/objecttypeclass.h"
#include "display/foundationcopy.h"

namespace
{
	// The lower range's members AddContentAt and RemoveContentAt use.

	// CellClass::AddContent(ObjectClass *, bool) 0x47E8A0.
	void Cell_AddContent(CellClass * cell, ObjectClass * object, bool alt)
	{
		cell->AddContent(object, alt);
	}

	// CellClass::RecalcAttributes(int) 0x47D2B0.
	void Cell_RecalcAttributes(CellClass * cell, int level)
	{
		cell->RecalcAttributes(level);
	}

	// ++CellClass::OccupyHeightsCoveringMe (+0x100).
	void Cell_CoverOnceMore(CellClass * cell)
	{
		++cell->OccupyHeightsCoveringMe;
	}

	// --CellClass::OccupyHeightsCoveringMe unless it is zero.
	void Cell_CoverOnceLess(CellClass * cell)
	{
		if (cell->OccupyHeightsCoveringMe != 0) {
			--cell->OccupyHeightsCoveringMe;
		}
	}

	// BuildingTypeClass::CanHideThings (+0x1766).
	bool Type_CanHideThings(BuildingTypeClass const * type)
	{
		return type->CanHideThings;
	}

	// BuildingTypeClass::OccupyHeight (+0xEF8).
	int Type_OccupyHeight(BuildingTypeClass const * type)
	{
		return type->OccupyHeight;
	}

	// BuildingTypeClass::RemoveOccupy (+0x1624) and AddOccupy (+0x1664),
	// eight Point2D each.
	Point2D const * Type_RemoveOccupy(BuildingTypeClass const * type)
	{
		return type->RemoveOccupy;
	}

	Point2D const * Type_AddOccupy(BuildingTypeClass const * type)
	{
		return type->AddOccupy;
	}

	// The slot of the cell at (`column`, `row`) of the foundation in the
	// 0x800-byte table both functions keep of the cells already counted,
	// or -1. Negative offsets are brought into range by adding 16 once,
	// so the table tells cells apart modulo 16 in each direction. The
	// original indexes its stack with whatever comes out; an offset that
	// still falls outside the table is not looked up or recorded here.
	int SeenSlot(int & column, int & row)
	{
		if (column < 0) {
			column += 0x10;
		}
		if (row < 0) {
			row += 0x10;
		}
		int const slot = row * 0x10 + column;
		return slot >= 0 && slot < 0x800 ? slot : -1;
	}
}

// gamemd 0x5683C0 MapClass::AddContentAt(CellStruct*, TechnoClass*)
void MapClass::AddContentAt(CellStruct const * cell, ObjectClass * object)
{
	if (object == nullptr) {
		return;
	}
	// Read once, before the virtual calls.
	int const capacity = Cells.Capacity;
	if (!object->GetType()->AllowCellContent) {
		return;
	}
	if (object->InWhichLayer() != Layer::Ground) {
		return;
	}
	// The cell test made before every lookup below.
	auto const exists = [this, capacity](CellStruct position) {
		int const index = position.Y * 0x200 + position.X;
		return index >= 0 && index < capacity && Cells.Items[index] != nullptr;
	};

	// The first 32 cells of the foundation. (The original leaves the
	// buffer unset when the object hands back no list; here that is an
	// empty foundation.)
	CellStruct foundation[32];
	foundation[0] = CellStruct{0x7FFF, 0x7FFF};
	Copy_Foundation(object->GetFoundationData(false), 32, foundation); // 0x48DEE0

	for (CellStruct const * offset = foundation; offset->X != 0x7FFF || offset->Y != 0x7FFF; ++offset) {
		CellStruct const position{static_cast<short>(offset->X + cell->X), static_cast<short>(offset->Y + cell->Y)};
		if (!exists(position)) {
			continue;
		}
		Cell_AddContent(GetCellAt(position), object, object->OnBridge);
		// Looked up afresh (GetCellAt inlined both times).
		Cell_RecalcAttributes(GetCellAt(position), -1);
	}

	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Foundation=Custom (Ares 0.1): the cells past the
		// copy's 31.
		for (CellStruct const * offset = Library::Gamma1::Foundation_Rest(object);
			 offset != nullptr && (offset->X != 0x7FFF || offset->Y != 0x7FFF); ++offset) {
			CellStruct const position{static_cast<short>(offset->X + cell->X), static_cast<short>(offset->Y + cell->Y)};
			if (exists(position)) {
				Cell_AddContent(GetCellAt(position), object, object->OnBridge);
				Cell_RecalcAttributes(GetCellAt(position), -1);
			}
		}
	}

	// A building that hides what stands behind it counts itself into the
	// cells up the screen from its foundation.
	if (object->WhatAmI() != AbstractType::Building) {
		return;
	}
	BuildingClass const * const building = static_cast<BuildingClass const *>(object);
	if (!Type_CanHideThings(building->Type)) {
		return;
	}
	int height = Type_OccupyHeight(building->Type) - 1;
	if (height <= 0) {
		height = 1;
	}

	bool seen[0x800] = {};
	for (CellStruct const * offset = foundation; offset->X != 0x7FFF || offset->Y != 0x7FFF; ++offset) {
		int column = offset->X;
		int row = offset->Y;
		CellStruct position{static_cast<short>(offset->X + cell->X), static_cast<short>(cell->Y + offset->Y)};
		for (int left = height; left != 0; --left) {
			// Off the top or the left of the map: the rest of the count
			// runs out with nothing done.
			if (position.X < 0 || position.Y < 0) {
				continue;
			}
			int const slot = SeenSlot(column, row);
			if (slot >= 0 && !seen[slot]) {
				// Marked whether or not the cell exists.
				seen[slot] = true;
				if (exists(position)) {
					Cell_CoverOnceMore(GetCellAt(position));
				}
			}
			--position.X;
			--position.Y;
			--column;
			--row;
		}
	}

	// The type's eight RemoveOccupy and AddOccupy offsets; an unset entry
	// is (0xFFFF, 0xFFFF) as two ints. Going by what is done with them,
	// YRpp's two names are the wrong way round: the cells at the
	// RemoveOccupy offsets (+0x1624) are counted in here and out again by
	// RemoveContentAt, those at the AddOccupy offsets (+0x1664) are counted
	// out here (never below zero) and RemoveContentAt does not put them
	// back. The type is read again for every entry.
	for (int i = 0; i < 8; ++i) {
		Point2D const * const counted = Type_RemoveOccupy(building->Type);
		if (counted[i].X != 0xFFFF || counted[i].Y != 0xFFFF) {
			CellStruct const position{
				static_cast<short>(cell->X + static_cast<short>(counted[i].X)),
				static_cast<short>(cell->Y + static_cast<short>(counted[i].Y))};
			if (exists(position)) {
				Cell_CoverOnceMore(GetCellAt(position));
			}
		}
		Point2D const * const uncounted = Type_AddOccupy(building->Type);
		if (uncounted[i].X != 0xFFFF || uncounted[i].Y != 0xFFFF) {
			CellStruct const position{
				static_cast<short>(cell->X + static_cast<short>(uncounted[i].X)),
				static_cast<short>(cell->Y + static_cast<short>(uncounted[i].Y))};
			if (exists(position)) {
				Cell_CoverOnceLess(GetCellAt(position));
			}
		}
	}
}

// gamemd 0x5687F0 MapClass::RemoveContentAt(CellStruct*, TechnoClass*)
void MapClass::RemoveContentAt(CellStruct const * cell, ObjectClass * object)
{
	if (object == nullptr) {
		return;
	}
	// Read once, before the virtual calls.
	int const capacity = Cells.Capacity;
	if (!object->GetType()->AllowCellContent) {
		return;
	}
	if (object->InWhichLayer() != Layer::Ground) {
		return;
	}
	auto const exists = [this, capacity](CellStruct position) {
		int const index = position.Y * 0x200 + position.X;
		return index >= 0 && index < capacity && Cells.Items[index] != nullptr;
	};

	// As in AddContentAt.
	CellStruct foundation[32];
	foundation[0] = CellStruct{0x7FFF, 0x7FFF};
	Copy_Foundation(object->GetFoundationData(false), 32, foundation); // 0x48DEE0

	for (CellStruct const * offset = foundation; offset->X != 0x7FFF || offset->Y != 0x7FFF; ++offset) {
		CellStruct const position{static_cast<short>(offset->X + cell->X), static_cast<short>(offset->Y + cell->Y)};
		if (!exists(position)) {
			continue;
		}
		GetCellAt(position)->RemoveContent(object, object->OnBridge);
		Cell_RecalcAttributes(GetCellAt(position), -1);
	}

	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Foundation=Custom (Ares 0.1): the cells past the
		// copy's 31.
		for (CellStruct const * offset = Library::Gamma1::Foundation_Rest(object);
			 offset != nullptr && (offset->X != 0x7FFF || offset->Y != 0x7FFF); ++offset) {
			CellStruct const position{static_cast<short>(offset->X + cell->X), static_cast<short>(offset->Y + cell->Y)};
			if (exists(position)) {
				GetCellAt(position)->RemoveContent(object, object->OnBridge);
				Cell_RecalcAttributes(GetCellAt(position), -1);
			}
		}
	}

	if (object->WhatAmI() != AbstractType::Building) {
		return;
	}
	BuildingClass const * const building = static_cast<BuildingClass const *>(object);
	if (!Type_CanHideThings(building->Type)) {
		return;
	}
	int height = Type_OccupyHeight(building->Type) - 1;
	if (height <= 0) {
		height = 1;
	}

	// The cells AddContentAt counted the building into, each once, never
	// below zero.
	bool seen[0x800] = {};
	for (CellStruct const * offset = foundation; offset->X != 0x7FFF || offset->Y != 0x7FFF; ++offset) {
		int column = offset->X;
		int row = offset->Y;
		CellStruct position{static_cast<short>(offset->X + cell->X), static_cast<short>(cell->Y + offset->Y)};
		for (int left = height; left != 0; --left) {
			if (position.X < 0 || position.Y < 0) {
				continue;
			}
			int const slot = SeenSlot(column, row);
			if (slot >= 0 && !seen[slot]) {
				seen[slot] = true;
				if (exists(position)) {
					Cell_CoverOnceLess(GetCellAt(position));
				}
			}
			--position.X;
			--position.Y;
			--column;
			--row;
		}
	}

	// Only the RemoveOccupy offsets (+0x1624) are undone: the cells
	// AddContentAt counted out through the AddOccupy offsets stay as they
	// are (see there).
	for (int i = 0; i < 8; ++i) {
		Point2D const * const counted = Type_RemoveOccupy(building->Type);
		if (counted[i].X != 0xFFFF || counted[i].Y != 0xFFFF) {
			CellStruct const position{
				static_cast<short>(cell->X + static_cast<short>(counted[i].X)),
				static_cast<short>(cell->Y + static_cast<short>(counted[i].Y))};
			if (exists(position)) {
				Cell_CoverOnceLess(GetCellAt(position));
			}
		}
	}
}

#include "display/displayclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"

// gamemd 0x56D230 MapClass::GetMovementZoneType(CellStruct const &, MovementZone, bool)
int MapClass::GetMovementZoneType(CellStruct const & cell, MovementZone movementZone, bool isBridge) const
{
	CellStruct const * position = &cell;
	if (isBridge) {
		// The cells come from the global map (GetCellAt inlined against
		// MapClass::Instance), the tables below from `this`.
		CellClass const * const here = Instance.GetCellAt(cell);
		if ((here->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) {
			int const index = FindZoneConnection(cell, 1, 0);
			if (index == -1) {
				return -1;
			}
			ZoneConnectionClass const & connection = ZoneConnections.Items[index];
			position = &connection.FromMapCoords;
			if (!connection.unknown_bool_08) {
				CellClass const * walk = Instance.GetCellAt(cell);
				// East along a connection whose ends differ in X, south
				// otherwise.
				FacingType const facing = connection.FromMapCoords.X != connection.ToMapCoords.X
					? FacingType::East : FacingType::South;
				while ((walk->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) {
					walk = walk->GetNeighbourCell(facing);
				}
				if ((walk->Tile_Is_Bridge() || walk->Tile_Is_WoodBridge()) && walk->Land != LandType::Rock) {
					position = &connection.ToMapCoords;
				}
				if constexpr (Library::Points) {
					// LIBRARY Alpha2 TrainBridgeSet (1.05): a rail bridge
					// tile too.
					if (Library::Alpha2::Tile_Is_Rail_Bridge(walk) && walk->Land != LandType::Rock) {
						position = &connection.ToMapCoords;
					}
				}
			}
		}
	}
	int const index = GetLevelAndPassabilityIndex(*position);
	return MovementZones[static_cast<int>(movementZone)][LevelAndPassability[index].ZoneArrayIndex];
}

// gamemd 0x49F420 MapClass::GetRandomCoordsNear(CoordStruct &, CoordStruct const &, int, bool)
CoordStruct * MapClass::GetRandomCoordsNear(CoordStruct & result, CoordStruct const & coords, int distance,
	bool center)
{
	// The direction: the low byte of a random number as the high byte of a
	// signed 16-bit angle (256 directions; 128 and up are negative), turned
	// to radians as (angle - 0x3FFF) * -(2 pi / 65536), the constant at
	// 0x7E2810.
	static constexpr double RadiansPerUnit = -0x1.9222D989F5E57p-14;  // bits 0xBF19222D989F5E57
	int const random = ScenarioClass::Instance->Random.Random();
	short const raw = static_cast<short>((random & 0xFF) << 8);
	double const angle = FPU::Chop_Multiply(static_cast<double>(raw - 0x3FFF), RadiansPerUnit);
	double const reach = static_cast<double>(distance);

	// Y first, then X, as the executable does (both sines come from the
	// table, so the order does not change the values).
	int y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(coords.Y), FPU::Chop_Multiply(Math::sin(angle), reach)));
	int x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), reach), static_cast<double>(coords.X)));
	int z = coords.Z;

	// Outside the 512 x 512 grid the answer is `coords`. The cell numbers
	// are leptons / 256 rounded toward zero, compared unsigned: a position
	// up to 255 leptons below zero counts as cell 0 and passes (kept).
	if (static_cast<unsigned>(x / 256) >= 0x200u || static_cast<unsigned>(y / 256) >= 0x200u) {
		x = coords.X;
		y = coords.Y;
		z = coords.Z;
	}
	if (center) {
		x = x - (x & 0xFF) + 0x80;
		y = y - (y & 0xFF) + 0x80;
	}
	result.X = x;
	result.Y = y;
	result.Z = z;
	return &result;
}

// gamemd 0x49F550 MapClass::AdjacentCoordsAtHeight(CoordStruct &, CoordStruct const &, int) (?)
CoordStruct * MapClass::AdjacentCoordsAtHeight(CoordStruct & result, CoordStruct const & coords, int direction)
{
	CoordStruct const there{coords.X + Unsorted::AdjacentCoord[direction].X, // 0x89F6D8
		coords.Y + Unsorted::AdjacentCoord[direction].Y, coords.Z};
	int const above = coords.Z - Instance.GetZPos(coords); // 0x578080
	int const z = Instance.GetZPos(there) + above;
	result.X = there.X;
	result.Y = there.Y;
	result.Z = z;
	return &result;
}

// gamemd 0x4AA2B0 MapClass::NextObject(ObjectClass *)
ObjectClass * MapClass::NextObject(ObjectClass * current) const
{
	// The table at 0x820030: the layers searched, in this order.
	static constexpr Layer Layers[3] = {Layer::Ground, Layer::Air, Layer::Top};

	ObjectClass * first = nullptr;
	bool takeNext = current == nullptr;
	for (Layer const which : Layers) {
		LayerClass const & layer = LayerArray[static_cast<int>(which)];
		for (int index = 0; index < layer.Count; ++index) {
			ObjectClass * const object = layer.Items[index];
			if (object == nullptr) {
				continue;
			}
			// IsSelectable is asked of every object; then only a techno
			// goes on to CanBeSelectedNow.
			bool const isTechno = (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0;
			if (object->IsSelectable() && isTechno && object->CanBeSelectedNow()) {
				if (first == nullptr) {
					first = object;
				}
				if (takeNext) {
					return object;
				}
				if (current == object) {
					takeNext = true;
				}
			}
		}
	}
	return first;
}

#include "astar/astarclass.h"

#include <cstdio>

namespace {

// The movement zone names at 0x81BA88 (Normal .. CrusherAll), the table
// CCINIClass reads them from; a copy, as src/ini/cciniclass.cpp keeps its
// own in an anonymous namespace.
char const * const MapCheckZoneNames[13] = {
	"Normal", "Crusher", "Destroyer", "AmphibiousDestroyer", "AmphibiousCrusher", "Amphibious",
	"Subterannean", "Infantry", "InfantryDestroyer", "Fly", "Water", "WaterBeach", "CrusherAll",
};

} // namespace

// gamemd 0x587C50 MapClass::CheckMapZones() (?)
bool MapClass::CheckMapZones()
{
	bool passed = true;
	std::FILE * const stream = std::fopen("MapCheck.txt", "w"); // 0x7CA845; 0x82AF00, 0x82AF10
	bool writable = true;
	if constexpr (Fixes::Enabled) {
		// FIX MapCheckFileNull: the executable writes to and closes the
		// null FILE when MapCheck.txt cannot be made (the close faults
		// every time); this checks all the same and writes nothing.
		writable = stream != nullptr;
	}
	// Whether a cell counts as a bridge here: a bridge head (Flags 0x100)
	// unless its owner cell (+0x2C) lies exactly two cells on, along Y
	// for a bridge the other way (0x800), else along X.
	auto const isBridge = [](CellClass const * cell) {
		unsigned const flags = cell->Flags; // +0x140
		if ((flags & static_cast<unsigned>(CellFlag::BridgeHead)) == 0) {
			return false;
		}
		CellClass const * const owner = cell->BridgeOwnerCell;
		if (owner == nullptr) {
			return true;
		}
		int const ahead = (flags & static_cast<unsigned>(CellFlag::BridgeDir)) != 0
			? owner->MapCoords.Y - cell->MapCoords.Y
			: owner->MapCoords.X - cell->MapCoords.X;
		return ahead != 2;
	};
	CellIteratorReset(); // in line
	for (CellClass * cell = CellIteratorNext(); cell != nullptr; cell = CellIteratorNext()) { // 0x578290
		if (!IsWithinUsableArea(cell, true)) { // 0x578540
			continue;
		}
		// The names' pointers walked from 0x81BA88 to 0x81BABC; those of
		// Subterannean (0x81BAA0) and Fly (0x81BAAC) are passed over.
		for (int zone = 0; zone < 13; ++zone) {
			if (zone == static_cast<int>(MovementZone::Fly) || zone == static_cast<int>(MovementZone::Subterrannean)) {
				continue;
			}
			bool const ground = MovementAdjustArray[zone][cell->Passability] == 1; // 0x82A594; +0x4C, unchecked
			bool const bridge = isBridge(cell);
			if (!ground && !bridge) {
				continue;
			}
			ZoneIteratorReset(); // in line
			for (CellClass * other = ZoneIteratorNext(); other != nullptr; other = ZoneIteratorNext()) { // 0x578710
				CellStruct * const from = &cell->MapCoords; // +0x24
				CellStruct * const to = &other->MapCoords;
				// Each pair once: the other cell lies further on, by X + Y,
				// then by X - Y.
				int const fromSum = from->X + from->Y;
				int const toSum = to->X + to->Y;
				if (!(fromSum < toSum || (toSum == fromSum && from->X - from->Y < to->X - to->Y))) {
					continue;
				}
				bool const otherGround = MovementAdjustArray[zone][other->Passability] == 1;
				bool const otherBridge = isBridge(other);
				// One zone by the tables, but no way by the path finder.
				auto const fails = [&](bool fromBridge, bool toBridge) {
					return AreCellsInSameZone(from, to, zone, fromBridge, toBridge, false) // 0x56D100
						&& AStarClass::Instance.AttemptPath(from, to, nullptr, fromBridge, toBridge,
							   static_cast<MovementZone>(zone)) == 0x7FFFFFFF; // 0x87E8B8; 0x42D170
				};
				auto const report = [&](char const * format) {
					passed = false;
					if (writable) {
						std::fprintf(stream, format, static_cast<int>(from->X), static_cast<int>(from->Y),
							static_cast<int>(to->X), static_cast<int>(to->Y), MapCheckZoneNames[zone]); // 0x7CA7D8
					}
				};
				if (otherGround && ground && fails(false, false)) {
					report("Failure: (%d,%d)->(%d,%d) ; (ground->ground) ; MZONE %s\n"); // 0x82AEC4
				}
				if (otherBridge) {
					if (bridge && fails(true, true)) {
						report("Failure: (%d,%d)->(%d,%d) ; (bridge->bridge) ; MZONE %s\n"); // 0x82AE88
					}
					if (ground && fails(false, true)) {
						report("Failure: (%d,%d)->(%d,%d) ; (ground->bridge) ; MZONE %s\n"); // 0x82AE4C
					}
				}
				if (otherGround && bridge && fails(true, false)) {
					report("Failure: (%d,%d)->(%d,%d) ; (bridge->ground) ; MZONE %s\n"); // 0x82AE10
				}
			}
		}
	}
	if (writable) {
		std::fclose(stream); // 0x7CA75B
	}
	return passed;
}

namespace
{
// Whether the cell holds a firestorm wall section that is switched on and
// not owned by `house` (the test FindFirstFirestorm makes on each cell).
bool HoldsActiveFirestorm(CellClass const * cell, HouseClass const * house)
{
	BuildingClass const * const building = static_cast<BuildingClass const *>(cell->GetBuilding());
	return building != nullptr && building->Type->FirestormWall && building->Owner->FirestormActive
		&& building->Owner != house;
}

// Leptons to a cell number: divide by 256 rounding toward zero.
short LeptonsToCell(int leptons)
{
	return static_cast<short>((leptons + ((leptons >> 31) & 0xFF)) >> 8);
}
}

// gamemd 0x5880A0 MapClass::FindFirstFirestorm(CoordStruct *, CoordStruct const &, CoordStruct const &, HouseClass const *) const
CoordStruct * MapClass::FindFirstFirestorm(CoordStruct * result, CoordStruct const & start,
	CoordStruct const & end, HouseClass const * house) const
{
	// The answer for "none": the zero CoordStruct at 0xABDC10 (zeroed by
	// the static initializer 0x5618C0).
	CoordStruct const none{0, 0, 0};
	if (start.X == end.X && start.Y == end.Y && start.Z == end.Z) {
		*result = none;
		return result;
	}

	short cellX = LeptonsToCell(start.X);
	short cellY = LeptonsToCell(start.Y);
	short const endCellX = LeptonsToCell(end.X);
	short const endCellY = LeptonsToCell(end.Y);

	if (cellX == endCellX || cellY == endCellY) {
		// Along a column (same cell X) or a row (same cell Y): cell by
		// cell from the start, stopping before the end's cell. The cells
		// are looked up on the global map with GetCellAt's fixed bound.
		bool const alongY = cellX == endCellX;
		short const step = alongY ? (endCellY <= cellY ? -1 : 1) : (endCellX <= cellX ? -1 : 1);
		for (;;) {
			if (cellX == endCellX && cellY == endCellY) {
				*result = none;
				return result;
			}
			if (HoldsActiveFirestorm(Instance.GetCellAt(CellStruct{cellX, cellY}), house)) {
				break;
			}
			if (alongY) {
				cellY = static_cast<short>(cellY + step);
			} else {
				cellX = static_cast<short>(cellX + step);
			}
		}
		result->X = cellX * 0x100 + 0x80;
		result->Y = cellY * 0x100 + 0x80;
		result->Z = 0;
		return result;
	}

	// A slanted line: from cell boundary to cell boundary. x and y are the
	// next boundary ahead in each axis (for a line going down in an axis,
	// the low edge of the start's cell; going up, the high edge), tx and
	// ty how far along the line each lies (0 at the start, 1 at the end).
	// The remainder is C's (toward zero), as in the executable.
	int const stepX = end.X <= start.X ? -0x100 : 0x100;
	int const stepY = end.Y <= start.Y ? -0x100 : 0x100;
	int x = start.X - start.X % 0x100 + (stepX < 0 ? 0 : 0x100);
	int y = start.Y - start.Y % 0x100 + (stepY < 0 ? 0 : 0x100);
	double const spanX = static_cast<double>(end.X - start.X);
	double const spanY = static_cast<double>(end.Y - start.Y);
	double tx = FPU::Chop_Divide(static_cast<double>(x - start.X), spanX);
	double ty = FPU::Chop_Divide(static_cast<double>(y - start.Y), spanY);
	double const perLeptonX = FPU::Chop_Divide(1.0, spanX);
	double const perLeptonY = FPU::Chop_Divide(1.0, spanY);

	while ((tx <= 1.0 || ty <= 1.0) && tx >= 0.0 && ty >= 0.0) {
		// The cell under the pair of boundaries (x, y), not under the
		// point of the line: the first cell tested is the one diagonally
		// ahead of the start (kept). GetTargetCell inlined against the
		// global map.
		if (HoldsActiveFirestorm(Instance.GetTargetCell(Point2D{x, y}), house)) {
			result->X = x;
			result->Y = y;
			result->Z = 0;
			return result;
		}
		// Step the axis whose boundary comes first; Y on a tie.
		if (tx < ty) {
			x += stepX;
			tx = FPU::Chop_Multiply(static_cast<double>(x - start.X), perLeptonX);
		} else {
			y += stepY;
			ty = FPU::Chop_Multiply(static_cast<double>(y - start.Y), perLeptonY);
		}
	}
	*result = none;
	return result;
}

#include "library/alpha8.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "types/warheadtypeclass.h"

// gamemd 0x489180 MapClass::GetTotalDamage(int, const WarheadTypeClass*, Armor, int)
int MapClass::GetTotalDamage(int damage, WarheadTypeClass const * warhead, int armor, int distance)
{
	if (damage == 0 || (ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::Inert)) != 0
		|| warhead == nullptr) {
		return 0;
	}
	if (damage < 0) {
		if constexpr (Library::Points) {
			// LIBRARY Delta4 ApplyModifiersOnNegativeDamage= (Phobos 0.4).
			if (Library::Delta4::Negative_Modified(warhead)) {
				return Library::Delta4::Negative_Damage(damage, warhead, armor, distance);
			}
		}
		return distance >= 8 ? 0 : damage;
	}
	// The damage as a float, and the part of it left at the edge of the
	// spread: the product is formed from the exact integer and stored as a
	// float.
	float const full = static_cast<float>(damage);
	float const atMax = FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(damage), static_cast<double>(warhead->PercentAtMax)));
	int const spread = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(warhead->CellSpread), 256.0));
	// fcomp, C3 tested: skipped when the two are equal (or unordered).
	if (atMax != full && !(atMax != atMax) && !(full != full) && spread != 0) {
		double value = FPU::Chop_Subtract(static_cast<double>(full), static_cast<double>(atMax));
		value = FPU::Chop_Multiply(value, static_cast<double>(spread - distance));
		value = FPU::Chop_Divide(value, static_cast<double>(spread));
		value = FPU::Chop_Add(value, static_cast<double>(atMax));
		damage = FPU::Ftol(value);
	}
	if (damage <= 0) {
		damage = 0;
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha8 [ArmorTypes] (1.10): EVerses= past the eleven.
		int const result = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(damage), Library::Alpha8::Verse(warhead, armor)));
		int const cap = RulesClass::Instance->MaxDamage;
		return cap <= result ? cap : result;
	}
	// Quirk: `armor` indexes Verses unchecked in the original.
	int const result = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(damage), warhead->Verses[armor]));
	// Capped at [CombatDamage] MaxDamage (signed compare; the rules are
	// read unchecked).
	int const cap = RulesClass::Instance->MaxDamage;   // +0x16C8
	return cap <= result ? cap : result;
}

// gamemd 0x586780 MapClass::IsAreaFree(RectangleStruct*, int)
bool MapClass::IsAreaFree(RectangleStruct const * cells, int houseIndex) const
{
	unsigned const houseBit = houseIndex == -1 ? 0u : 1u << (static_cast<unsigned>(houseIndex) & 31u);
	for (int x = cells->X; x < cells->X + cells->Width; ++x) {
		for (int y = cells->Y; y < cells->Y + cells->Height; ++y) {
			// The coordinates are used as shorts; the global map's cells.
			CellClass const * const cell = Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
			if (cell->GetTerrain(false) != nullptr
				|| (houseBit & cell->BaseSpacerOfHouses) != 0
				|| cell->OverlayTypeIndex != -1   // +0x44
				|| cell->Passability != 0         // +0x4C
				|| cell->SlopeIndex != 0          // +0x11C
				|| cell->GetBuilding() != nullptr) {
				return false;
			}
		}
	}
	return InLocalRadar(cells, true);
}

// gamemd 0x578AD0 MapClass::MakeTraversable(ObjectClass const*, CellStruct const&)
bool MapClass::MakeTraversable(ObjectClass const * visitor, CellStruct const & cell) const
{
	// The global map's cell, not this object's.
	CellClass const * const where = Instance.GetCellAt(cell);
	for (ObjectClass * object = where->FirstObject; object != nullptr; object = object->NextObject) { // +0xE4, +0x30
		if (object == visitor || object->WhatAmI() != AbstractType::Building) {
			continue;
		}
		BuildingClass * const building = static_cast<BuildingClass *>(object);
		if (!building->Type->Gate) { // +0x520, +0x16B7
			continue;
		}
		// The building's owner (+0x21C) is not checked for null.
		if (building->Owner->IsAlliedWith(visitor)) {
			return building->MakeTraversable();
		}
		if (building->IsTraversable()) {
			return true;
		}
	}
	return true;
}

#include "game/initialvalues.h"
#include "trigger/tagclass.h"

// (?) The tags of the cell kind (trigger type flag 4), named by behavior.
DynamicVectorClass<TagClass *> & MapClass::MapTags = InitialValues::g_8b41a8;
int MapClass::MapTagIndex = 0;

// gamemd 0x577920 MapClass::PointerGotInvalid(AbstractClass*, bool)
void MapClass::PointerGotInvalid(AbstractClass * object, bool /*removed*/)
{
	// The kind is asked twice; a null `object` is not expected (the
	// original calls through it).
	if (object->WhatAmI() == AbstractType::Tag) {
		// The list at this + 0x115C (see the header).
		DynamicVectorClass<CellStruct> & tagged = CellClass::TaggedCells;
		for (int i = 0; i < tagged.Count; ++i) {
			CellClass * const cell = GetCellAt(tagged.Items[i]); // inlined
			if (static_cast<AbstractClass *>(cell->AttachedTag) == object) {
				cell->ReplaceTag(nullptr);
				// The cell's position leaves the list (the first entry
				// that equals it), and the same index is looked at again
				// whether or not an entry was found.
				int const index = tagged.FindItemIndex(cell->MapCoords); // through the vtable
				if (index != -1 && index < tagged.Count) {
					--tagged.Count;
					for (int k = index; k < tagged.Count; ++k) {
						tagged.Items[k] = tagged.Items[k + 1];
					}
				}
				--i;
			}
		}
		InvalidCell.PointerGotInvalid(object);
	}
	if (object->WhatAmI() == AbstractType::Tag) {
		TagClass * const tag = static_cast<TagClass *>(object);
		int const index = MapTags.FindItemIndex(tag); // through the vtable
		if (index != -1 && index < MapTags.Count) {
			--MapTags.Count;
			for (int k = index; k < MapTags.Count; ++k) {
				MapTags.Items[k] = MapTags.Items[k + 1];
			}
		}
	}
}

#include "beacon/beaconmanagerclass.h"
#include "game/typeselecting.h"
#include "radar/radarclass.h"

// gamemd 0x48DC90 MapClass::UnselectAll()
void MapClass::UnselectAll()
{
	// Quirk kept: the first entry is asked again and again until the list
	// is empty. Deselect (slot 84, +0x150) takes a selected object off the
	// list; an entry whose IsSelected is already clear would stay first
	// and be asked forever.
	DynamicVectorClass<ObjectClass *> & selected = ObjectClass::CurrentObjects; // 0xA8ECB8
	while (selected.Count != 0) {
		selected.Items[0]->Deselect();
	}
	Game::SetLastSelectionCommand(0);
	BeaconManagerClass::Instance.DeselectAll(); // a tail jump in the original
}

// gamemd 0x4AE290 MapClass::CenterMap()
void MapClass::CenterMap()
{
	DynamicVectorClass<ObjectClass *> const & selected = ObjectClass::CurrentObjects; // 0xA8ECB8 (Items 0xA8ECBC, Count 0xA8ECC8)
	int const count = selected.Count;
	if (count <= 0) {
		return;
	}
	// The sums wrap as the 32-bit adds do.
	auto const add = [](int a, int b) {
		return static_cast<int>(static_cast<unsigned>(a) + static_cast<unsigned>(b));
	};
	auto const subtract = [](int a, int b) {
		return static_cast<int>(static_cast<unsigned>(a) - static_cast<unsigned>(b));
	};
	CoordStruct sum{0, 0, 0};
	for (int i = 0; i < count; ++i) {
		CoordStruct const & at = selected.Items[i]->Location; // +0x9C
		sum = CoordStruct{add(sum.X, at.X), add(sum.Y, at.Y), add(sum.Z, at.Z)};
	}
	CoordStruct center{sum.X / count, sum.Y / count, sum.Z / count};
	if (count > 2) {
		CoordStruct farthest{0, 0, 0};
		int longest = 0;
		for (int i = 0; i < count; ++i) {
			CoordStruct const & at = selected.Items[i]->Location;
			Vector3D<int> const difference{subtract(center.X, at.X), subtract(center.Y, at.Y),
				subtract(center.Z, at.Z)}; // 0x41C230
			int const length = Math::Length(difference); // 0x41C380
			if (length > longest) {
				longest = length;
				farthest = at;
			}
		}
		// count - 1 is never 0 here; the executable still tests it and
		// gives (0, 0, 0) then.
		int const rest = count - 1;
		center = CoordStruct{subtract(sum.X, farthest.X) / rest, subtract(sum.Y, farthest.Y) / rest,
			subtract(sum.Z, farthest.Z) / rest};
	}
	TacticalClass::Instance->SetTacticalPosition(&center); // 0x887324; 0x6D6070
}

// gamemd 0x5865F0 MapClass::RevealCheck(CellClass *, HouseClass *, bool)
void MapClass::RevealCheck(CellClass * cell, HouseClass * house, bool refreshRadar)
{
	CellStruct where = cell->MapCoords; // +0x24
	for (int level = 1; level < 15; level += 2) {
		// GetCellAt inlined on the map object (0x87F924): a cell off the
		// 512 x 512 layout or not there is InvalidCell (0xABDC50), which is
		// given these coordinates.
		CellClass * const found = Instance.GetCellAt(where);
		if (level - 2 <= found->Level && found->Level <= level) { // +0x11B, a signed byte
			if (refreshRadar) {
				RadarClass::Instance.RefreshCell(&found->MapCoords); // the map object as its radar layer
			}
			Point2D const corner{0, 0};
			ObjectClass * const techno = found->FindTechnoNearestTo(corner, false, nullptr);
			if (techno != nullptr) {
				techno->DiscoveredBy(house); // slot 102 (+0x198), answer unused
			}
		}
		// 16-bit increments, as the original's.
		where.X = static_cast<short>(where.X + 1);
		where.Y = static_cast<short>(where.Y + 1);
	}
}

namespace {

// 0x89E870: the height of one level as the start-up code works it out from
// the view angle (see initialvalues.h); the water test of
// SelectDamageAnimation reads this one, not Unsorted::LevelHeight.
int & ComputedLevelHeight = InitialValues::g_89e870;

} // namespace

// gamemd 0x48A4F0 MapClass::SelectDamageAnimation(int, WarheadTypeClass *, LandType, CoordStruct const &)
AnimTypeClass * MapClass::SelectDamageAnimation(int damage, WarheadTypeClass * warhead, LandType land, CoordStruct const & coords)
{
	// LIBRARY Delta4 CreateAnimsOnZeroDamage= (Phobos 0.4).
	if ((damage == 0 && !(Library::Points && Library::Delta4::Zero_Damage_Anims(warhead))) || warhead == nullptr) {
		return nullptr;
	}
	RulesClass * const rules = RulesClass::Instance; // 0x8871E0

	// The tests run in this order and stop at the first that fails, so the
	// cell lookups (which give InvalidCell the coordinates of a position
	// off the map) happen only for a Conventional warhead on water. The
	// original hands the coordinate itself to both callees, which read its
	// first two fields.
	if (land == LandType::Water && warhead->Conventional
		&& (Instance.GetTargetCell(Point2D{coords.X, coords.Y})->Flags & 0x100u) == 0 // +0x140, CellFlags BridgeHead
		&& coords.Z < Instance.GetZPos(coords) + ComputedLevelHeight * 2) {
		if constexpr (Library::Points) {
			// LIBRARY Delta2 SplashList=, SplashList.PickRandom= (Phobos 0.2).
			AnimTypeClass * chosen = nullptr;
			if (Library::Delta2::Splash(warhead, damage, chosen)) {
				return chosen;
			}
		}
		int const count = rules->SplashList.Count; // +0xBD0
		if (count == 0) {
			return nullptr;
		}
		int step = count * 35 - 1;
		if (damage < step) {
			step = damage;
		}
		// Signed division, toward zero: damage of -34 to -1 gives the
		// first splash. Quirk kept: damage of -35 or less indexes before
		// the list.
		int const index = step / 35;
		if constexpr (Fixes::Enabled) {
			// FIX MapDamageAnimNegative: the executable reads the list at a
			// negative index for damage of -35 or less (-25 for the
			// warhead's AnimList below), a word before its storage; this
			// answers null then.
			if (index < 0) {
				return nullptr;
			}
		}
		return rules->SplashList.Items[index]; // +0xBC4, unchecked
	}

	if (warhead == rules->LightningWarhead) { // +0x17B4
		return rules->WeatherConBoltExplosion; // +0x2F4
	}

	int const count = warhead->AnimList.Count; // +0x114
	if (count == 0) {
		return nullptr;
	}
	// LIBRARY Delta2 AnimList.PickRandom= (Phobos 0.2) in EMEffect='s place.
	if (Library::Points ? Library::Delta2::Anim_List_Random(warhead) : warhead->EMEffect) { // +0x154
		int const pick = ScenarioClass::Instance->Random.RandomRanged(0, count - 1); // +0x218
		return warhead->AnimList.Items[pick]; // +0x108
	}
	int step = count * 25 - 1;
	if (step > damage) {
		step = damage;
	}
	// As above: -24 to -1 gives the first entry; -25 or less reads before
	// the list (quirk kept).
	int index = step / 25;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 (Ares 0.2): -25 or less, the first entry too.
		index = Library::Gamma2::Anim_List_Index(index);
	}
	if constexpr (Fixes::Enabled) {
		if (index < 0) { // FIX MapDamageAnimNegative
			return nullptr;
		}
	}
	return warhead->AnimList.Items[index]; // +0x108, unchecked
}

// w7b vector instantiations. The executable holds these members of the
// vector templates as functions of their own next to MapClass; each
// is, instruction for instruction after renaming, the template body
// converted in runtime/vectorclass.h (SetCapacity 0x40B9A0 / 0x477E10,
// Clear 0x477D20 / 0x40B640, FindItemIndex 0x40BB90, the constructor
// 0x477BE0), compared mechanically on the pseudocode.
class CellClass;
// gamemd 0x589CE0 VectorClass<CellClass *>::SetCapacity(int, CellClass * *)
template bool VectorClass<CellClass *>::SetCapacity(int, CellClass * *);
// gamemd 0x589D90 VectorClass<CellClass *>::Clear()
template void VectorClass<CellClass *>::Clear();
// gamemd 0x5AD010 DynamicVectorClass<CellClass *>::SetCapacity(int, CellClass * *)
template bool DynamicVectorClass<CellClass *>::SetCapacity(int, CellClass * *);
// gamemd 0x5AC5A0 DynamicVectorClass<CellClass *>::Clear()
template void DynamicVectorClass<CellClass *>::Clear();
// gamemd 0x5AD0C0 DynamicVectorClass<CellClass *>::FindItemIndex(CellClass * const &) const
template int DynamicVectorClass<CellClass *>::FindItemIndex(CellClass * const &) const;

// gamemd 0x5678E0 MapClass::RevealArea2(CoordStruct *, int, HouseClass *, DWORD, BYTE, BYTE, BYTE, BYTE)
void MapClass::RevealArea2(CoordStruct const * coords, int radius, HouseClass * house, bool outerRingsOnly,
	bool /*unused*/, bool fogOnly, bool heightCheck, bool increase)
{
	int const level = coords->Z / LevelHeight; // 0xABDE88

	// The centre: one cell down the screen for every 30 pixels the height
	// lifts the point (the division is toward zero; AdjustForZ is asked
	// twice, once per axis).
	int const x = coords->X + (TacticalClass::AdjustForZ(coords->Z) / -30) * 256;
	int const y = coords->Y + (TacticalClass::AdjustForZ(coords->Z) / -30) * 256;
	CellStruct const centre{static_cast<short>(x / 256), static_cast<short>(y / 256)};
	CellStruct const real{static_cast<short>(coords->X / 256), static_cast<short>(coords->Y / 256)};
	// What the height check subtracts again, two cells more than the
	// centre was moved by.
	CellStruct const shift{static_cast<short>(centre.X - real.X - 2), static_cast<short>(centre.Y - real.Y - 2)};

	// A LAN or internet game whose mode does not answer slot 1 (only the
	// cooperative mode does).
	bool online = false;
	if ((SessionClass::Instance.GameMode == 3 || SessionClass::Instance.GameMode == 4)
		&& SessionClass::Instance.MPGameMode != nullptr) { // +0x04
		online = !SessionClass::Instance.MPGameMode->vt_entry_04();
	}

	// CoordinatesLegal inlined, on this map's rectangle.
	if (!CoordinatesLegal(centre)) {
		return;
	}
	if (radius == 0) {
		return;
	}
	// LIBRARY Gamma6 Sight past 10 (Ares 0.6): the wide rings.
	if (radius > (Library::Points ? Library::Gamma6::Reveal_Cap() : 10)) {
		radius = Library::Points ? Library::Gamma6::Reveal_Cap() : 10;
	}

	int count = Library::Points ? Library::Gamma6::Spread_Count(radius, 10) : CellSpread::NumCells[radius];
	CellStruct const * offsets = Library::Points ? Library::Gamma6::Spread_Table(radius, 10) : Unsorted::CellSpreadTable;
	CellStruct const * steps = Library::Points ? Library::Gamma6::Spread_Steps(radius, 10) : Unsorted::CellSpreadInwardStep;
	if (!RulesClass::Instance->RevealByHeight && outerRingsOnly && radius > 2) { // +0x17EE
		int const skip = Library::Points ? Library::Gamma6::Spread_Count(radius - 3, 10) : CellSpread::NumCells[radius - 3];
		count -= skip;
		offsets += skip;
		steps += skip;
	}

	HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	if (house != nullptr && player != nullptr && house != player) {
		if ((house->RadarVisibleTo & (1u << (player->Type->ArrayIndex & 0x1F))) != 0) { // +0x54E4
			house = player;
		}
		if (house != player && house->IsAlliedWith(player) && RulesClass::Instance->AllyReveal) { // +0x17E7
			house = player;
		}
	}
	if (house != player) {
		return;
	}

	for (; count != 0; --count, ++offsets, ++steps) {
		// 16-bit sums.
		CellStruct cell{static_cast<short>(centre.X + offsets->X), static_cast<short>(centre.Y + offsets->Y)};
		if (!CoordinatesLegal(cell)) {
			continue;
		}
		int const across = cell.X - centre.X;
		if ((across < 0 ? -across : across) > radius) {
			continue;
		}
		// The distance in whole cells, cut to 16 bits: sqrt(dy * dy +
		// dx * dx) through _ftol.
		short const dx = static_cast<short>(cell.X - centre.X);
		short const dy = static_cast<short>(cell.Y - centre.Y);
		short const distance = static_cast<short>(FPU::Ftol(Math::sqrt(
			static_cast<double>(dy) * static_cast<double>(dy) + static_cast<double>(dx) * static_cast<double>(dx))));
		if (distance > (Library::Points ? Library::Gamma6::Sight_Circle(radius) : radius)) { // LIBRARY Gamma6 (Ares 0.6)
			continue;
		}

		// GetCellAt inlined on this map's cells (+0x13C).
		CellClass * const target = GetCellAt(cell);

		if (heightCheck && RulesClass::Instance->RevealByHeight) {
			// The cell one step toward the centre, taken back by `shift`;
			// looked up on the global map (0x87F924), not on `this`.
			CellStruct const inward{static_cast<short>(steps->X + (cell.X - shift.X)),
				static_cast<short>(steps->Y + (cell.Y - shift.Y))};
			if (Instance.GetCellAt(inward)->Level > level + 3) { // +0x11B
				continue;
			}
		}

		unsigned const flags = target->Flags; // +0x140
		int const mapX = target->MapCoords.X; // +0x24
		target->Flags = flags & ~static_cast<unsigned>(CellFlag::IsPlot);

		if (fogOnly) {
			// Only cells still fogged somewhere, and only mapped ones.
			if (((flags & static_cast<unsigned>(CellFlag::CenterRevealed)) == 0
					|| (flags & static_cast<unsigned>(CellFlag::EdgeRevealed)) == 0)
				&& (target->AltFlags & static_cast<unsigned>(AltCellFlag::Mapped)) != 0) { // +0x12C
				// Slot 38's one body, called by address on the map object.
				DisplayClass::Instance.MapCellFoggedness(&cell, house);
			}
			continue;
		}

		if (online) {
			// Quirk: three fixed cells are never uncovered in such a game,
			// (7, width + 5), (13, width + 11) and (height + 13, height +
			// width - 15). A cell with X 7 or 13 and the other Y still
			// goes on to the third test.
			int const mapY = target->MapCoords.Y; // +0x26
			if (mapX == 7) {
				if (mapY == MapRect.Width + 5) {
					continue;
				}
			} else if (mapX == 13) {
				if (mapY == MapRect.Width + 11) {
					continue;
				}
			}
			if (mapX == MapRect.Height + 13 && mapY == MapRect.Height - 15 + MapRect.Width) {
				continue;
			}
		}
		// RadarClass's slot 37 body, called by address on the map object.
		RadarClass::Instance.RevealFogShroud(&cell, house, increase);
	}
}

// gamemd 0x567DA0 MapClass::RevealArea3(CoordStruct*, int, int, bool)
void MapClass::RevealArea3(CoordStruct const * coords, int inner, int radius, bool skipReveal)
{
	// LIBRARY Gamma6 Sight past 10 (Ares 0.6): the pictures as far.
	if (radius > (Library::Points ? Library::Gamma6::Picture_Cap() : 11)) {
		radius = Library::Points ? Library::Gamma6::Picture_Cap() : 11;
	} else if (radius < 3) {
		radius = 3;
	}

	int count = Library::Points ? Library::Gamma6::Spread_Count(radius, 11) : CellSpread::NumCells[radius]; // 0x7ED3D0
	if (inner < 0) {
		inner = 0;
	} else {
		if (inner > 8) {
			inner = 8;
		}
		if (inner != 0) {
			count -= CellSpread::NumCells[inner - 1];
		}
	}

	if (skipReveal) {
		return;
	}

	// The centre, as in RevealArea2: one cell down the screen for every 30
	// pixels the height lifts the point (AdjustForZ is asked once per
	// axis); leptons to cells toward zero.
	int const x = coords->X + (TacticalClass::AdjustForZ(coords->Z) / -30) * 256;
	int const y = coords->Y + (TacticalClass::AdjustForZ(coords->Z) / -30) * 256;
	int const centreX = (x + ((x >> 31) & 0xFF)) >> 8;
	int const centreY = (y + ((y >> 31) & 0xFF)) >> 8;

	CellStruct const * offsets = Library::Points ? Library::Gamma6::Spread_Table(radius, 11) : Unsorted::CellSpreadTable; // 0xABD490
	if (inner != 0) {
		offsets += CellSpread::NumCells[inner - 1];
	}

	// The original calls through the tactical view's pointer unchecked;
	// without a view there is nothing to recompute.
	TacticalClass * const tactical = TacticalClass::Instance; // 0x887324
	if (tactical == nullptr) {
		return;
	}

	for (; count != 0; --count, ++offsets) {
		// 16-bit sums.
		CellStruct cell{static_cast<short>(offsets->X + centreX), static_cast<short>(offsets->Y + centreY)};
		// GetCellAt inlined on this map's cells (+0x13C).
		CellClass * const target = GetCellAt(cell);
		char const picture = tactical->GetOcclusion(cell, false);
		if (picture != target->Visibility) { // +0x120
			target->Visibility = picture;
			target->VisibilityChanged = true; // +0x138
			tactical->RegisterCellAsVisible(target);
		}
	}
}

// gamemd 0x48A620 MapClass::FlashbangWarheadAt(int, WarheadTypeClass*, CoordStruct, bool, SpotlightFlags)
void MapClass::FlashbangWarheadAt(int damage, WarheadTypeClass const * warhead, CoordStruct coords, bool force,
	unsigned disableFlags)
{
	if (!(GameOptionsClass::Instance.DetailLevel != 0 // 0xA8EB78
			&& FPSCounter::CurrentFrameRate >= Detail::GetMinFrameRate()) // 0xABCD44
		&& (disableFlags & 0xFu) == 0) {
		return;
	}
	if (!force && (warhead == nullptr || !warhead->Bright)) { // +0x150
		return;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 CombatLightDetailLevel=, CombatLightChance= (Phobos
		// 0.4).
		// LIBRARY Delta6 CombatLightDetailLevel.CheckColored= (Phobos 0.5).
		if (Library::Delta4::Light_Skipped(warhead, disableFlags)) {
			return;
		}
	}

	// A forced light reads the warhead's size unchecked (a null warhead
	// faults there).
	float lightSize = 0.0f;
	if constexpr (Fixes::Enabled) {
		// FIX CombatLightNoWarhead: the executable reads the
		// CombatLightSize of a null warhead when the light is forced (a
		// fault); this takes no size (the light then follows the damage).
		lightSize = warhead != nullptr ? warhead->CombatLightSize : 0.0f;
	} else {
		lightSize = warhead->CombatLightSize; // +0x13C
	}
	int size;
	if (lightSize > 0.0f) { // 0x7E1748
		// At most 1.0 (0x7E2AC8), times 63.0 (0x7E518C), through _ftol.
		float const capped = lightSize > 1.0f ? 1.0f : lightSize;
		size = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(capped), 63.0));
	} else {
		// A 32-bit shift left by six, then an arithmetic shift right by
		// eight.
		size = static_cast<int>(static_cast<unsigned>(damage) << 6) >> 8;
		if (size >= 0x3F) {
			size = 0x3F;
		} else if (size <= 0x15) {
			size = 0x15;
		}
	}

	// The executable ORs the flags into the null answer of a failed
	// allocation: a fault.
	SpotlightClass * const spot = new (std::nothrow) SpotlightClass(coords, size);
	if constexpr (Fixes::Enabled) {
		// FIX CombatLightNoMemory: the executable writes the flags through
		// the null answer of a failed spotlight allocation (a fault); this
		// makes nothing then.
		if (spot == nullptr) {
			return;
		}
	}
	// LIBRARY Delta4 CLIsBlack= (Phobos 0.4): the Iron Curtain's black flash.
	spot->DisableFlags |= Library::Points ? Library::Delta4::Light_Flags(warhead, disableFlags) : disableFlags; // +0x14
}

// gamemd 0x5656D0 MapClass::IsCellMapped(CellStruct) const (?)
unsigned OPENYR_SYSTEM_CALL MapClass::IsCellMapped(CellStruct cell) const
{
	// GetCellAt (0x5657A0) in line on this map's cells (+0x13C), on a copy
	// of the position.
	CellStruct at;
	at.X = cell.X;
	at.Y = cell.Y;
	int const index = at.Y * 0x200 + at.X;
	CellClass * found = nullptr;
	if (index >= 0 && index < 0x40000) {
		found = Cells.Items[index];
	}
	if (found == nullptr) {
		InvalidCell.MapCoords = at;
		found = &InvalidCell;
	}
	return (found->AltFlags >> 3) & 1; // +0x12C
}

// gamemd 0x56E7C0 MapClass::IsBlockClearToMove(CellStruct const *, int, int, int, int, MovementZone, int, bool, bool) const (?)
bool MapClass::IsBlockClearToMove(CellStruct const * origin, int width, int height, int speedType, int zone,
	MovementZone movementZone, int level, bool isBridge, bool noOverlay) const
{
	for (int across = 0; across < width; ++across) {
		for (int down = 0; down < height; ++down) {
			// 16-bit sums; GetCellAt inlined on the global map (0x87F924).
			CellStruct const at{static_cast<short>(origin->X + across), static_cast<short>(origin->Y + down)};
			CellClass const * const cell = Instance.GetCellAt(at);
			if (noOverlay && cell->OverlayTypeIndex != -1) { // +0x44
				return false;
			}
			if (!cell->IsClearToMove(speedType, false, false, zone, movementZone, level, isBridge)) {
				return false;
			}
		}
	}
	return true;
}

// gamemd 0x56D100 MapClass::AreCellsInSameZone(CellStruct *, CellStruct *, int, bool, bool, bool) const (?)
bool MapClass::AreCellsInSameZone(CellStruct const * from, CellStruct const * to, int movementZone,
	bool fromOnBridge, bool toOnBridge, bool mayLeave) const
{
	if (movementZone == -1) {
		return true;
	}
	// Both area tests are the global map's (0x87F7E8; its rectangle at
	// 0x87F8DC), CoordinatesLegal inlined.
	bool const fromUsable = Instance.IsWithinUsableArea(*from, true);
	bool const fromLegal = Instance.CoordinatesLegal(*from);
	if (!fromUsable && fromLegal) {
		return true;
	}
	bool const toUsable = Instance.IsWithinUsableArea(*to, true);
	bool const toLegal = Instance.CoordinatesLegal(*to);
	if (mayLeave && fromUsable && !toUsable && toLegal) {
		return true;
	}
	// The zones are asked of `this`, the destination's first.
	int const toZone = GetMovementZoneType(*to, static_cast<MovementZone>(movementZone), toOnBridge);
	int const fromZone = GetMovementZoneType(*from, static_cast<MovementZone>(movementZone), fromOnBridge);
	return fromZone == toZone;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for ZoneConnectionClass: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x58A3D0 VectorClass<ZoneConnectionClass>::~VectorClass() (deleting)
// gamemd 0x58A420 DynamicVectorClass<ZoneConnectionClass>::~DynamicVectorClass() (deleting)
template VectorClass<ZoneConnectionClass>::~VectorClass();
// gamemd 0x5894A0 VectorClass<ZoneConnectionClass>::Clear()
template void VectorClass<ZoneConnectionClass>::Clear();
// gamemd 0x588CE0 DynamicVectorClass<ZoneConnectionClass>::Clear()
template void DynamicVectorClass<ZoneConnectionClass>::Clear();
// gamemd 0x589530 VectorClass<ZoneConnectionClass>::GetItemIndex(ZoneConnectionClass const *) const
// gamemd 0x588D10 VectorClass<ZoneConnectionClass>::GetItemIndex(ZoneConnectionClass const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ZoneConnectionClass>::GetItemIndex(ZoneConnectionClass const *) const;

// The vector functions the executable holds for SubzoneConnectionStruct: each
// is a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x40B300 VectorClass<SubzoneConnectionStruct>::~VectorClass() (deleting)
template VectorClass<SubzoneConnectionStruct>::~VectorClass();
// gamemd 0x40B140 VectorClass<SubzoneConnectionStruct>::operator==(VectorClass<SubzoneConnectionStruct> const &) const
template bool VectorClass<SubzoneConnectionStruct>::operator==(VectorClass<SubzoneConnectionStruct> const &) const;
// Not the template's body: like DynamicVectorClass's (0x589190, mapzones.cpp)
// it builds every element of the block as {0, 0} first, the caller's buffer
// included, so a caller's elements past the kept ones are zeroed.
// gamemd 0x40B180 VectorClass<SubzoneConnectionStruct>::SetCapacity(int, SubzoneConnectionStruct *)
template<>
bool VectorClass<SubzoneConnectionStruct>::SetCapacity(int capacity, SubzoneConnectionStruct * items)
{
	if (capacity == 0) {
		Clear(); // through the vtable (slot 3)
		return true;
	}
	IsInitialized = false; // +0x0C
	SubzoneConnectionStruct * block = items;
	if (items == nullptr) {
		block = static_cast<SubzoneConnectionStruct *>(
			::operator new(static_cast<std::size_t>(capacity) * sizeof(SubzoneConnectionStruct), std::nothrow));
	}
	if (block != nullptr) {
		// New block or the caller's: every element is built.
		for (int i = 0; i < capacity; ++i) {
			new (&block[i]) SubzoneConnectionStruct{};
		}
	}
	IsInitialized = true;
	if (block == nullptr) {
		return false;
	}
	if (Items != nullptr) { // +0x04
		// The items that fit the new block (min of old and new capacity),
		// all eight bytes of each.
		int const kept = (capacity < Capacity) ? capacity : Capacity; // +0x08
		for (int i = 0; i < kept; ++i) {
			block[i] = Items[i];
		}
		if (IsAllocated) { // +0x0D
			::operator delete(Items);
			Items = nullptr;
		}
	}
	Items = block;
	Capacity = capacity;
	IsAllocated = (items == nullptr);
	return true;
}
// gamemd 0x40B2A0 VectorClass<SubzoneConnectionStruct>::FindItemIndex(SubzoneConnectionStruct const &) const
template int VectorClass<SubzoneConnectionStruct>::FindItemIndex(SubzoneConnectionStruct const &) const;
// gamemd 0x40B2E0 VectorClass<SubzoneConnectionStruct>::GetItemIndex(SubzoneConnectionStruct const *) const
template int VectorClass<SubzoneConnectionStruct>::GetItemIndex(SubzoneConnectionStruct const *) const;
// gamemd 0x40B120 VectorClass<SubzoneConnectionStruct>::GetItem(int) const
template SubzoneConnectionStruct VectorClass<SubzoneConnectionStruct>::GetItem(int) const;

// gamemd 0x565AA0 MapClass::AllocateCells()
void MapClass::AllocateCells()
{
	// The vector's constructor run over it again: no storage, nothing
	// owned. (What it held before is not freed.)
	Cells.Items = nullptr;        // +0x13C
	Cells.Capacity = 0;           // +0x140
	Cells.IsInitialized = true;   // +0x144
	Cells.IsAllocated = false;    // +0x145
	Cells.SetCapacity(MaxNumCells, nullptr); // slot 2; +0x154
	// The entries are cleared without looking at whether the block was
	// had; a failed allocation leaves nothing to clear here.
	if (Cells.Items != nullptr) {
		for (int i = 0; i < MaxNumCells; ++i) {
			Cells.Items[i] = nullptr;
		}
	}
}

#include "cell/cellclass.h"
#include "game/game.h"

// gamemd 0x565B00 MapClass::DestructCells() (?)
void MapClass::DestructCells()
{
	for (int i = 0; i < Cells.Capacity; ++i) { // +0x140
		CellClass * const cell = Cells.Items[i]; // +0x13C
		if (cell != nullptr) {
			cell->BridgeOwnerCell = nullptr; // +0x2C
			cell->unknown_30 = nullptr;      // +0x30
		}
	}
	for (int i = 0; i < Cells.Capacity; ++i) {
		CellClass * const cell = Cells.Items[i];
		if (cell != nullptr) {
			delete cell; // slot 8 (+0x20), flag 1
			Cells.Items[i] = nullptr;
		}
	}
	(void)Game::AlwaysFalse(); // 0x544FF0
	if (Cells.Capacity < 0x40000) {
		Cells.SetCapacity(0x40000, nullptr); // slot 2
		for (int i = 0; i < Cells.Capacity; ++i) {
			Cells.Items[i] = nullptr;
		}
	}
}

#include <new>

// gamemd 0x565BC0 MapClass::InitCells() (?)
void MapClass::InitCells()
{
	unknown_134 = 0; // +0x134
	for (int i = 0; i < 0x40000; ++i) {
		if (i < Cells.Capacity && Cells.Items[i] != nullptr) { // +0x140, +0x13C
			Reconstruct_Cell(Cells.Items[i]); // 0x47BBF0 over the live cell
		}
	}
}

void MapClass::Reconstruct_Cell(CellClass * cell)
{
	unsigned const altFlags = cell->AltFlags & ~0x1Fu;
	unsigned const flags = cell->Flags & 0xFF800000u;
	unsigned const occupation = cell->OccupationFlags & ~0xFFu;
	unsigned const altOccupation = cell->AltOccupationFlags & ~0xFFu;
	new (cell) CellClass();
	cell->AltFlags |= altFlags;
	cell->Flags |= flags;
	cell->OccupationFlags |= occupation;
	cell->AltOccupationFlags |= altOccupation;
}

// gamemd 0x578AC0 MapClass::CountRedraw() (?)
void MapClass::CountRedraw()
{
	++Redraws; // +0x1158
}

// gamemd 0x5866C0 MapClass::FogUnrevealedCells() (?)
void MapClass::FogUnrevealedCells()
{
	CellIteratorReset(); // 0x578350, inlined
	for (CellClass * cell = CellIteratorNext(); cell != nullptr; cell = CellIteratorNext()) { // 0x578290
		if ((cell->Flags & static_cast<unsigned>(CellFlag::EdgeRevealed)) == 0) { // +0x140
			cell->FogCell(); // 0x486A70
		}
	}
}

#include "aircraft/aircrafttrackerclass.h"
#include "anim/animclass.h"
#include "cell/cellclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "particle/particlesystemclass.h"
#include "runtime/gamenew.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"
#include "voxelanim/voxelanimclass.h"

// What an explosion found in its reach: the object and how far from the
// blast it is, in leptons (the executable's DamageGroup, 8 bytes).
struct DamageGroup
{
	ObjectClass * Target; // +0x00
	int Distance;         // +0x04
};

namespace {

// 0x89E864: the bridge height the start-up code works out with
// ComputedLevelHeight (four levels, rounded).
int & ComputedBridgeHeight = InitialValues::g_89e864;

// The zero coordinates at 0x89E830.
CoordStruct const NoOffset{0, 0, 0};

} // namespace

// gamemd 0x489280 MapClass::DamageArea(CoordStruct const &, int, TechnoClass *, WarheadTypeClass *, bool, HouseClass *)
// (From the disassembly throughout: the pseudocode loses the x87 work, the
// stack flags and most of the control flow.)
DamageAreaResult MapClass::DamageArea(CoordStruct const & coords, int damage, TechnoClass * source,
	WarheadTypeClass * warhead, bool affectsTiberium, HouseClass * sourceHouse)
{
	// A local DynamicVectorClass<DamageGroup *> (vtable 0x7E5170, growing
	// by 10), its AddItem in line.
	DynamicVectorClass<DamageGroup *> groups;
	// LIBRARY Gamma11 AllowZeroDamage= (Ares 2.0).
	if ((Library::Points ? damage == 0 && !Library::Gamma11::Allow_Zero_Damage(warhead) : damage == 0)
		|| (ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::Inert)) != 0 // 0xA8B230, bit 0x20
		|| warhead == nullptr) {
		return DamageAreaResult::Missed;
	}
	if constexpr (Library::Points) {
		// LIBRARY Beta4 EMEffect= (NPatch Extended): an EMP in place of
		// the damage.
		if (Library::Beta4::Emp_Blast(coords, damage, source, warhead, sourceHouse)) {
			return DamageAreaResult::Missed;
		}
	}
	RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
	// The reach in leptons: CellSpread x 256, truncated.
	int const spread = FPU::Ftol(FPU::Chop_Multiply(warhead->CellSpread, 256.0)); // +0x124; 0x7E2224
	bool const crush = warhead == rules->CrushWarhead; // +0xFAC
	// Leptons to cells, divided toward zero, as shorts.
	CellStruct const cell{static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8)};
	CellClass * const centre = Instance.GetCellAt(cell); // the Map object 0x87F7E8
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 (Ares 0.2): any weapon may collapse a
		// destroyable cliff.
		Library::Gamma2::Collapse_Cliff(centre, damage);
		// LIBRARY Delta4 (Phobos 0.4): Phobos' warhead effects on a damage
		// area no projectile's detonation brought.
		Library::Delta4::Area_Effects(warhead, coords, source, sourceHouse);
	}
	bool nullified = false;
	bool anyHit = false;
	// A blast of at most half a cell on something iron-curtained is
	// swallowed whole (see below).
	bool const pinpoint = !(warhead->CellSpread > 0.5f); // 0x7E5168

	// A helper for the in-line AddItem. Quirk kept: a group the vector
	// could not take is leaked.
	auto const add = [&groups](ObjectClass * target, int distance) {
		DamageGroup * const group = new DamageGroup{target, distance}; // operator new(8)
		if (!groups.AddItem(group)) {
			if constexpr (Fixes::Enabled) {
				// FIX MapDamageGroupLeak: the executable leaks a group the
				// vector could not take; this frees it.
				delete group;
			}
		}
	};

	// An explosion above the ground reaches aircraft: everything the
	// tracker lists within CellSpread cells of the cell.
	CoordStruct const cellCentre{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
	// LIBRARY Gamma7 DamageAirThreshold=, DamageAirConsiderBridges= (Ares 0.B).
	// LIBRARY Beta4 IsFlatExplosion= and the 3D blast (NPatch Extended);
	// AirDamageSettings= (NPSE 2.0).
	if (Library::Points
		? Library::Beta4::Damages_Air(warhead, coords.Z - Instance.GetZPos(cellCentre),
			Library::Gamma7::Damages_Air(warhead, coords.Z - Instance.GetZPos(cellCentre),
				(centre->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0
					&& coords.Z > Instance.GetZPos(coords) + ComputedBridgeHeight / 2,
				ComputedBridgeHeight))
		: Instance.GetZPos(cellCentre) < coords.Z) {
		AircraftTrackerClass::Instance.FillCurrentVector(centre, FPU::Ftol(warhead->CellSpread)); // 0x887888
		for (TechnoClass * flyer = AircraftTrackerClass::Instance.Get(); flyer != nullptr;
			flyer = AircraftTrackerClass::Instance.Get()) {
			if (!flyer->IsAlive || !flyer->IsOnMap || flyer->Health <= 0) { // +0x90, +0x74, +0x6C
				continue;
			}
			if constexpr (Library::Points) {
				// LIBRARY Delta4 (Phobos 0.4): DamageSelf= in the air too.
				if (Library::Delta4::Spares_Flying_Self(flyer, source, warhead, crush)) {
					continue;
				}
			}
			// LIBRARY Beta4 (NPatch Extended): the 3D blast's height counted
			// three times.
			int const distance = Math::Length(Vector3D<int>(coords.X - flyer->Location.X, coords.Y - flyer->Location.Y,
				Library::Points ? Library::Delta6::Spread_Height(warhead, Library::Beta4::Blast_Height(coords.Z - flyer->Location.Z))
								: coords.Z - flyer->Location.Z)); // +0x9C; 0x41C380
			if (distance > spread) {
				continue;
			}
			if (pinpoint && distance < 0x55 && flyer->IsIronCurtained() && flyer->ForceShielded == 0) { // slot 88; +0x1C4
				nullified = true;
			}
			// The distance is worked out a second time for the group.
			add(flyer, Math::Length(Vector3D<int>(coords.X - flyer->Location.X, coords.Y - flyer->Location.Y,
				Library::Points ? Library::Delta6::Spread_Height(warhead, Library::Beta4::Blast_Height(coords.Z - flyer->Location.Z))
								: coords.Z - flyer->Location.Z)));
		}
	}
	// LIBRARY Delta6 (Phobos 0.5's fix): something taking off or landing
	// low enough to stand in a cell is listed by the tracker and by its
	// cell, and so hit twice; the cells skip what the tracker listed.
	int const flown = Library::Points && Library::Delta6::In_Series() ? groups.Count : 0;
	auto const listed = [&groups, flown](ObjectClass const * object) {
		for (int k = 0; k < flown; ++k) {
			if (groups.Items[k]->Target == object) {
				return true;
			}
		}
		return false;
	};

	// On a bridge cell, a blast more than half a bridge height above the
	// ground strikes what is on the bridge.
	bool useAlt = false;
	if ((centre->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0 // +0x140, 0x100
		&& coords.Z > Instance.GetZPos(coords) + ComputedBridgeHeight / 2) {
		useAlt = true;
	}

	// The cells within CellSpread + 0.99 cells, truncated: overlays first,
	// then the objects standing there are listed with their distance.
	int ring = FPU::Ftol(FPU::Chop_Add(warhead->CellSpread, 0.99)); // 0x7E5160
	CellStruct const * offsets = Unsorted::CellSpreadTable; // 0xABD490
	int count = 0;
	bool wide = false;
	if constexpr (Library::Points) {
		// LIBRARY Alpha4 CellSpread (1.07): rings up to 100.
		wide = Library::Alpha4::Spread_Cells(ring, &count, &offsets);
		// LIBRARY Gamma6 CellSpread (Ares 0.6): a table of its own from
		// ring 11.
		if (!wide) {
			wide = Library::Gamma6::Spread_Cells(ring, &count, &offsets);
		}
	}
	if (!wide) {
		if constexpr (Fixes::Enabled) {
			// FIX MapDamageSpreadRing: the executable reads the ring's
			// count (0x7ED3D0) for any spread, past the table's twelve
			// rings (and so past the spread table, 0xABD490); this uses
			// the nearest ring.
			if (ring < 0) {
				ring = 0;
			} else if (ring > 11) {
				ring = 11;
			}
		}
		count = CellSpread::NumCells[ring]; // 0x7ED3D0
	}
	for (int i = 0; i < count; ++i) {
		CellStruct const at{static_cast<short>(offsets[i].X + cell.X), static_cast<short>(offsets[i].Y + cell.Y)};
		CellClass * const here = Instance.GetCellAt(at);
		if (here->OverlayTypeIndex != -1) { // +0x44
			OverlayTypeClass const * const overlay = OverlayTypeClass::Array.Items[here->OverlayTypeIndex]; // 0xA83D84
			// Ore that reacts: with affectsTiberium, a tenth of the
			// damage; an overlay that is Tiberium needs a Tiberium
			// warhead.
			if (overlay->ChainReaction && (!overlay->Tiberium || warhead->Tiberium) && affectsTiberium) { // +0x2B1, +0x2A9; +0x148
				if constexpr (Library::Points) {
					// LIBRARY Gamma5 ChainReaction= (Ares 0.5): Tiberian Sun's
					// reaction first.
					Library::Gamma5::Chain_Reaction(here);
				}
				here->ReduceTiberium(damage / 10);
			}
			if (overlay->Wall) { // +0x2A8
				if (warhead->WallAbsoluteDestroyer) { // +0x145
					here->DamageWall(-1);
				} else if (warhead->Wall || (warhead->Wood && overlay->Armor == 6)) { // +0x144, +0x147; +0x9C
					here->DamageWall(damage);
				}
			}
			if (here->OverlayTypeIndex == -1) {
				TechnoClass::BecomeUntargetable(here); // 0x70D4A0
			}
		}
		for (ObjectClass * object = useAlt ? here->AltObject : here->FirstObject; object != nullptr; // +0xE8, +0xE4
			object = object->NextObject) { // +0x30
			// The source itself only when its type has DamageSelf, or for
			// the crush warhead.
			// LIBRARY Delta3 AllowDamageOnSelf= (Phobos 0.3): the warhead's say.
			if (object == source && !source->GetTechnoType()->DamageSelf && !crush
				&& !(Library::Points && Library::Delta3::Damages_Self(warhead))) { // slot 33; +0xCA0
				continue;
			}
			if (!object->IsAlive) {
				continue;
			}
			if (listed(object)) { // LIBRARY Delta6
				continue;
			}
			// With HarvesterImmune the rules' harvester types are spared.
			if (object->WhatAmI() == AbstractType::Unit
				&& (ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::HarvesterImmune)) != 0) { // 0x800
				ObjectTypeClass const * const type = object->GetType(); // slot 34
				bool spared = false;
				for (int k = 0; k < rules->HarvesterUnit.Count; ++k) { // +0xB3C
					if (static_cast<ObjectTypeClass const *>(rules->HarvesterUnit.Items[k]) == type) {
						spared = true;
						break;
					}
				}
				if (spared) {
					continue;
				}
			}
			int distance;
			if (object->WhatAmI() == AbstractType::Building) {
				// A building is as far away as the cell of it that was
				// reached; in the blast's own cell it is at distance 0,
				// unless the blast is more than two levels above the
				// cell: then the distance less two levels.
				CoordStruct ground;
				here->GetCoords(&ground); // slot 18
				if (i != 0) {
					distance = FPU::Ftol(Math::sqrt(static_cast<double>(coords.X - ground.X) * (coords.X - ground.X)
						+ static_cast<double>(coords.Y - ground.Y) * (coords.Y - ground.Y)
						+ static_cast<double>(Library::Points ? Library::Delta6::Spread_Height(warhead, coords.Z - ground.Z) : coords.Z - ground.Z)
							* (Library::Points ? Library::Delta6::Spread_Height(warhead, coords.Z - ground.Z) : coords.Z - ground.Z)));
				} else if (coords.Z - ground.Z > ComputedLevelHeight * 2 // 0x89E870
					&& !(Library::Points && Library::Delta6::Spread_Flat(warhead))) { // LIBRARY Delta6 CellSpread.Cylinder=
					here->GetCoords(&ground); // asked again
					distance = FPU::Ftol(Math::sqrt(static_cast<double>(coords.X - ground.X) * (coords.X - ground.X)
						+ static_cast<double>(coords.Y - ground.Y) * (coords.Y - ground.Y)
						+ static_cast<double>(coords.Z - ground.Z) * (coords.Z - ground.Z)))
						- ComputedLevelHeight * 2;
				} else {
					distance = 0;
				}
			} else {
				CoordStruct where;
				object->GetTargetCoords(&where); // slot 41
				distance = FPU::Ftol(Math::sqrt(static_cast<double>(coords.X - where.X) * (coords.X - where.X)
					+ static_cast<double>(coords.Y - where.Y) * (coords.Y - where.Y)
					+ static_cast<double>(Library::Points ? Library::Delta6::Spread_Height(warhead, coords.Z - where.Z) : coords.Z - where.Z)
						* (Library::Points ? Library::Delta6::Spread_Height(warhead, coords.Z - where.Z) : coords.Z - where.Z)));
			}
			if (pinpoint && i == 0 && (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0 // +0x14, bit 0
				&& object->IsIronCurtained() && static_cast<TechnoClass const *>(object)->ForceShielded == 0
				&& distance < 0x55) {
				nullified = true;
			}
			add(object, distance);
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): the other level of the cell too,
			// what is on the ground for a blast on a bridge and what is on
			// a bridge for one on the ground, each at its own distance and
			// taken as the listed level is (the source, HarvesterImmune, a
			// building's distance, the iron curtain).
			if (Library::Delta4::Both_Levels()) {
				for (ObjectClass * object = useAlt ? here->FirstObject : here->AltObject; object != nullptr;
					object = object->NextObject) {
					// The source itself only when its type has DamageSelf, or for
					// the crush warhead.
					// LIBRARY Delta3 AllowDamageOnSelf= (Phobos 0.3): the warhead's say.
					if (object == source && !source->GetTechnoType()->DamageSelf && !crush
						&& !(Library::Points && Library::Delta3::Damages_Self(warhead))) { // slot 33; +0xCA0
						continue;
					}
					if (!object->IsAlive) {
						continue;
					}
					if (listed(object)) { // LIBRARY Delta6
						continue;
					}
					// With HarvesterImmune the rules' harvester types are spared.
					if (object->WhatAmI() == AbstractType::Unit
						&& (ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::HarvesterImmune)) != 0) { // 0x800
						ObjectTypeClass const * const type = object->GetType(); // slot 34
						bool spared = false;
						for (int k = 0; k < rules->HarvesterUnit.Count; ++k) { // +0xB3C
							if (static_cast<ObjectTypeClass const *>(rules->HarvesterUnit.Items[k]) == type) {
								spared = true;
								break;
							}
						}
						if (spared) {
							continue;
						}
					}
					int distance;
					if (object->WhatAmI() == AbstractType::Building) {
						// A building is as far away as the cell of it that was
						// reached; in the blast's own cell it is at distance 0,
						// unless the blast is more than two levels above the
						// cell: then the distance less two levels.
						CoordStruct ground;
						here->GetCoords(&ground); // slot 18
						if (i != 0) {
							distance = FPU::Ftol(Math::sqrt(static_cast<double>(coords.X - ground.X) * (coords.X - ground.X)
								+ static_cast<double>(coords.Y - ground.Y) * (coords.Y - ground.Y)
								+ static_cast<double>(Library::Points ? Library::Delta6::Spread_Height(warhead, coords.Z - ground.Z) : coords.Z - ground.Z)
							* (Library::Points ? Library::Delta6::Spread_Height(warhead, coords.Z - ground.Z) : coords.Z - ground.Z)));
						} else if (coords.Z - ground.Z > ComputedLevelHeight * 2 // 0x89E870
					&& !(Library::Points && Library::Delta6::Spread_Flat(warhead))) { // LIBRARY Delta6 CellSpread.Cylinder=
							here->GetCoords(&ground); // asked again
							distance = FPU::Ftol(Math::sqrt(static_cast<double>(coords.X - ground.X) * (coords.X - ground.X)
								+ static_cast<double>(coords.Y - ground.Y) * (coords.Y - ground.Y)
								+ static_cast<double>(coords.Z - ground.Z) * (coords.Z - ground.Z)))
								- ComputedLevelHeight * 2;
						} else {
							distance = 0;
						}
					} else {
						CoordStruct where;
						object->GetTargetCoords(&where); // slot 41
						distance = FPU::Ftol(Math::sqrt(static_cast<double>(coords.X - where.X) * (coords.X - where.X)
							+ static_cast<double>(coords.Y - where.Y) * (coords.Y - where.Y)
							+ static_cast<double>(Library::Points ? Library::Delta6::Spread_Height(warhead, coords.Z - where.Z) : coords.Z - where.Z)
						* (Library::Points ? Library::Delta6::Spread_Height(warhead, coords.Z - where.Z) : coords.Z - where.Z)));
					}
					if (pinpoint && i == 0 && (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0 // +0x14, bit 0
						&& object->IsIronCurtained() && static_cast<TechnoClass const *>(object)->ForceShielded == 0
						&& distance < 0x55) {
						nullified = true;
					}
					add(object, distance);
				}
			}
		}
	}

	if constexpr (Library::Points) {
		// LIBRARY Gamma6 CellSpread.MaxAffect= (Ares 0.6): an object is hit
		// at most so many times; its nearest hits are kept (the earlier of
		// two as near).
		int const most = Library::Gamma6::Max_Affect(warhead);
		for (int i = groups.Count - 1; most >= 0 && i >= 0; --i) {
			DamageGroup * const group = groups.Items[i];
			int nearer = 0;
			for (int j = 0; j < groups.Count; ++j) {
				DamageGroup const * const other = groups.Items[j];
				if (j != i && other->Target == group->Target
					&& (other->Distance < group->Distance || (other->Distance == group->Distance && j < i))) {
					++nearer;
				}
			}
			if (nearer >= most) {
				delete group;
				groups.RemoveItem(i);
			}
		}
	}
	// The damage. A nullified blast reaches only the iron-curtained.
	for (int i = 0; i < groups.Count; ++i) {
		ObjectClass * const target = groups.Items[i]->Target;
		int distance = groups.Items[i]->Distance;
		if (!target->IsAlive) {
			continue;
		}
		if (target->WhatAmI() == AbstractType::Building
			&& static_cast<BuildingClass const *>(target)->Type->InvisibleInGame) { // +0x520; +0x1701
			continue;
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta6 AffectsAir=, AffectsGround=, AffectsInvokerOnly= (Phobos 0.5).
			if (Library::Delta6::Spread_Spares(warhead, target) || Library::Delta6::Invoker_Spares(warhead, source, target)) {
				continue;
			}
		}
		if (nullified && ((target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0
			|| !target->IsIronCurtained())) {
			continue;
		}
		// An aircraft in the air counts as half as far away.
		if (target->WhatAmI() == AbstractType::Aircraft && target->IsInAir()) { // slot 21
			distance /= 2;
		}
		if (target->Health > 0 && target->IsOnMap && !target->InLimbo && distance <= spread) { // +0x81
			int amount = damage;
			target->ReceiveDamage(&amount, distance, warhead, source, false, false, sourceHouse); // slot 91
			anyHit = true;
		}
	}
	for (int i = 0; i < groups.Count; ++i) {
		delete groups.Items[i];
	}
	groups.Clear();
	if (nullified) {
		return DamageAreaResult::Nullified;
	}

	// A Rocker warhead rocks every techno within three cells: damage / 100,
	// at most 4, and only above 0.3.
	// LIBRARY Delta4 Rocker.AmplitudeOverride=, .AmplitudeMultiplier= (Phobos 0.4).
	double power = FPU::Chop_Multiply(Library::Points ? Library::Delta4::Rocker_Amount(warhead, damage)
		: static_cast<double>(damage), 0.01); // 0x7E3808
	if (!(power < 4.0)) { // 0x7E3CC8
		power = 4.0;
	}
	if (warhead->Rocker && power > 0.3) { // +0x14E; 0x7E5138
		float const force = FPU::Chop_To_Float(power);
		for (int x = cell.X - 3; x <= cell.X + 3; ++x) {
			for (int y = cell.Y - 3; y <= cell.Y + 3; ++y) {
				CellClass const * const there = Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
				for (ObjectClass * object = useAlt ? there->AltObject : there->FirstObject; object != nullptr;
					object = object->NextObject) {
					TechnoClass * const techno = AbstractClass::AsTechno(object); // 0x40DD70
					if (techno == nullptr) {
						continue;
					}
					if (static_cast<short>(x) == cell.X && static_cast<short>(y) == cell.Y && source != nullptr) {
						// In the blast's own cell, with a source: rocked
						// from a point ten leptons toward the source.
						float const dx = FPU::Chop_To_Float(source->Location.X - techno->Location.X);
						float const dy = FPU::Chop_To_Float(source->Location.Y - techno->Location.Y);
						float const dz = FPU::Chop_To_Float(source->Location.Z - techno->Location.Z);
						double const length = Math::sqrt(FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(dx, dx),
							FPU::Chop_Multiply(dy, dy)), FPU::Chop_Multiply(dz, dz)));
						float nx = dx;
						float ny = dy;
						float nz = dz;
						if (length < 0.0 || length > 0.0) { // not zero (0x7E2800), and not unordered
							nx = FPU::Chop_To_Float(FPU::Chop_Divide(dx, length));
							ny = FPU::Chop_To_Float(FPU::Chop_Divide(dy, length));
							nz = FPU::Chop_To_Float(FPU::Chop_Divide(dz, length));
						}
						CoordStruct const from{
							techno->Location.X + FPU::Ftol(FPU::Chop_To_Float(FPU::Chop_Multiply(nx, 10.0))), // 0x7E37B8
							techno->Location.Y + FPU::Ftol(FPU::Chop_To_Float(FPU::Chop_Multiply(ny, 10.0))),
							techno->Location.Z + FPU::Ftol(FPU::Chop_To_Float(FPU::Chop_Multiply(nz, 10.0)))};
						techno->vt_entry_3D8(&from, force, false); // slot 246
					} else if (warhead->CellSpread > 0.0f) { // 0x7E1748
						techno->vt_entry_3D8(&coords, force, false);
					}
				}
			}
		}
	}

	// Bridges, with DestroyableBridges and a Wall warhead. A hit counts
	// for the ion cannon's warhead always, otherwise when a number drawn
	// from 1 to BridgeStrength is below the damage.
	// LIBRARY Gamma11 BridgeAbsoluteDestroyer= (Ares 2.0).
	bool const ion = Library::Points ? Library::Gamma11::Bridge_Absolute(warhead, warhead == rules->IonCannonWarhead)
									 : warhead == rules->IonCannonWarhead; // +0xFF0
	CellClass * const ground = Instance.GetCellAt(cell);
	// LIBRARY Beta6 [CombatDamage] DestroyableBridges= (NPSE 2.0).
	bool const flagged = (ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::DestroyableBridges)) != 0; // 0x8000
	if ((Library::Points ? Library::Beta4::Bridges_Destroyable(flagged) : flagged) && warhead->Wall) {
		auto const counts = [&]() {
			return ion || ScenarioClass::Instance->Random.RandomRanged(1, rules->BridgeStrength) < damage; // +0x218; +0x1740
		};
		int const middle1 = IsometricTileTypeClass::BridgeMiddle1; // 0xABAD30
		int const middle2 = IsometricTileTypeClass::BridgeMiddle2; // 0xAA1028
		auto const isMiddle = [&](int offset) {
			return offset == middle1 || offset == middle1 + 1 || offset == middle1 + 2 || offset == middle1 + 3
				|| offset == middle2 || offset == middle2 + 1 || offset == middle2 + 2 || offset == middle2 + 3;
		};
		// Under a bridge overlay the blast must be level with the bridge:
		// above two levels below it and not more than one above.
		auto const inReach = [&]() {
			if ((ground->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) == 0) {
				return true;
			}
			int const level = ground->Level; // +0x11B, signed
			return coords.Z <= (level + 1) * ComputedLevelHeight + ComputedBridgeHeight
				&& coords.Z > (level - 2) * ComputedLevelHeight + ComputedBridgeHeight;
		};
		// A high bridge takes the hit (MapClass::DamageBridgeAt); the ion
		// cannon tries up to three more times while nothing comes down.
		auto const strike = [&](int margin, int side) {
			bool hit = Instance.DamageBridgeAt(&cell); // 0x587180
			for (int tries = 3; !hit && ion && tries > 0; --tries) {
				hit = Instance.DamageBridgeAt(&cell);
			}
			if (hit) {
				TechnoClass::BecomeUntargetable(ground);
			}
			if constexpr (Fixes::Enabled) {
				// FIX MapDamageBridgeNoView: the executable redraws through
				// TacticalClass::Instance unchecked (a fault without a
				// view); this redraws nothing then.
				if (TacticalClass::Instance == nullptr) { // 0x887324
					return;
				}
			}
			Point2D screen{0, 0};
			TacticalClass::Instance->CoordsToClient(&coords, &screen); // 0x887324, unchecked
			TacticalClass::Instance->RegisterDirtyArea(RectangleStruct{screen.X - margin, screen.Y - margin, side, side}, false);
		};

		// The overlay's owner cell, for a cell under a bridge overlay.
		CellClass const * owner = nullptr;
		if ((ground->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) {
			if ((ground->Flags & static_cast<unsigned>(CellFlag::BridgeOwner)) != 0) { // 0x80
				owner = Instance.GetCellAt(ground->MapCoords); // +0x24
			} else {
				bool read = true;
				if constexpr (Fixes::Enabled) {
					// FIX MapDamageBridgeNoOwnerCell: the executable reads the
					// owner cell's coordinates through BridgeOwnerCell
					// unchecked (through null for a cell under a bridge
					// overlay that has none: a fault); this leaves no owner
					// cell then.
					read = ground->BridgeOwnerCell != nullptr;
				}
				if (read) {
					owner = Instance.GetCellAt(ground->BridgeOwnerCell->MapCoords); // +0x2C, unchecked
				}
			}
		}
		// A concrete high bridge: overlay 0x18 or 0x19 on the owner cell,
		// or a middle piece of the concrete set.
		if ((owner != nullptr && (owner->OverlayTypeIndex == 0x18 || owner->OverlayTypeIndex == 0x19))
			|| isMiddle(ground->IsoTileTypeIndex - IsometricTileTypeClass::BridgeSet + 1)) { // +0x38; 0xAA0E28
			if (inReach() && warhead->Wall && counts()) {
				strike(0x80, 0x100);
			}
		}
		// A wooden one: overlay 0xED or 0xEE, or a middle piece of the wood
		// set. (Both tests are made, one after the other.)
		if ((owner != nullptr && (owner->OverlayTypeIndex == 0xED || owner->OverlayTypeIndex == 0xEE))
			|| isMiddle(ground->IsoTileTypeIndex - IsometricTileTypeClass::WoodBridgeSet + 1)) { // 0xABAD1C
			if (inReach() && warhead->Wall && counts()) {
				strike(0x60, 0xC0);
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Alpha2 TrainBridgeSet (1.05): a rail one, a test of
			// its own after those two, struck as a concrete one.
			if (Library::Alpha2::Is_Rail_High_Bridge(owner, ground)) {
				if (inReach() && warhead->Wall && counts()) {
					strike(0x80, 0x100);
				}
			}
		}
		// The low bridges, by their overlay.
		if (ground->OverlayTypeIndex >= 0x4A && ground->OverlayTypeIndex <= 0x63 && counts()) {
			if (Instance.DamageWoodBridge(&cell)) { // 0x57BAA0
				TechnoClass::BecomeUntargetable(ground);
			}
		}
		if (ground->OverlayTypeIndex >= 0xCD && ground->OverlayTypeIndex <= 0xE6 && counts()) {
			if (Instance.DamageConcreteBridge(&cell)) { // 0x57CCF0
				TechnoClass::BecomeUntargetable(ground);
			}
		}
	}

	// An overlay that Explodes (a barrel) goes off: the overlay is gone,
	// the cell worked out afresh, the barrel's explosion made, and a blast
	// of AmmoCrateDamage with the C4 warhead follows from here. At most
	// one piece of debris flies (each type in turn has 15 chances in
	// 100), and in 25 cases of 100 the barrel's particles rise.
	// LIBRARY Gamma5 [General] OverlayExplodeThreshold= (Ares 0.5): only
	// above it in the series.
	if (ground->OverlayTypeIndex != -1 && OverlayTypeClass::Array.Items[ground->OverlayTypeIndex]->Explodes // +0x2B0
		&& (!Library::Points || Library::Gamma5::Overlay_Explodes(damage))) {
		ground->MarkForRedraw();
		ground->OverlayTypeIndex = -1;
		ground->RecalcAttributes(-1);
		Instance.ResetZones(ground->MapCoords);          // 0x56D460
		Instance.RecalculateSubZones(ground->MapCoords); // 0x584550
		TechnoClass::BecomeUntargetable(ground);
		GameNew<AnimClass>(rules->BarrelExplode, coords, 0, 1, 0x600u, 0, false); // +0x54; operator new(0x1C8) and 0x421EA0
		DamageArea(coords, rules->AmmoCrateDamage, nullptr, rules->C4Warhead, true, sourceHouse); // +0xC, +0xFA8
		Randomizer & random = ScenarioClass::Instance->Random; // +0x218
		for (int i = 0; i < rules->BarrelDebris.Count; ++i) { // +0x58
			if (random.RandomRanged(0, 99) < 15) {
				GameNew<VoxelAnimClass>(rules->BarrelDebris.Items[i], &coords, nullptr); // operator new(0x148) and 0x7493B0
				break;
			}
		}
		if (random.RandomRanged(0, 99) < 25) {
			ParticleSystemClass * const system = GameNew<ParticleSystemClass>(rules->BarrelParticle, coords, nullptr, nullptr,
				NoOffset, nullptr); // +0x74; operator new(0x100) and 0x62DC50
			// FIX BarrelParticleAllocFailed: the executable spawns through
			// a failed allocation of the barrel's particle system (a call
			// through null, 0x48A42C); this spawns nothing then.
			if (!Fixes::Enabled || system != nullptr) {
				system->SpawnParticle(&coords, &coords); // 0x62E380
			}
		}
	}

	// The warhead's own particle system.
	if (warhead->Particle != nullptr) { // +0x140
		ParticleSystemClass * const system = GameNew<ParticleSystemClass>(warhead->Particle, coords, nullptr, nullptr,
			NoOffset, sourceHouse); // operator new(0x100) and 0x62DC50
		// FIX WarheadParticleAllocFailed: the executable spawns through a
		// failed allocation of the warhead's particle system (a call
		// through null, 0x48A473); this spawns nothing then.
		if (!Fixes::Enabled || system != nullptr) {
			system->SpawnParticle(&coords, &coords); // 0x62E380
		}
	}
	return anyHit ? DamageAreaResult::Hit : DamageAreaResult::Missed;
}

#include "crate/crate.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"

// gamemd 0x567230 MapClass::SetVisibleRect(RectangleStruct const &) (?)
void MapClass::SetVisibleRect(RectangleStruct const & rect)
{
	RectangleStruct clipped;
	Drawing::Intersect(&clipped, rect, MapRect, nullptr, nullptr); // 0x421B60; +0xEC
	VisibleRect = clipped;                                         // +0xFC
	// At least two cells in from the map's west and north edges.
	if (VisibleRect.X <= 2) {
		VisibleRect.X = 2;
	}
	if (VisibleRect.Y <= 2) {
		VisibleRect.Y = 2;
	}
	int const widest = MapRect.Width - VisibleRect.X - 2; // +0xF4
	if (VisibleRect.Width >= widest) {
		VisibleRect.Width = widest;
	}
	int const tallest = MapRect.Height - VisibleRect.Y - 6; // +0xF8
	if (VisibleRect.Height >= tallest) {
		VisibleRect.Height = tallest;
	}
	Instance.RedrawSidebar(2); // 0x4F42F0 on the global map
	for (int i = 0; i < TechnoClass::Array.Count; ++i) { // 0xA8EC88, read anew each time
		TechnoClass * const techno = TechnoClass::Array.Items[i]; // 0xA8EC7C
		bool const was = techno->IsInPlayfield; // +0x3D5
		CellStruct cell;
		bool const now = IsWithinUsableArea(*techno->GetMapCoords(&cell), true); // slot 110; 0x578460
		techno->IsInPlayfield = now;
		if (was || !now) {
			continue;
		}
		if constexpr (Fixes::Enabled) {
			// FIX MapVisibleRectNullOwner: the executable asks the owner
			// unchecked (a fault for a techno without one; in the game every
			// techno has an owner); this takes such a techno as nobody's.
			if (techno->Owner == nullptr) { // +0x21C
				continue;
			}
		}
		if (!techno->Owner->IsControlledByCurrentPlayer()) { // +0x21C, unchecked; 0x50B6F0
			continue;
		}
		if (techno->WhatAmI() != AbstractType::Building && techno->IsAlive && !techno->InLimbo) { // +0x90, +0x81
			techno->See(0, 0); // slot 72
		}
	}
}

// gamemd 0x586FC0 MapClass::NearestTileCell(CellStruct *, CellStruct const *, CellStruct const *) const (?)
CellStruct * MapClass::NearestTileCell(CellStruct * result, CellStruct const & cell, CellStruct const & target) const
{
	CellStruct best{InitialValues::g_abd480, InitialValues::g_abd482}; // the zero cell at 0xABD480
	double bestDistance = 10000.0;
	// GetCellAt inlined, on the global map's array (0x87F924).
	CellClass const * where = nullptr;
	int const index = cell.Y * 0x200 + cell.X;
	if (index >= 0 && index < 0x40000) {
		where = Instance.Cells.Items[index];
	}
	if (where == nullptr) {
		InvalidCell.MapCoords = cell;
		where = &InvalidCell;
	}
	if (where->IsoTileTypeIndex < 0) { // +0x38
		*result = cell;
		return result;
	}
	IsometricTileTypeClass const * const tile = IsometricTileTypeClass::Array.Items[where->IsoTileTypeIndex];
	IsoTileFile const * const file = tile->GetTileFile(); // slot 39
	int const across = tile->CellsAcross; // +0x2E4
	int const down = tile->CellsDown;     // +0x2E8
	if constexpr (Fixes::Enabled) {
		// FIX MapNearestTileNoWidth: the executable divides the cell's
		// place by the tile's width unchecked (an integer divide fault for
		// a tile of no width); this answers the zero cell, as no cell
		// nearer.
		if (across == 0) {
			*result = best;
			return result;
		}
	}
	// The cell's place in its tile (the byte at +0x11A).
	int const place = static_cast<unsigned char>(where->SubTileIndex);
	short const originX = static_cast<short>(cell.X - static_cast<short>(place % across));
	short const originY = static_cast<short>(cell.Y - static_cast<short>(place / across));
	for (int row = 0; row < down; ++row) {
		for (int column = 0; column < across; ++column) {
			CellStruct const candidate{static_cast<short>(originX + column), static_cast<short>(originY + row)};
			// The width is read anew for the picture's index.
			if (file->Cell(tile->CellsAcross * row + column) == nullptr) {
				continue;
			}
			if (!IsWithinUsableArea(candidate, true)) { // 0x578460
				continue;
			}
			int const dx = candidate.X - target.X;
			int const dy = candidate.Y - target.Y;
			// Math::sqrt answers a float's precision, so the x87 compare
			// against the stored double is exact.
			double const distance = Math::sqrt(static_cast<double>(dy * dy + dx * dx)); // 0x4CAC40
			if (distance < bestDistance) {
				bestDistance = distance;
				best = candidate;
			}
		}
	}
	*result = best;
	return result;
}

// gamemd 0x56C020 MapClass::RemoveCrate(CellStruct *) (?)
bool MapClass::RemoveCrate(CellStruct const & cell)
{
	if (SessionClass::Instance.GameMode != 0) { // 0xA8B238
		for (int i = 0; i < 0x100; ++i) {
			CellStruct const & at = Crates[i].Location; // +0x164 + 0x10 * i
			if (at.X == InitialValues::g_abd480 && at.Y == InitialValues::g_abd482) { // nowhere
				continue;
			}
			if (cell.X == at.X && cell.Y == at.Y) {
				return Crates[i].Take(); // 0x4A1750
			}
		}
		// LIBRARY Gamma10 (Ares 1.0): a crate kept from a loaded game goes
		// as a campaign's.
		if (!(Library::Points ? Library::Gamma10::Keeps_Crates() : false)) {
			return false;
		}
	}
	// GetCellAt inlined, on this map's array (+0x13C).
	CellClass * where = nullptr;
	int const index = cell.Y * 0x200 + cell.X;
	if (index >= 0 && index < 0x40000) {
		where = Cells.Items[index];
	}
	if (where == nullptr) {
		InvalidCell.MapCoords = cell;
		where = &InvalidCell;
	}
	if (where->OverlayTypeIndex == -1 || !OverlayTypeClass::ArrayItems[where->OverlayTypeIndex]->Crate) { // +0x44; +0x2AA
		return false;
	}
	// The two rectangles, ShapeRect first, joined as Drawing::Union joins
	// them (inlined here).
	RectangleStruct shape;
	where->ShapeRect(&shape); // 0x47FDE0
	RectangleStruct containing;
	where->GetContainingRect(&containing); // 0x47FB90
	RectangleStruct both;
	Drawing::Union(&both, containing, shape);
	TacticalClass::Instance->RegisterDirtyArea(
		RectangleStruct{both.X, both.Y - DSurface::ViewBounds.Y, both.Width, both.Height}, false); // 0x6D2790; 0x886FA4
	where->OverlayTypeIndex = -1; // +0x44
	where->OverlayData = 0;       // +0x11E
	return true;
}

// gamemd 0x56C200 MapClass::Always_One() (?)
int MapClass::Always_One()
{
	return 1;
}

namespace {

// GetCellAt inlined on the global map's array (0x87F924), InvalidCell off
// it, as the overlay tests below do.
CellClass * GlobalCellAt(CellStruct const & cell)
{
	int const index = cell.Y * 0x200 + cell.X;
	if (index >= 0 && index < 0x40000 && MapClass::Instance.Cells.Items[index] != nullptr) {
		return MapClass::Instance.Cells.Items[index];
	}
	MapClass::InvalidCell.MapCoords = cell;
	return &MapClass::InvalidCell;
}

} // namespace

// gamemd 0x580B20 MapClass::IsOverlay74To101(CellStruct *) (?)
bool MapClass::IsOverlay74To101(CellStruct const & cell)
{
	int const overlay = GlobalCellAt(cell)->OverlayTypeIndex; // +0x44
	return overlay >= 0x4A && overlay <= 0x65;
}

// gamemd 0x580B70 MapClass::IsOverlay205To232(CellStruct *) (?)
bool MapClass::IsOverlay205To232(CellStruct const & cell)
{
	int const overlay = GlobalCellAt(cell)->OverlayTypeIndex; // +0x44
	return overlay >= 0xCD && overlay <= 0xE8;
}

#include "cell/cellclass.h"

// gamemd 0x586720 MapClass::CleanFogEverywhere() (?)
void MapClass::CleanFogEverywhere()
{
	CellIteratorReset(); // in line: +0x10C .. +0x118
	for (CellClass * cell = CellIteratorNext(); cell != nullptr; cell = CellIteratorNext()) { // 0x578290
		cell->CleanFog(); // 0x486BF0
	}
}

// gamemd 0x582D30 MapClass::LinkAllConnections(int) (?)
void MapClass::LinkAllConnections(int level)
{
	for (int i = 0; i < ZoneConnections.Count; ++i) { // +0x60, read anew each time
		ZoneConnectionClass const * const connection = &ZoneConnections.Items[i]; // +0x54
		if (connection->unknown_bool_08) {
			LinkSubzonesAcross(connection, level); // 0x582D70
		}
	}
}

// gamemd 0x588960 MapClass::Lower_Lowest_Level(int) (?)
void MapClass::Lower_Lowest_Level(int level)
{
	int const lowest = level <= LowestLevel ? level : LowestLevel; // +0x148
	LowestLevel = lowest < 1 ? 0 : lowest;
}

// gamemd 0x588990 MapClass::LowestCellLevel() (?)
int MapClass::LowestCellLevel()
{
	if (LowestLevel < 13) { // +0x148
		return LowestLevel;
	}
	int const count = Cells.Capacity; // +0x140, read once
	for (int i = 0; i < count; ++i) {
		CellClass const * const cell = Cells.Items[i]; // +0x13C
		if (cell == nullptr) {
			continue;
		}
		int level = cell->Level; // +0x11B, signed
		if (LowestLevel < level) {
			level = LowestLevel;
		}
		LowestLevel = level > 0 ? level : 0;
	}
	return LowestLevel;
}

// gamemd 0x5889F0 MapClass::SharedMovementZone(MovementZone, MovementZone) (?)
MovementZone MapClass::SharedMovementZone(MovementZone a, MovementZone b)
{
	// The two rows are read as given: the executable indexes the table by
	// the zones unchecked (both are always 0 to 12 from its caller).
	int const * const rowA = MovementAdjustArray[static_cast<int>(a)];
	int const * const rowB = MovementAdjustArray[static_cast<int>(b)];
	int best = 0;
	int bestZone = -1;
	for (int zone = 0; zone < 13; ++zone) {
		int const * const row = MovementAdjustArray[zone];
		bool fits = true;
		int shared = 0;
		for (int column = 0; column < 8; ++column) {
			int const value = row[column];
			if ((rowA[column] == 2 || rowB[column] == 2) && value == 1) {
				fits = false;
			}
			if (rowA[column] == value && rowB[column] == value && value == 1) {
				++shared;
			}
		}
		// Strictly more: the first zone of the best count wins.
		if (fits && shared > best) {
			best = shared;
			bestZone = zone;
		}
	}
	return static_cast<MovementZone>(bestZone);
}

// gamemd 0x586BF0 MapClass::MarkBridgeBodies() (?)
void MapClass::MarkBridgeBodies()
{
	int const count = ZoneConnections.Count; // +0x60, read once
	for (int i = count - 1; i >= 0; --i) {
		ZoneConnectionClass const & connection = ZoneConnections.Items[i]; // +0x54, re-read each time
		if (connection.Cell != nullptr || connection.unknown_bool_08) { // +0x0C, +0x08
			continue;
		}
		CellStruct const from = connection.FromMapCoords;
		CellStruct const to = connection.ToMapCoords;
		bool const alongY = from.X == to.X;
		int const direction = alongY ? (to.Y <= from.Y ? 0 : 4) : (to.X <= from.X ? 6 : 2);
		CellStruct const step = Unsorted::AdjacentCell[direction]; // 0x89F688
		CellStruct at = from + step; // 0x42D510
		for (int steps = 0;; ++steps) {
			if (at.X == to.X && at.Y == to.Y) {
				break;
			}
			if constexpr (Fixes::Enabled) {
				// FIX MapBridgeBodiesWalkBound: the executable walks until
				// it meets the far end, for ever when the ends do not line
				// up (a hang); this stops after 65536 steps.
				if (steps >= 0x10000) {
					break;
				}
			}
			if ((GlobalCellAt(at)->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) == 0) { // +0x140
				for (int k = -2; k < 2; ++k) {
					if (alongY) {
						CellClass * const cell = GlobalCellAt(CellStruct{static_cast<short>(at.X + k), at.Y});
						cell->Flags = (cell->Flags & ~static_cast<unsigned>(CellFlag::BridgeDir))
							| static_cast<unsigned>(CellFlag::BridgeBody);
					} else {
						// The byte at +0x141 gains 0x0C.
						GlobalCellAt(CellStruct{at.X, static_cast<short>(at.Y + k)})->Flags
							|= static_cast<unsigned>(CellFlag::BridgeBody) | static_cast<unsigned>(CellFlag::BridgeDir);
					}
				}
			}
			at = CellStruct{static_cast<short>(at.X + step.X), static_cast<short>(at.Y + step.Y)};
		}
	}
}

// Wave 26 (w26a08): helpers no caller in the executable reaches.

#include "object/objectclass.h"
#include "techno/technoclass.h"

// gamemd 0x56BC80 MapClass::ThreatPosedIndexToCell(CellStruct *, int) (?)
CellStruct * MapClass::ThreatPosedIndexToCell(CellStruct * result, int index)
{
	CellStruct cell;
	cell.X = static_cast<short>((index % 130) * 4 - 2);
	cell.Y = static_cast<short>((index / 130) * 4 - 2); // imul 0x7E07E07F, sar 6: the quotient toward zero
	*result = cell;
	return result;
}

// gamemd 0x56D3A0 MapClass::GetZoneArrayIndex(CellStruct const &) const (?)
unsigned short MapClass::GetZoneArrayIndex(CellStruct const & cell) const
{
	int index = (MapRect.Width + 1 + MapRect.Height) * cell.Y + cell.X; // +0xF8, +0xF4
	if (index < 0) {
		return LevelAndPassability[0].ZoneArrayIndex; // +0x68
	}
	if (index >= ValidMapCellCount) { // +0x6C
		index = ValidMapCellCount - 1;
	}
	return LevelAndPassability[index].ZoneArrayIndex;
}

// gamemd 0x56E890 MapClass::FindHouseZone(CellStruct const &, int *, int *) const (?)
bool MapClass::FindHouseZone(CellStruct const & cell, int * houseType, int * zone) const
{
	if (cell.X == 0 && cell.Y == 0) { // 0xABD480
		return false;
	}
	if (!CoordinatesLegal(cell)) { // in line (+0xF4, +0xF8)
		return false;
	}
	for (int i = 0; i < HouseClass::ArrayCount; ++i) { // 0xA80238, read each time round
		HouseClass * const house = HouseClass::ArrayItems[i]; // 0xA8022C
		if (house == nullptr || house->Defeated) { // +0x1F5
			continue;
		}
		CoordStruct center;
		CoordStruct const & where = *house->GetBaseCenterCoords(&center); // 0x50DF30
		if (where.X == 0 && where.Y == 0 && where.Z == 0) { // the zero coordinates, 0xABDC10
			continue;
		}
		int const found = house->Which_Zone(cell); // 0x4FFD90
		*zone = found;
		if (found != -1) {
			*houseType = house->Type->ArrayIndex; // +0x34, +0xB8
			return true;
		}
	}
	return false;
}

// gamemd 0x56C210 MapClass::NearestObject(CoordStruct const &) const (?)
ObjectClass * MapClass::NearestObject(CoordStruct const & coords) const
{
	// The neighbours (0xABD434 .. 0xABD457). Modelling: the executable
	// fills them on the first call (guard bit 0 of 0xABDC28) and registers
	// an exit routine (0x56C500) through atexit; constant here.
	static CellStruct const Around[9] = {
		{0, 0}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, 1}, {1, 1}, {1, -1}, {-1, -1},
	};
	// The cell under `coords`: each coordinate divided by 256 toward zero.
	int const x = (coords.X + ((coords.X >> 31) & 0xFF)) >> 8;
	int const y = (coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8;
	ObjectClass * best = nullptr;
	int bestDistance = 0;
	for (CellStruct const & step : Around) {
		CellStruct const position{static_cast<short>(step.X + static_cast<short>(x)),
			static_cast<short>(step.Y + static_cast<short>(y))};
		if (!CoordinatesLegal(position)) { // in line
			continue;
		}
		CellClass * const cell = GetCellAt(position); // in line: InvalidCell (its MapCoords set) when missing
		for (ObjectClass * object = cell->FirstObject; object != nullptr; object = object->NextObject) { // +0xE4, +0x30
			if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) { // +0x14
				TechnoClass const * const techno = static_cast<TechnoClass const *>(object);
				if (!techno->IsOwnedByCurrentPlayer && techno->CloakState == 2) { // +0x41A, +0x220
					continue;
				}
			}
			int distance;
			if (object->WhatAmI() == AbstractType::Building) { // slot 11: 6
				CoordStruct const middle{position.X * 256 + 128, position.Y * 256 + 128, 0};
				distance = Math::Length(coords - middle); // 0x437160, 0x41C380
				if (distance > 0xB5) {
					continue;
				}
			} else {
				CoordStruct place;
				CoordStruct const & at = *object->GetCoords(&place); // slot 18
				distance = Math::Length(Vector3D<int>(coords.X - at.X, coords.Y - at.Y, coords.Z - at.Z)); // 0x41C230, 0x41C380
			}
			if (distance >= 0 && (best == nullptr || distance < bestDistance)) {
				best = object;
				bestDistance = distance;
			}
		}
	}
	if (best != nullptr && bestDistance > 0xB5) {
		best = nullptr;
	}
	return best;
}
