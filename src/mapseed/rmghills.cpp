#include "mapseed/rmgcells.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "mapseed/mapseedclass.h"
#include "mapseed/mapseedrandom.h"
#include "object/objectclass.h"
#include "radar/radarclass.h"
#include "runtime/fpu.h"
#include "runtime/uppervectors.h"
#include "runtime/vectorclass.h"
#include "smudge/smudgetypeclass.h"
#include "tactical/tacticalclass.h"

#include <cstdlib>

// The random-map generator's hills (wave 20a): a random walk of heights
// over the grid, then the map's cell corners (a grid of corner heights, 15
// a level, the one the corner tools at 0x6B2A70 .. 0x6B4240 keep) raised or
// lowered towards them, the slopes worked out again from the corners.
// Ghidra FUN_ functions, named by behavior.

RMGCornerStruct * RMG::Corners = nullptr;               // 0xB0B6EC
int RMG::CornerRows = 0;                                // 0x8759A0
int RMG::CornerColumns = 0;                             // 0x8759A4
int RMG::CornerLeft = 0;                                // 0x8759A8
int RMG::CornerTop = 0;                                 // 0x8759AC
// gamemd 0x6B23B0 RMG::CornerUndo initializer (?)
// gamemd 0x6B23F0 RMG::CornerUndo exit routine (?)
DynamicVectorClass<UndoInfoStruct> RMG::CornerUndo;     // 0xB0B650 (static initializer 0x6B23B0)

namespace {

// The corner heights of each slope (0x83FF18: 19 pointers to four ints;
// slope 0's points at four zeros at 0xB0B6DC): the cell's top corner, then
// clockwise (right, bottom, left), 15 a level.
int const SlopeCorners[19][4] = {
	{0, 0, 0, 0}, {0, 15, 15, 0}, {0, 0, 15, 15}, {15, 0, 0, 15}, {15, 15, 0, 0},
	{0, 0, 15, 0}, {0, 0, 0, 15}, {15, 0, 0, 0}, {0, 15, 0, 0},
	{0, 15, 15, 15}, {15, 0, 15, 15}, {15, 15, 0, 15}, {15, 15, 15, 0},
	{0, 15, 30, 15}, {15, 0, 15, 30}, {30, 15, 0, 15}, {15, 30, 15, 0},
	{0, 15, 0, 15}, {15, 0, 15, 0},
};

RMGCornerStruct & CornerAt(int x, int y)
{
	return RMG::Corners[RMG::CornerColumns * y + x];
}

// The four corners of `cell` in SlopeCorners' order: (x, y), (x + 1, y),
// (x + 1, y + 1), (x, y + 1) of the corner grid.
void CellCorners(CellStruct const & cell, RMGCornerStruct * corners[4])
{
	int const x = cell.X - RMG::CornerLeft;
	int const y = cell.Y - RMG::CornerTop;
	corners[0] = &CornerAt(x, y);
	corners[1] = &CornerAt(x + 1, y);
	corners[2] = &CornerAt(x + 1, y + 1);
	corners[3] = &CornerAt(x, y + 1);
}

RMGCellDataStruct & Record(CellStruct const & cell)
{
	return RMG::Cells[cell.Y * AStarClass::MapCellDimension + cell.X]; // 0xABED10, 0x89C2DC
}

} // namespace

// gamemd 0x6B2430 RMG::RememberCorner(Point2D const &, int) (?)
void RMG::RememberCorner(Point2D const & corner, int height)
{
	// AddItem in line; its answer is not kept.
	CornerUndo.AddItem(UndoInfoStruct{corner.X, corner.Y, height}); // 0xB0B650
}

// gamemd 0x6B24A0 RMG::UndoCorners() (?)
void RMG::UndoCorners()
{
	// The list and the grid's width read again for each entry.
	for (int i = CornerUndo.Count - 1; i >= 0; --i) { // 0xB0B660
		UndoInfoStruct const & entry = CornerUndo.Items[i]; // 0xB0B654
		CornerAt(entry.unknown_00, entry.unknown_04).Height = entry.unknown_08;
	}
	CornerUndo.Clear(); // in line: Count 0, storage freed when its own, Capacity 0
}

// gamemd 0x6B2520 RMG::CanReshape(CellClass const *) (?)
bool RMG::CanReshape(CellClass const * cell)
{
	if (!IsInsideMap(cell->MapCoords) || cell->OverlayTypeIndex != -1 || cell->FirstObject != nullptr) { // in line; +0x44, +0xE4
		return false;
	}
	if (CellAt(cell->MapCoords)->unknown_bool_45) { // 0x58C2A0; +0x45
		return false;
	}
	int const tile = cell->IsoTileTypeIndex; // +0x38
	if (tile < IsometricTileTypeClass::Array.Count && tile != 0xFFFF) { // 0xA8ED38
		return IsometricTileTypeClass::Array.Items[tile]->Morphable; // 0xA8ED2C; +0x2E0
	}
	return true;
}

// gamemd 0x6B25C0 RMG::CanReshapeOccupied(CellClass const *) (?)
bool RMG::CanReshapeOccupied(CellClass const * cell)
{
	for (ObjectClass * object = cell->FirstObject; object != nullptr; object = object->NextObject) { // +0xE4, +0x30
		if (object->IsAlive) { // +0x90
			AbstractType const kind = object->WhatAmI(); // slot 11, asked twice
			if (kind != AbstractType::Infantry && object->WhatAmI() != AbstractType::Unit) {
				return false;
			}
		}
	}
	unsigned const bridge = 0x500; // BridgeHead, BridgeBody
	unsigned const bridgeDir = 0x800;
	if (cell->AltObject != nullptr || (cell->Flags & bridge) != 0) { // +0xE8, +0x140
		return false;
	}
	MapClass & map = MapClass::Instance; // 0x87F7E8
	CellStruct const north{static_cast<short>(cell->MapCoords.X + Unsorted::AdjacentCell[0].X),
		static_cast<short>(cell->MapCoords.Y + Unsorted::AdjacentCell[0].Y)}; // 0x89F688
	unsigned const northFlags = map.GetCellAt(north)->Flags; // 0x5657A0
	if ((northFlags & bridge) != 0 && (northFlags & bridgeDir) != 0) {
		return false;
	}
	CellStruct const west{static_cast<short>(cell->MapCoords.X + Unsorted::AdjacentCell[6].X),
		static_cast<short>(cell->MapCoords.Y + Unsorted::AdjacentCell[6].Y)}; // 0x89F6A0
	unsigned const westFlags = map.GetCellAt(west)->Flags;
	if ((westFlags & bridge) != 0 && (westFlags & bridgeDir) == 0) {
		return false;
	}
	if (cell->OverlayTypeIndex != -1 || !map.CoordinatesLegal(cell->MapCoords)) { // +0x44; 0x568300
		return false;
	}
	int const tile = cell->IsoTileTypeIndex; // +0x38
	if (tile < IsometricTileTypeClass::Array.Count && tile != 0xFFFF) { // 0xA8ED38
		return IsometricTileTypeClass::Array.Items[tile]->Morphable; // 0xA8ED2C; +0x2E0
	}
	return true;
}

// gamemd 0x6B2A70 RMG::BuildCorners() (?)
void RMG::BuildCorners()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	delete[] Corners;
	Corners = nullptr;
	int const count = (map.MapCoordBounds.Bottom + 1) * (map.MapCoordBounds.Right + 1); // +0x130, +0x12C
	// Height, Locked and Changed zeroed; +0x06 is left as operator new gave
	// it in the original (only a forced move reads it, and the generator
	// never forces one): zero here.
	Corners = new RMGCornerStruct[count]();
	CornerLeft = map.MapCoordBounds.Left; // +0x124
	CornerTop = map.MapCoordBounds.Top;   // +0x128
	CornerRows = map.MapCoordBounds.Bottom + 1;
	CornerColumns = map.MapCoordBounds.Right + 1;
	static CellStruct const Search[3] = {{0, -1}, {-1, -1}, {-1, 0}};
	for (int gy = 0; gy < CornerRows; ++gy) {
		for (int gx = 0; gx < CornerColumns; ++gx) {
			RMGCornerStruct & corner = CornerAt(gx, gy);
			corner.Locked = false;
			corner.Changed = false;
			CellStruct const at{static_cast<short>(gx + CornerLeft), static_cast<short>(gy + CornerTop)};
			// The first of the corner's cell and the ones north, north west
			// and west of it that is inside the generator's map gives the
			// height: its slope's top corner (quirk: [0] whichever cell it
			// is) and its level.
			CellStruct found = at;
			for (int tries = 0; !IsInsideMap(found) && tries <= 2; ++tries) {
				found = CellStruct{static_cast<short>(at.X + Search[tries].X), static_cast<short>(at.Y + Search[tries].Y)};
			}
			int height = 0;
			if (IsInsideMap(found)) {
				CellClass const * const cell = map.GetCellAt(found); // 0x5657A0
				height = SlopeCorners[cell->SlopeIndex][0] + cell->Level * 15; // +0x11C, +0x11B
				// Locked when a cell round the corner that is inside the
				// map may not be reshaped.
				CellStruct const around[3] = {
					{at.X, static_cast<short>(at.Y - 1)},
					{static_cast<short>(at.X - 1), static_cast<short>(at.Y - 1)},
					{static_cast<short>(at.X - 1), at.Y},
				};
				for (CellStruct const & near : around) {
					if (IsInsideMap(near) && !CanReshape(map.GetCellAt(near))) { // 0x6B2520 (the first two in line)
						corner.Locked = true;
					}
				}
				if (IsInsideMap(at) && !CanReshape(map.GetCellAt(at))) { // 0x5AC230
					corner.Locked = true;
				}
			} else {
				corner.Locked = true;
			}
			corner.Height = height;
		}
	}
}

// gamemd 0x6B2700 RMG::BuildCornersAround(bool, CellStruct) (?)
void RMG::BuildCornersAround(bool flag, CellStruct cell)
{
	(void)flag; // CL, handed on in DL to CanReshapeOccupied, which does not read it
	MapClass & map = MapClass::Instance; // 0x87F7E8
	LTRBStruct const & bounds = map.MapCoordBounds; // +0x124 .. +0x130
	delete[] Corners; // 0x7C8B3D
	Corners = nullptr;
	int const count = (bounds.Bottom + 1) * (bounds.Right + 1);
	// Height, Locked and Changed zeroed (0x7C8E17; a failed allocation
	// leaves no grid); +0x06 is left as operator new gave it in the
	// original: zero here.
	Corners = new RMGCornerStruct[count]();
	CornerRows = bounds.Bottom + 1;
	CornerTop = bounds.Top;
	CornerColumns = bounds.Right + 1;
	CornerLeft = bounds.Left;
	// The window, 16-bit: 14 corners round the cell, held to 0 and to the
	// map's Right - Left and Bottom - Top. Quirk kept: the cell's own
	// coordinates serve as grid indices.
	short const left = static_cast<short>(cell.X - 14);
	short const top = static_cast<short>(cell.Y - 14);
	short const right = static_cast<short>(cell.X + 14);
	short const bottom = static_cast<short>(cell.Y + 14);
	short const firstX = left < 0 ? 0 : left;
	short const firstY = top < 0 ? 0 : top;
	short const lastX = bounds.Right - bounds.Left >= right ? right : static_cast<short>(bounds.Right - bounds.Left);
	short const lastY = bounds.Bottom - bounds.Top >= bottom ? bottom : static_cast<short>(bounds.Bottom - bounds.Top);
	for (int y = firstY; y <= lastY; ++y) {
		for (int x = firstX; x <= lastX; ++x) {
			RMGCornerStruct & corner = CornerAt(x, y);
			corner.Locked = false;
			corner.Changed = false;
			corner.unknown_06 = false;
			int height = -1;
			CellStruct const at{static_cast<short>(CornerLeft + x), static_cast<short>(CornerTop + y)};
			if (bounds.Left <= at.X && at.X <= bounds.Left + bounds.Right && bounds.Top <= at.Y
				&& at.Y <= bounds.Top + bounds.Bottom) {
				// The cell asked for three times (0x5657A0): its slope's top
				// corner (quirk: [0] whichever slope) and its level.
				int const slope = map.GetCellAt(at)->SlopeIndex; // +0x11C
				height = SlopeCorners[slope][0] + map.GetCellAt(at)->Level * 15; // +0x11B
				CellStruct const north{at.X, static_cast<short>(at.Y - 1)};
				CellStruct const northWest{static_cast<short>(at.X - 1), static_cast<short>(at.Y - 1)};
				CellStruct const west{static_cast<short>(at.X - 1), at.Y};
				if (!CanReshapeOccupied(map.GetCellAt(at)) || !CanReshapeOccupied(map.GetCellAt(north)) // 0x6B25C0
					|| !CanReshapeOccupied(map.GetCellAt(northWest)) || !CanReshapeOccupied(map.GetCellAt(west))) {
					corner.Locked = true;
				}
				// The four corners of `cell`: those of the cell itself and
				// of the cells north, north west and west of them.
				if ((at.X == cell.X && at.Y == cell.Y) || (at.X == cell.X && at.Y - 1 == cell.Y)
					|| (at.X - 1 == cell.X && at.Y - 1 == cell.Y) || (at.X - 1 == cell.X && at.Y == cell.Y)) {
					corner.unknown_06 = true;
				}
			}
			corner.Height = height;
		}
	}
}

// gamemd 0x6B2F30 RMG::ApplyCornersAround(bool, CellStruct) (?)
bool RMG::ApplyCornersAround(bool flag, CellStruct cell)
{
	(void)flag; // CL, handed on in DL to CanReshapeOccupied, which does not read it
	MapClass & map = MapClass::Instance; // 0x87F7E8
	LTRBStruct const & bounds = map.MapCoordBounds; // +0x124 .. +0x130
	// BuildCornersAround's window, 16-bit: 14 corners round the cell, held
	// to 0 and to the map's Right - Left and Bottom - Top. Quirk kept: the
	// cell's own coordinates serve as grid indices.
	short const left = static_cast<short>(cell.X - 14);
	short const top = static_cast<short>(cell.Y - 14);
	short const right = static_cast<short>(cell.X + 14);
	short const bottom = static_cast<short>(cell.Y + 14);
	short const firstX = left < 0 ? 0 : left;
	short const firstY = top < 0 ? 0 : top;
	short const lastX = bounds.Right - bounds.Left >= right ? right : static_cast<short>(bounds.Right - bounds.Left);
	short const lastY = bounds.Bottom - bounds.Top >= bottom ? bottom : static_cast<short>(bounds.Bottom - bounds.Top);

	RectangleStruct dirty{0, 0, 0, 0}; // what the reshaped cells covered, in view pixels
	// The box round the cells told to the radar (16-bit, signed).
	short minX = 0x7FFF;
	short minY = 0x7FFF;
	short maxX = 0;
	short maxY = 0;
	// The objects of the cell in hand (0x4D0440 VectorClass(0, nullptr),
	// then the vtable 0x7E4F64, Count 0 and CapacityIncrement 10 in line;
	// destroyed in line at the end).
	DynamicVectorClass<ObjectClass *> objects;

	for (int y = firstY; y <= lastY; ++y) {
		for (int x = firstX; x <= lastX; ++x) {
			CellStruct const at{static_cast<short>(x + CornerLeft), static_cast<short>(y + CornerTop)};
			CellClass * const target = map.GetCellAt(at); // 0x5657A0
			if (!CanReshapeOccupied(target)) { // 0x6B25C0
				continue;
			}
			// The cell's corners in SlopeCorners' order: (x, y), (x + 1, y),
			// (x + 1, y + 1), (x, y + 1) of the grid (Corners read again for
			// each cell).
			RMGCornerStruct const * const corners[4] = {&CornerAt(x, y), &CornerAt(x + 1, y), &CornerAt(x + 1, y + 1),
				&CornerAt(x, y + 1)};
			if (!corners[0]->Changed && !corners[1]->Changed && !corners[2]->Changed && !corners[3]->Changed) { // +0x05
				continue;
			}
			int heights[4];
			int lowest = 1000;
			int highest = 0; // quirk kept: from 0, not from the first corner
			for (int i = 0; i < 4; ++i) {
				heights[i] = corners[i]->Height;
				if (heights[i] < lowest) {
					lowest = heights[i];
				}
				if (highest < heights[i]) {
					highest = heights[i];
				}
			}
			if (highest - lowest > 15) {
				continue;
			}

			// Its objects taken off the map while it changes (slot 73).
			objects.Clear(); // in line
			for (ObjectClass * object = target->FirstObject; object != nullptr; object = object->NextObject) { // +0xE4, +0x30
				objects.AddItem(object); // in line (SetCapacity through the vtable, slot 2)
			}
			for (int i = 0; i < objects.Count; ++i) {
				objects.Items[i]->Mark(MarkType::Up);
			}
			RectangleStruct before;
			target->GetTileRect(&before); // 0x47FF80

			// The lowest corner's level (signed division by 15); the fog's
			// objects go when the level changed.
			char const oldLevel = target->Level; // +0x11B
			target->Level = static_cast<char>(lowest / 15);
			map.Lower_Lowest_Level(target->Level); // 0x588960
			if (oldLevel != target->Level) {
				target->ClearFoggedObjects(); // 0x486C50
			}
			target->RecalcAttributes(-1); // 0x47D2B0

			// A smudge lying here goes, every cell of it.
			if (target->SmudgeTypeIndex != -1) { // +0x48
				SmudgeTypeClass const * const smudge = SmudgeTypeClass::Array.Items[target->SmudgeTypeIndex]; // 0xA8EC1C
				int const part = target->SmudgeData; // +0x11F, unsigned
				// The smudge's first cell (16-bit; signed division by the
				// width, Width +0x298 read once here).
				int const width = smudge->Width;
				CellStruct const origin{static_cast<short>(target->MapCoords.X - part % width),
					static_cast<short>(target->MapCoords.Y - part / width)};
				// Height (+0x29C) and Width read again on every pass.
				for (int row = 0; row < smudge->Height; ++row) {
					for (int column = 0; column < smudge->Width; ++column) {
						CellStruct const piece{static_cast<short>(origin.X + column), static_cast<short>(origin.Y + row)};
						map.GetCellAt(piece)->SmudgeTypeIndex = -1;
					}
				}
			}

			CellStruct queued = target->MapCoords; // +0x24
			RadarClass::Instance.QueueCell(&queued); // 0x6551C0 on 0x87F7E8; the copy read back below
			minX = queued.X < minX ? queued.X : minX;
			maxX = maxX < queued.X ? queued.X : maxX;
			minY = queued.Y < minY ? queued.Y : minY;
			maxY = maxY < queued.Y ? queued.Y : maxY;

			// The slope of its corners above the lowest: the clear tile when
			// flat, else the ramp tile; the cell worked out again and its
			// rectangle grown by the new one (Drawing::Union's arithmetic, in
			// line). No match: neither changes.
			for (int & height : heights) {
				height -= lowest;
			}
			RectangleStruct covered = before;
			for (int slope = 0; slope < 19; ++slope) { // the pointers 0x83FF18 .. 0x83FF64
				if (SlopeCorners[slope][0] == heights[0] && SlopeCorners[slope][1] == heights[1]
					&& SlopeCorners[slope][2] == heights[2] && SlopeCorners[slope][3] == heights[3]) {
					target->SlopeIndex = static_cast<unsigned char>(slope); // +0x11C
					target->IsoTileTypeIndex = slope == 0 ? IsometricTileTypeClass::ClearTile // 0xAA10B0
						: IsometricTileTypeClass::RampBase - 1 + slope; // 0xABC1D8; +0x38
					target->RecalcAttributes(-1);
					CellStruct again = target->MapCoords;
					RadarClass::Instance.QueueCell(&again);
					RectangleStruct after;
					target->GetTileRect(&after);
					Drawing::Union(&covered, before, after);
					minX = again.X < minX ? again.X : minX;
					maxX = maxX < again.X ? again.X : maxX;
					minY = again.Y < minY ? again.Y : minY;
					maxY = maxY < again.Y ? again.Y : maxY;
					break;
				}
			}
			Drawing::Union(&dirty, dirty, covered); // in line

			// Back on the map (slot 73), on the ground (slot 115).
			for (int i = 0; i < objects.Count; ++i) {
				objects.Items[i]->Mark(MarkType::Down);
				objects.Items[i]->SetHeight(0);
			}
		}
	}

	delete[] Corners; // operator delete 0x7C8B3D
	Corners = nullptr;
	// Quirk kept: Y is moved into the view (ViewBounds.Y), X is not.
	TacticalClass::Instance->RegisterDirtyArea(
		RectangleStruct{dirty.X, dirty.Y - DSurface::ViewBounds.Y, dirty.Width, dirty.Height}, false); // 0x6D2790; 0x887324, 0x886FA4

	// The cells one round the box (as ints, then 16-bit) get their
	// transitions again; one that changed has its old and new rectangles
	// redrawn.
	for (int y = minY - 1; y <= maxY + 1; ++y) {
		for (int x = minX - 1; x <= maxX + 1; ++x) {
			CellClass * const near = map.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
			RectangleStruct was;
			near->GetTileRect(&was);
			if (near->SetupLAT()) { // 0x47CA80
				RectangleStruct now;
				near->GetTileRect(&now);
				RectangleStruct both;
				Drawing::Union(&both, was, now); // in line
				RectangleStruct const shown{both.X - DSurface::ViewBounds.X, both.Y - DSurface::ViewBounds.Y, both.Width,
					both.Height}; // 0x886FA0, 0x886FA4
				if (shown.Width > 0 && shown.Height > 0) {
					TacticalClass::Instance->RegisterDirtyArea(shown, false);
				}
			}
		}
	}
	return true;
}

// gamemd 0x6B4100 RMG::CornerBase(CellClass const *) (?)
int RMG::CornerBase(CellClass const * cell)
{
	RMGCornerStruct * corners[4];
	CellCorners(cell->MapCoords, corners);
	int lowest = 1000;
	for (RMGCornerStruct const * corner : corners) {
		if (corner->Height < lowest) {
			lowest = corner->Height;
		}
	}
	// The original tests CanReshape's conditions in line.
	if (CanReshape(cell)) {
		return lowest / 15;
	}
	return cell->Level; // +0x11B
}

// gamemd 0x6B4240 RMG::CornerMask(CellClass const *, int) (?)
unsigned RMG::CornerMask(CellClass const * cell, int direction)
{
	RMGCornerStruct * corners[4];
	CellCorners(cell->MapCoords, corners);
	int lowest = 1000;
	int highest = -1;
	for (RMGCornerStruct const * corner : corners) {
		if (corner->Height < lowest) {
			lowest = corner->Height;
		}
		if (highest < corner->Height) {
			highest = corner->Height;
		}
	}
	// The unlocked corners to move: all on a flat cell, else the low ones
	// going up or the high ones going down.
	unsigned mask = 0;
	for (int i = 0; i < 4; ++i) {
		bool const pick = highest == lowest ? true : direction > 0 ? corners[i]->Height < highest : lowest < corners[i]->Height;
		if (pick && !corners[i]->Locked) {
			mask += 1u << i;
		}
	}
	return mask;
}

// gamemd 0x6B3A80 RMG::SpreadCorner(int, int, int, bool) (?)
bool RMG::SpreadCorner(int x, int y, int direction, bool force)
{
	int const base = CornerAt(x, y).Height;
	for (int dy = -1; dy <= 1; ++dy) {
		for (int dx = -1; dx <= 1; ++dx) {
			if (dx == 0 && dy == 0) {
				continue;
			}
			int const nx = x + dx;
			int const ny = y + dy;
			if (nx < 0 || ny < 0 || nx >= CornerColumns || ny >= CornerRows) {
				if (!force) {
					return false;
				}
				continue;
			}
			RMGCornerStruct & near = CornerAt(nx, ny);
			int const height = near.Height;
			if (near.Locked && !(force && near.unknown_06)) {
				if (std::abs(height - base) > 15) {
					return false;
				}
				continue;
			}
			if (std::abs(height - base) <= 15) {
				continue;
			}
			// A neighbour more than a level away on the side the move goes
			// is brought to a level from this corner (the old height kept
			// for Undo), and spreads in its turn.
			if (direction == 1 ? height < base : base < height) {
				RememberCorner(Point2D{nx, ny}, height); // inlined: 0x6B2430
				near.Height = direction == 1 ? base - 15 : base + 15;
				near.Changed = true;
			}
			if (!near.Locked && !SpreadCorner(nx, ny, direction, force) && !force) {
				return false;
			}
		}
	}
	return true;
}

// gamemd 0x6B3CD0 RMG::MoveCornersAround(CellStruct, unsigned, int, bool) (?)
bool RMG::MoveCornersAround(CellStruct cell, unsigned mask, int direction, bool force)
{
	CornerUndo.Clear(); // in line
	BuildCornersAround(force, cell); // 0x6B2700, `force` in CL
	// The mask's corner order (top, right, bottom, left) turned into the
	// grid's (row by row: top, right, left, bottom), as MoveCorners does.
	unsigned const rows = ((mask >> 1) & 4) | ((mask & 4) << 1) | (mask & 3);
	int const left = cell.X - CornerLeft;
	int const top = cell.Y - CornerTop;
	unsigned bit = 1;
	for (int y = top; y < top + 2; ++y) {
		for (int x = left; x < left + 2; ++x, bit <<= 1) {
			if ((bit & rows) == 0) {
				continue;
			}
			RMGCornerStruct & corner = CornerAt(x, y);
			// Unlike MoveCorners: a locked corner fails the move only
			// when not forced (a forced one is moved too), a failure
			// frees the grid without taking the move back, and nothing
			// is listed for Undo here.
			if (corner.Locked && !force) {
				delete[] Corners; // 0x7C8B3D
				Corners = nullptr;
				return false;
			}
			int const height = corner.Height + direction * 15;
			corner.Height = height;
			if (height < 0 || height > 180) {
				corner.Height = height - direction * 15; // out of range: back
			}
			corner.Changed = true;
			if (!SpreadCorner(x, y, direction, force) && !force) { // 0x6B3A80
				delete[] Corners;
				Corners = nullptr;
				return false;
			}
		}
	}
	return ApplyCornersAround(force, cell); // 0x6B2F30, `force` in CL
}

// gamemd 0x6B3E60 RMG::MoveCorners(CellStruct, unsigned, int, bool) (?)
bool RMG::MoveCorners(CellStruct cell, unsigned mask, int direction, bool force)
{
	CornerUndo.Clear(); // in line
	// The mask's corner order (top, right, bottom, left) turned into the
	// grid's (row by row: top, right, left, bottom).
	unsigned const rows = ((mask >> 1) & 4) | ((mask & 4) << 1) | (mask & 3);
	int const left = cell.X - CornerLeft;
	int const top = cell.Y - CornerTop;
	unsigned bit = 1;
	for (int y = top; y < top + 2; ++y) {
		for (int x = left; x < left + 2; ++x, bit <<= 1) {
			if ((bit & rows) == 0) {
				continue;
			}
			RMGCornerStruct & corner = CornerAt(x, y);
			if (corner.Locked) {
				if (!force) {
					UndoCorners(); // inlined: 0x6B24A0
					return false;
				}
				continue;
			}
			int const height = corner.Height + direction * 15;
			corner.Height = height;
			if (height < 0 || height > 180) {
				corner.Height = height - direction * 15; // out of range: back, not listed
			} else {
				RememberCorner(Point2D{x, y}, height - direction * 15); // inlined: 0x6B2430
			}
			corner.Changed = true;
			if (!SpreadCorner(x, y, direction, force) && !force) { // 0x6B3A80
				UndoCorners(); // inlined: 0x6B24A0
				return false;
			}
		}
	}
	return true;
}

// gamemd 0x6B3850 RMG::ApplyCorners() (?)
bool RMG::ApplyCorners()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		RMGCornerStruct * corners[4];
		CellCorners(cell->MapCoords, corners);
		if (!corners[0]->Changed && !corners[1]->Changed && !corners[2]->Changed && !corners[3]->Changed) { // +0x05
			continue;
		}
		int heights[4];
		int lowest = 1000;
		int highest = 0;
		for (int i = 0; i < 4; ++i) {
			heights[i] = corners[i]->Height;
			if (heights[i] < lowest) {
				lowest = heights[i];
			}
			if (highest < heights[i]) {
				highest = heights[i];
			}
		}
		// A cell whose corners lie within a level that may be reshaped
		// takes the lowest corner's level and the slope of its corners
		// (the clear tile when flat, else the ramp tile); no match, no
		// slope change.
		if (highest - lowest >= 16 || !CanReshape(cell)) { // in line
			continue;
		}
		cell->Level = static_cast<char>(lowest / 15); // +0x11B
		for (int & height : heights) {
			height -= lowest;
		}
		for (int slope = 0; slope < 19; ++slope) {
			if (SlopeCorners[slope][0] == heights[0] && SlopeCorners[slope][1] == heights[1]
				&& SlopeCorners[slope][2] == heights[2] && SlopeCorners[slope][3] == heights[3]) {
				cell->SlopeIndex = static_cast<unsigned char>(slope); // +0x11C
				cell->IsoTileTypeIndex = slope == 0 ? IsometricTileTypeClass::ClearTile // 0xAA10B0
					: IsometricTileTypeClass::RampBase - 1 + slope; // 0xABC1D8
				break;
			}
		}
	}
	delete[] Corners; // operator delete
	Corners = nullptr;
	return true;
}

// gamemd 0x5A33F0 MapSeedClass::MarkHillEdges() (?)
void MapSeedClass::MarkHillEdges()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		bool const shore = cell->Tile_Is_Shore(); // 0x4865B0
		if (!shore && !cell->Tile_Is_Cliff()) { // 0x4863D0
			continue;
		}
		// The first blank neighbour inside the generator's map is kept
		// out of the hills (+0x45); beside a shore its height is 0.5.
		for (int facing = 0; facing < 8; ++facing) {
			CellStruct const near = cell->MapCoords + Unsorted::AdjacentCell[facing & 7]; // 0x89F688
			if (!RMG::IsInsideMap(near) || !map.GetCellAt(near)->Tile_Is_Blank()) { // in line; 0x5657A0, 0x486380
				continue;
			}
			if (shore) {
				Record(near).unknown_08 = 0.5;
			}
			Record(near).unknown_bool_45 = true;
			break;
		}
	}
}

// gamemd 0x5A2F50 MapSeedClass::WalkHeights() (?)
void MapSeedClass::WalkHeights()
{
	double const rugged = static_cast<double>(Ruggedness); // +0x44
	double const step = FPU::Chop_Add(FPU::Chop_Multiply(rugged, 0.0001), 0.1); // 0x7EDAA8, 0x7E3860
	double const slope = FPU::Chop_Multiply(rugged, 0.0025); // 0x7EDAA0
	double const steep = FPU::Chop_Multiply(rugged, 0.005);  // 0x7E44E8
	if (slope < 0.025) { // 0x7ED7C8
		return;
	}
	int const count = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
	// Each record from its west (+0x08 height, +0x10 slope) and north
	// neighbours (averaged; the north west one for the rise), then a slope
	// and a height drawn round them (MapSeedGaussian, redrawn until inside
	// the bounds).
	for (int i = 0; i < count; ++i) {
		RMGCellDataStruct & record = RMG::Cells[i]; // 0xABED10
		if (record.Coords.X == 0 && record.Coords.Y == 0) {
			continue;
		}
		short const x = record.Coords.X;
		short const y = record.Coords.Y;
		CellStruct const northWest{static_cast<short>(x - 1), static_cast<short>(y - 1)};
		CellStruct const west{static_cast<short>(x - 1), y};
		CellStruct const north{x, static_cast<short>(y - 1)};
		record.unknown_10 = 0.0;
		double corner = 0.0;
		double rise = 0.0;
		if (RMG::IsInsideMap(northWest)) { // in line
			corner = Record(northWest).unknown_08;
		}
		if (RMG::IsInsideMap(west)) {
			RMGCellDataStruct const & from = Record(west);
			record.unknown_08 = FPU::Chop_Add(record.unknown_08, from.unknown_08);
			record.unknown_10 = from.unknown_10;
			rise = FPU::Chop_Subtract(from.unknown_08, corner);
		} else {
			record.unknown_10 = slope;
		}
		if (RMG::IsInsideMap(north)) {
			RMGCellDataStruct const & from = Record(north);
			record.unknown_08 = FPU::Chop_Add(from.unknown_08, record.unknown_08);
			record.unknown_10 = FPU::Chop_Add(from.unknown_10, record.unknown_10);
			rise = FPU::Chop_Add(FPU::Chop_Subtract(from.unknown_08, corner), rise);
		} else {
			record.unknown_10 = FPU::Chop_Add(slope, record.unknown_10);
		}
		double const height = FPU::Chop_Multiply(record.unknown_08, 0.5); // 0x7E1738
		record.unknown_08 = height;
		record.unknown_10 = FPU::Chop_Multiply(record.unknown_10, 0.5);
		if (rise > 0.0) { // 0x7E2800
			rise = step;
		} else if (rise < 0.0) {
			rise = -step;
		}
		if (record.unknown_bool_45) {
			record.unknown_08 = height > 0.0 ? height : 0.0;
			record.unknown_10 = 0.0025;
		}
		double low = -record.unknown_10;
		double high = FPU::Chop_Subtract(steep, record.unknown_10);
		double spread = 0.025;
		double middle = 0.0;
		if (-0.025 > high || 0.025 < low) {
			spread = FPU::Chop_Multiply(FPU::Chop_Subtract(high, low), 0.5);
			middle = FPU::Chop_Add(spread, low);
		}
		double draw;
		do {
			draw = FPU::Chop_Add(FPU::Chop_Multiply(MapSeedGaussian.Next(), spread), middle); // 0xABDFB8, 0x5980C0
		} while (draw < low || draw > high);
		double const newSlope = FPU::Chop_Add(draw, record.unknown_10);
		record.unknown_10 = newSlope;
		low = FPU::Chop_Subtract(-2.0, record.unknown_08); // 0x7EDA98
		high = FPU::Chop_Subtract(2.0, record.unknown_08); // 0x7E1708
		double const target = rise < low ? low : rise <= high ? rise : high;
		spread = newSlope;
		middle = target;
		if (FPU::Chop_Subtract(target, newSlope) > high || FPU::Chop_Add(newSlope, target) < low) {
			spread = FPU::Chop_Multiply(FPU::Chop_Subtract(high, low), 0.5);
			middle = FPU::Chop_Add(spread, low);
		}
		do {
			draw = FPU::Chop_Add(FPU::Chop_Multiply(MapSeedGaussian.Next(), spread), middle);
		} while (draw < low || draw > high);
		record.unknown_08 = FPU::Chop_Add(draw, record.unknown_08);
	}
	// The heights rounded half away from zero.
	for (int i = 0; i < count; ++i) {
		double & height = RMG::Cells[i].unknown_08;
		if (height < 0.0) {
			height = static_cast<double>(FPU::Ftol(FPU::Chop_Subtract(height, 0.5))); // 0x7C5F00
		} else if (height > 0.0) {
			height = static_cast<double>(FPU::Ftol(FPU::Chop_Add(height, 0.5)));
		}
	}
}

// gamemd 0x5A35F0 MapSeedClass::CreateHills() (?)
void MapSeedClass::CreateHills()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	MarkHillEdges(); // 0x5A33F0
	WalkHeights();   // 0x5A2F50
	RMG::BuildCorners(); // 0x6B2A70
	// Each record's cell moved, a level a step, towards its level plus the
	// walked height.
	int const count = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
	for (int i = 0; i < count; ++i) {
		RMGCellDataStruct const & record = RMG::Cells[i]; // 0xABED10
		if (record.Coords.X == 0 && record.Coords.Y == 0) {
			continue;
		}
		CellClass * const cell = map.GetCellAt(record.Coords); // 0x5657A0
		double const target = FPU::Chop_Add(static_cast<double>(cell->Level), record.unknown_08); // +0x11B
		int const base = RMG::CornerBase(cell); // 0x6B4100
		int const delta = FPU::Ftol(FPU::Chop_Subtract(target, static_cast<double>(base))); // 0x7C5F00
		int const direction = delta >= 0 ? 1 : -1;
		for (int steps = std::abs(delta); steps > 0; --steps) {
			unsigned const mask = RMG::CornerMask(cell, direction); // 0x6B4240
			RMG::MoveCorners(record.Coords, mask, direction, false); // 0x6B3E60
		}
	}
	RMG::ApplyCorners(); // 0x6B3850
	// Four ramp cells that make a dip (slopes 5 .. 8 round a square) or a
	// hump (11, 12, 9, 10) are flattened: no tile, no slope, the hump's a
	// level up.
	static CellStruct const Square[4] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
	static unsigned const Hump[4] = {11, 12, 9, 10};
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		char rise;
		bool all = true;
		if (cell->SlopeIndex == 5) { // +0x11C
			rise = 0;
			for (int k = 0; k < 4; ++k) {
				if (map.GetCellAt(cell->MapCoords + Square[k])->SlopeIndex != static_cast<unsigned>(k + 5)) {
					all = false;
				}
			}
		} else if (cell->SlopeIndex == 11) {
			rise = 1;
			for (int k = 0; k < 4; ++k) {
				if (map.GetCellAt(cell->MapCoords + Square[k])->SlopeIndex != Hump[k]) {
					all = false;
				}
			}
		} else {
			continue;
		}
		if (!all) {
			continue;
		}
		for (CellStruct const & offset : Square) {
			CellClass * const near = map.GetCellAt(cell->MapCoords + offset);
			near->IsoTileTypeIndex = 0xFFFF; // +0x38
			near->SubTileIndex = 0;          // +0x11A
			near->SlopeIndex = 0;            // +0x11C
			near->Level = static_cast<char>(near->Level + rise); // +0x11B
		}
	}
}
