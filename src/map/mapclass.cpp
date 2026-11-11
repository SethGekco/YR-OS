#include "map/mapclass.h"

#include "display/displayclass.h"
#include "game/fpscounter.h"
#include "game/gameoptionsclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/cellspread.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "session/sessionclass.h"
#include "spotlight/spotlightclass.h"
#include "tactical/tacticalclass.h"
#include "types/warheadtypeclass.h"

#include <new>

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

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "object/objectclass.h"
#include "types/objecttypeclass.h"

namespace
{
	// The lower range's members AddContentAt and RemoveContentAt use, each
	// reached only when its header declares it under YRpp's name (see the
	// MERGE note in mapclass.h); until then the step does nothing.

	// CellClass::AddContent(ObjectClass *, bool) 0x47E8A0.
	template <typename Cell>
	void Cell_AddContent(Cell * cell, ObjectClass * object, bool alt)
	{
		if constexpr (requires { cell->AddContent(object, alt); }) {
			cell->AddContent(object, alt);
		} else {
			(void)cell; (void)object; (void)alt;
		}
	}

	// CellClass::RecalcAttributes(int) 0x47D2B0.
	template <typename Cell>
	void Cell_RecalcAttributes(Cell * cell, int level)
	{
		if constexpr (requires { cell->RecalcAttributes(level); }) {
			cell->RecalcAttributes(level);
		} else {
			(void)cell; (void)level;
		}
	}

	// ++CellClass::OccupyHeightsCoveringMe (+0x100).
	template <typename Cell>
	void Cell_CoverOnceMore(Cell * cell)
	{
		if constexpr (requires { cell->OccupyHeightsCoveringMe; }) {
			++cell->OccupyHeightsCoveringMe;
		} else {
			(void)cell;
		}
	}

	// --CellClass::OccupyHeightsCoveringMe unless it is zero.
	template <typename Cell>
	void Cell_CoverOnceLess(Cell * cell)
	{
		if constexpr (requires { cell->OccupyHeightsCoveringMe; }) {
			if (cell->OccupyHeightsCoveringMe != 0) {
				--cell->OccupyHeightsCoveringMe;
			}
		} else {
			(void)cell;
		}
	}

	// BuildingTypeClass::CanHideThings (+0x1766).
	template <typename Type>
	bool Type_CanHideThings(Type const * type)
	{
		if constexpr (requires { type->CanHideThings; }) {
			return type->CanHideThings;
		} else {
			(void)type;
			return false;
		}
	}

	// BuildingTypeClass::OccupyHeight (+0xEF8).
	template <typename Type>
	int Type_OccupyHeight(Type const * type)
	{
		if constexpr (requires { type->OccupyHeight; }) {
			return type->OccupyHeight;
		} else {
			(void)type;
			return 0;
		}
	}

	// BuildingTypeClass::RemoveOccupy (+0x1624) and AddOccupy (+0x1664),
	// eight Point2D each; null while the header lacks them.
	template <typename Type>
	Point2D const * Type_RemoveOccupy(Type const * type)
	{
		if constexpr (requires { type->RemoveOccupy; }) {
			return type->RemoveOccupy;
		} else {
			(void)type;
			return nullptr;
		}
	}

	template <typename Type>
	Point2D const * Type_AddOccupy(Type const * type)
	{
		if constexpr (requires { type->AddOccupy; }) {
			return type->AddOccupy;
		} else {
			(void)type;
			return nullptr;
		}
	}

	// 0x48DEE0, a __fastcall helper of the lower range that is not
	// converted yet (MERGE: call it instead): copies a foundation list of
	// at most `count` cells up to and including its (0x7FFF, 0x7FFF)
	// terminator; a longer list is cut by writing the terminator over the
	// last cell copied.
	void CopyFoundation(CellStruct const * source, int count, CellStruct * destination)
	{
		if (source == nullptr || destination == nullptr) {
			return;
		}
		for (; count > 0; --count) {
			*destination = *source;
			if (destination->X == 0x7FFF && destination->Y == 0x7FFF) {
				return;
			}
			++destination;
			++source;
		}
		destination[-1] = CellStruct{0x7FFF, 0x7FFF};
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
	int const capacity = CellCapacity;
	if (!object->GetType()->AllowCellContent) {
		return;
	}
	if (object->InWhichLayer() != Layer::Ground) {
		return;
	}
	// The cell test made before every lookup below.
	auto const exists = [this, capacity](CellStruct position) {
		int const index = position.Y * 0x200 + position.X;
		return index >= 0 && index < capacity && CellItems[index] != nullptr;
	};

	// The first 32 cells of the foundation. (The original leaves the
	// buffer unset when the object hands back no list; here that is an
	// empty foundation.)
	CellStruct foundation[32];
	foundation[0] = CellStruct{0x7FFF, 0x7FFF};
	CopyFoundation(object->GetFoundationData(false), 32, foundation);

	for (CellStruct const * offset = foundation; offset->X != 0x7FFF || offset->Y != 0x7FFF; ++offset) {
		CellStruct const position{static_cast<short>(offset->X + cell->X), static_cast<short>(offset->Y + cell->Y)};
		if (!exists(position)) {
			continue;
		}
		Cell_AddContent(GetCellAt(position), object, object->OnBridge);
		// Looked up afresh (GetCellAt inlined both times).
		Cell_RecalcAttributes(GetCellAt(position), -1);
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
		if (counted != nullptr && (counted[i].X != 0xFFFF || counted[i].Y != 0xFFFF)) {
			CellStruct const position{
				static_cast<short>(cell->X + static_cast<short>(counted[i].X)),
				static_cast<short>(cell->Y + static_cast<short>(counted[i].Y))};
			if (exists(position)) {
				Cell_CoverOnceMore(GetCellAt(position));
			}
		}
		Point2D const * const uncounted = Type_AddOccupy(building->Type);
		if (uncounted != nullptr && (uncounted[i].X != 0xFFFF || uncounted[i].Y != 0xFFFF)) {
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
	int const capacity = CellCapacity;
	if (!object->GetType()->AllowCellContent) {
		return;
	}
	if (object->InWhichLayer() != Layer::Ground) {
		return;
	}
	auto const exists = [this, capacity](CellStruct position) {
		int const index = position.Y * 0x200 + position.X;
		return index >= 0 && index < capacity && CellItems[index] != nullptr;
	};

	// As in AddContentAt.
	CellStruct foundation[32];
	foundation[0] = CellStruct{0x7FFF, 0x7FFF};
	CopyFoundation(object->GetFoundationData(false), 32, foundation);

	for (CellStruct const * offset = foundation; offset->X != 0x7FFF || offset->Y != 0x7FFF; ++offset) {
		CellStruct const position{static_cast<short>(offset->X + cell->X), static_cast<short>(offset->Y + cell->Y)};
		if (!exists(position)) {
			continue;
		}
		GetCellAt(position)->RemoveContent(object, object->OnBridge);
		Cell_RecalcAttributes(GetCellAt(position), -1);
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
		if (counted != nullptr && (counted[i].X != 0xFFFF || counted[i].Y != 0xFFFF)) {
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
	if (damage == 0 || warhead == nullptr) {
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
		int const count = rules->SplashList.Count; // +0xBD0
		if (count == 0) {
			return nullptr;
		}
		int step = count * 35 - 1;
		if (damage < step) {
			step = damage;
		}
		// Signed division, toward zero: damage of -34 to -1 gives the
		// first splash. Deliberate change: damage of -35 or less indexes
		// before the list in the original (memory-unsafe); it gives null
		// here.
		int const index = step / 35;
		if (index < 0) {
			return nullptr;
		}
		return rules->SplashList.Items[index]; // +0xBC4
	}

	if (warhead == rules->LightningWarhead) { // +0x17B4
		return rules->WeatherConBoltExplosion; // +0x2F4
	}

	int const count = warhead->AnimList.Count; // +0x114
	if (count == 0) {
		return nullptr;
	}
	if (warhead->EMEffect) { // +0x154
		int const pick = ScenarioClass::Instance->Random.RandomRanged(0, count - 1); // +0x218
		return warhead->AnimList.Items[pick]; // +0x108
	}
	int step = count * 25 - 1;
	if (step > damage) {
		step = damage;
	}
	// As above: -24 to -1 gives the first entry; -25 or less reads before
	// the list in the original and gives null here (deliberate change).
	int const index = step / 25;
	if (index < 0) {
		return nullptr;
	}
	return warhead->AnimList.Items[index];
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
	if (radius > 10) {
		radius = 10;
	}

	int count = CellSpread::NumCells[radius];
	CellStruct const * offsets = Unsorted::CellSpreadTable;
	CellStruct const * steps = Unsorted::CellSpreadInwardStep;
	if (!RulesClass::Instance->RevealByHeight && outerRingsOnly && radius > 2) { // +0x17EE
		int const skip = CellSpread::NumCells[radius - 3];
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
		if (distance > radius) {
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
	if (radius > 11) {
		radius = 11;
	} else if (radius < 3) {
		radius = 3;
	}

	int count = CellSpread::NumCells[radius]; // 0x7ED3D0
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

	CellStruct const * offsets = Unsorted::CellSpreadTable; // 0xABD490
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

	float const lightSize = warhead != nullptr ? warhead->CombatLightSize : 0.0f; // +0x13C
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

	// The original ORs the flags into a null pointer when the allocation
	// fails; here nothing is made then.
	SpotlightClass * const spot = new (std::nothrow) SpotlightClass(coords, size);
	if (spot != nullptr) {
		spot->DisableFlags |= disableFlags; // +0x14
	}
}

// gamemd 0x5656D0 MapClass::IsCellMapped(CellStruct) const (?)
bool MapClass::IsCellMapped(CellStruct cell) const
{
	// GetCellAt inlined on this map's cells (+0x13C).
	return ((GetCellAt(cell)->AltFlags >> 3) & 1) != 0; // +0x12C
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

#include "runtime/pending.h"

// pending 0x489280 MapClass::DamageArea(CoordStruct const &, int, TechnoClass *, WarheadTypeClass *, bool, HouseClass *)
DamageAreaResult MapClass::DamageArea(CoordStruct const & coords, int damage, TechnoClass * source,
	WarheadTypeClass * warhead, bool affectsTiberium, HouseClass * sourceHouse)
{
	return Pending::Call<DamageAreaResult>(0x489280, &coords, damage, source, warhead, affectsTiberium, sourceHouse);
}
