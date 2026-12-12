// MapClass: damage to the high bridges (the tile kind).
//
// A high bridge is made of tiles of the theater's wood bridge set
// (IsometricTileTypeClass::WoodBridgeSet) or concrete bridge set
// (BridgeSet), and may carry bridge overlays on top (the cells with
// CellFlag::BridgeHead). As with the low bridges the executable has this
// code once per kind; the pairs were compared through their pseudocode
// (identical after renaming the set, the lay function and the helper of
// the other kind) and, where Ghidra structured the two differently,
// through the disassembly. Each family is one body here with one marked
// function per function of the executable.
//
// The tiles, counted from the set's first (S), come from the theater INI's
// [General] BridgeMiddle1 (M1, a bridge along X) and BridgeMiddle2 (M2,
// along Y): tile S + M - 1 is the whole middle piece, + 1 one damaged on
// the near side, + 2 on the far side, + 3 on both, + 4 the gap of a
// destroyed piece. The code compares "tile - S + 1" with M .. M + 3. The
// four heads are BridgeBottomRight / BridgeTopLeft (X) and BridgeBottomLeft
// / BridgeTopRight (Y), each in two variants.
//
// The overlay frames (CellClass::OverlayData of the bridge's owner cell):
// 0 .. 3 whole (X), 4 damaged near, 5 damaged far, 6 both, 7 broken near,
// 8 broken far; 9 .. 12 whole (Y), 13 damaged far, 14 damaged near, 15
// both, 16 broken far, 17 broken near.

#include "map/mapclass.h"

#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "overlay/overlayclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "radar/radarclass.h"
#include "runtime/fixes.h"
#include "tactical/tacticalclass.h"

namespace {

// One of the eight ways the piece next to a damaged one is treated: the
// kind of bridge, the way it runs, and the side the neighbour lies on.
struct BridgeEnd
{
	bool Concrete; // BridgeSet and CellClass::LayBridge, else WoodBridgeSet and LayWoodBridge
	bool AlongY;   // BridgeMiddle2 and the frames from 9, else BridgeMiddle1 and the frames to 8
	bool Far;      // the TopLeft (X) / TopRight (Y) side, else BottomRight / BottomLeft

	int Set() const { return Concrete ? IsometricTileTypeClass::BridgeSet : IsometricTileTypeClass::WoodBridgeSet; } // 0xAA0E28, 0xABAD1C
	int Middle() const { return AlongY ? IsometricTileTypeClass::BridgeMiddle2 : IsometricTileTypeClass::BridgeMiddle1; } // 0xAA1028, 0xABAD30
	bool IsHead(int offset) const
	{
		if (!AlongY) {
			return Far ? offset == IsometricTileTypeClass::BridgeTopLeft1 || offset == IsometricTileTypeClass::BridgeTopLeft2
				: offset == IsometricTileTypeClass::BridgeBottomRight1 || offset == IsometricTileTypeClass::BridgeBottomRight2;
		}
		return Far ? offset == IsometricTileTypeClass::BridgeTopRight1 || offset == IsometricTileTypeClass::BridgeTopRight2
			: offset == IsometricTileTypeClass::BridgeBottomLeft1 || offset == IsometricTileTypeClass::BridgeBottomLeft2;
	}
};

constexpr BridgeEnd WoodBottomRight{false, false, false};
constexpr BridgeEnd WoodTopLeft{false, false, true};
constexpr BridgeEnd WoodBottomLeft{false, true, false};
constexpr BridgeEnd WoodTopRight{false, true, true};
constexpr BridgeEnd ConcreteBottomRight{true, false, false};
constexpr BridgeEnd ConcreteTopLeft{true, false, true};
constexpr BridgeEnd ConcreteBottomLeft{true, true, false};
constexpr BridgeEnd ConcreteTopRight{true, true, true};

CellStruct Step(CellStruct const & cell, int facing)
{
	CellStruct const & step = Unsorted::AdjacentCell[facing & 7]; // 0x89F688
	return CellStruct{static_cast<short>(cell.X + step.X), static_cast<short>(cell.Y + step.Y)};
}

CellStruct Offset(CellStruct const & cell, int dx, int dy)
{
	return CellStruct{static_cast<short>(cell.X + dx), static_cast<short>(cell.Y + dy)};
}

// The eight small functions: the piece next to `cell` in `direction` shows
// damage on the side toward it. An owner cell's overlay frame steps from
// whole to "damaged on this side", or from "damaged on the other side" to
// "damaged on both". A head tile gets flag 0x2000; a middle piece that is
// whole, or damaged on the other side only, gets this side's damage too.
void WeakenBridgeEnd(MapClass * map, BridgeEnd const & end, CellStruct const * from, int direction)
{
	CellStruct coords = Step(*from, direction);
	CellClass * const cell = MapClass::Instance.GetCellAt(coords); // inlined on the global map
	if ((cell->Flags & static_cast<unsigned>(CellFlag::BridgeOwner)) != 0) { // +0x140, 0x80
		unsigned char const frame = cell->OverlayData; // +0x11E
		if (!end.AlongY) {
			// X: below 4 is whole.
			if (frame < 4) {
				cell->OverlayData = end.Far ? 5 : 4;
			} else if (frame == (end.Far ? 4 : 5)) {
				cell->OverlayData = 6;
			}
		} else if (frame > 8) {
			// Y: 9 to 12 is whole.
			if (frame < 0xD) {
				cell->OverlayData = end.Far ? 0xD : 0xE;
			} else if (frame == (end.Far ? 0xE : 0xD)) {
				cell->OverlayData = 0xF;
			}
		}
	}
	int set = end.Set();
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 TrainBridgeSet (1.05): a rail bridge in hand
		// takes its own set.
		set = Library::Alpha2::Work_Set(end.Concrete, set);
	}
	int const middle = end.Middle();
	int const offset = cell->IsoTileTypeIndex - set + 1; // +0x38
	if (end.IsHead(offset)) {
		map->SetTileFlag2000(&coords, true, false);
	} else if (!end.Far) {
		// Near side: whole -> damaged near; damaged far -> both.
		if (offset == middle) {
			map->ReplaceTile(&coords, middle + set, -1, -1, false);
		} else if (offset == middle + 2) {
			map->ReplaceTile(&coords, middle + 2 + set, -1, -1, false);
		}
	} else {
		// Far side: whole -> damaged far; damaged near -> both.
		if (offset == middle) {
			map->ReplaceTile(&coords, middle + 1 + set, -1, -1, false);
		} else if (offset == middle + 1) {
			map->ReplaceTile(&coords, middle + 2 + set, -1, -1, false);
		}
	}
}

// The eight larger functions: the piece next to `cell` in `direction`
// breaks on the side toward it. An owner cell's overlay frame steps to
// "broken on this side"; one already broken on the other side goes
// altogether: the break runs on to the next piece (the function calls
// itself with the neighbour), the span is laid down (CellClass::LayBridge
// or LayWoodBridge with direction 0 for X and 6 for Y, not intact), the
// overlay removed and the radar told. A head tile gets flag 0x2000. A
// middle piece that is whole, or damaged on the side away from this one,
// becomes damaged on both; one damaged on both is destroyed: the break
// runs on, the three cells across the bridge blow up
// (CellClass::BlowUpBridge) and the tile becomes the gap, four levels
// below the middle cell of the three.
// Quirk kept: a piece damaged only on this side (X near: + 1, far: + 2)
// is left as it is.
void BreakBridgeEnd(MapClass * map, BridgeEnd const & end, CellStruct const * from, int direction)
{
	CellStruct coords = Step(*from, direction);
	CellClass * const cell = MapClass::Instance.GetCellAt(coords); // inlined on the global map
	if ((cell->Flags & static_cast<unsigned>(CellFlag::BridgeOwner)) != 0) { // +0x140, 0x80
		unsigned char const frame = cell->OverlayData; // +0x11E
		bool gone = false;
		if (!end.AlongY) {
			if (frame <= 6) {
				cell->OverlayData = end.Far ? 8 : 7;
			} else if (frame == (end.Far ? 7 : 8)) {
				gone = true;
			}
		} else if (frame > 8) {
			if (frame < 0x10) {
				cell->OverlayData = end.Far ? 0x10 : 0x11;
			} else if (frame == (end.Far ? 0x11 : 0x10)) {
				gone = true;
			}
		}
		if (gone) {
			BreakBridgeEnd(map, end, &coords, direction);
			int const lay = end.AlongY ? 6 : 0;
			if (end.Concrete) {
				cell->LayBridge(lay, false); // 0x47E040
			} else {
				cell->LayWoodBridge(lay, false); // 0x47E470
			}
			cell->OverlayData = 0;
			cell->OverlayTypeIndex = -1; // +0x44
			RadarClass::Instance.QueueCell(&cell->MapCoords); // +0x24; the Map object 0x87F7E8
		}
	}
	int set = end.Set();
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 TrainBridgeSet (1.05): a rail bridge in hand
		// takes its own set.
		set = Library::Alpha2::Work_Set(end.Concrete, set);
	}
	int const middle = end.Middle();
	int const offset = cell->IsoTileTypeIndex - set + 1; // +0x38
	if (end.IsHead(offset)) {
		map->SetTileFlag2000(&coords, true, false);
		return;
	}
	if (offset == middle || offset == middle + (end.Far ? 1 : 2)) {
		map->ReplaceTile(&coords, middle + 2 + set, -1, -1, false);
		return;
	}
	if (offset != middle + 3) {
		return;
	}
	BreakBridgeEnd(map, end, &coords, direction);
	// The three cells across the bridge, and the cell whose level the gap
	// is measured from. Which row of the piece `cell` is decides: by the
	// tile cell's parity along X, by "below 5" along Y.
	CellStruct middleCell = coords;
	if (!end.AlongY) {
		if ((static_cast<unsigned char>(cell->SubTileIndex) & 1) != 0) { // +0x11A, the tile's cell number
			middleCell = Offset(coords, -1, 0);
		}
		MapClass::Instance.GetCellAt(middleCell)->BlowUpBridge();
		MapClass::Instance.GetCellAt(Offset(middleCell, 0, -1))->BlowUpBridge();
		MapClass::Instance.GetCellAt(Offset(middleCell, 0, 1))->BlowUpBridge();
	} else {
		if (static_cast<unsigned char>(cell->SubTileIndex) >= 5) {
			middleCell = Offset(coords, 0, -1);
		}
		MapClass::Instance.GetCellAt(Offset(middleCell, -1, 0))->BlowUpBridge();
		MapClass::Instance.GetCellAt(middleCell)->BlowUpBridge();
		MapClass::Instance.GetCellAt(Offset(middleCell, 1, 0))->BlowUpBridge();
	}
	int const level = MapClass::Instance.GetCellAt(middleCell)->Level; // +0x11B, signed
	map->ReplaceTile(&coords, middle + 3 + set, -1, level - 4, false);
}

} // namespace

// gamemd 0x56ED40 MapClass::WeakenWoodBridgeBottomRight(CellStruct const *, int) (?)
void MapClass::WeakenWoodBridgeBottomRight(CellStruct const * cell, int direction)
{
	WeakenBridgeEnd(this, WoodBottomRight, cell, direction);
}

// gamemd 0x56EE40 MapClass::WeakenWoodBridgeTopLeft(CellStruct const *, int) (?)
void MapClass::WeakenWoodBridgeTopLeft(CellStruct const * cell, int direction)
{
	WeakenBridgeEnd(this, WoodTopLeft, cell, direction);
}

// gamemd 0x56F690 MapClass::WeakenWoodBridgeBottomLeft(CellStruct const *, int) (?)
void MapClass::WeakenWoodBridgeBottomLeft(CellStruct const * cell, int direction)
{
	WeakenBridgeEnd(this, WoodBottomLeft, cell, direction);
}

// gamemd 0x56F7A0 MapClass::WeakenWoodBridgeTopRight(CellStruct const *, int) (?)
void MapClass::WeakenWoodBridgeTopRight(CellStruct const * cell, int direction)
{
	WeakenBridgeEnd(this, WoodTopRight, cell, direction);
}

// gamemd 0x572230 MapClass::WeakenBridgeBottomRight(CellStruct const *, int) (?)
void MapClass::WeakenBridgeBottomRight(CellStruct const * cell, int direction)
{
	WeakenBridgeEnd(this, ConcreteBottomRight, cell, direction);
}

// gamemd 0x572330 MapClass::WeakenBridgeTopLeft(CellStruct const *, int) (?)
void MapClass::WeakenBridgeTopLeft(CellStruct const * cell, int direction)
{
	WeakenBridgeEnd(this, ConcreteTopLeft, cell, direction);
}

// gamemd 0x572B80 MapClass::WeakenBridgeBottomLeft(CellStruct const *, int) (?)
void MapClass::WeakenBridgeBottomLeft(CellStruct const * cell, int direction)
{
	WeakenBridgeEnd(this, ConcreteBottomLeft, cell, direction);
}

// gamemd 0x572C90 MapClass::WeakenBridgeTopRight(CellStruct const *, int) (?)
void MapClass::WeakenBridgeTopRight(CellStruct const * cell, int direction)
{
	WeakenBridgeEnd(this, ConcreteTopRight, cell, direction);
}

// gamemd 0x56EF50 MapClass::BreakWoodBridgeBottomRight(CellStruct const *, int) (?)
void MapClass::BreakWoodBridgeBottomRight(CellStruct const * cell, int direction)
{
	BreakBridgeEnd(this, WoodBottomRight, cell, direction);
}

// gamemd 0x56F2F0 MapClass::BreakWoodBridgeTopLeft(CellStruct const *, int) (?)
void MapClass::BreakWoodBridgeTopLeft(CellStruct const * cell, int direction)
{
	BreakBridgeEnd(this, WoodTopLeft, cell, direction);
}

// gamemd 0x56F8B0 MapClass::BreakWoodBridgeBottomLeft(CellStruct const *, int) (?)
void MapClass::BreakWoodBridgeBottomLeft(CellStruct const * cell, int direction)
{
	BreakBridgeEnd(this, WoodBottomLeft, cell, direction);
}

// gamemd 0x56FC80 MapClass::BreakWoodBridgeTopRight(CellStruct const *, int) (?)
void MapClass::BreakWoodBridgeTopRight(CellStruct const * cell, int direction)
{
	BreakBridgeEnd(this, WoodTopRight, cell, direction);
}

// gamemd 0x572440 MapClass::BreakBridgeBottomRight(CellStruct const *, int) (?)
void MapClass::BreakBridgeBottomRight(CellStruct const * cell, int direction)
{
	BreakBridgeEnd(this, ConcreteBottomRight, cell, direction);
}

// gamemd 0x5727E0 MapClass::BreakBridgeTopLeft(CellStruct const *, int) (?)
void MapClass::BreakBridgeTopLeft(CellStruct const * cell, int direction)
{
	BreakBridgeEnd(this, ConcreteTopLeft, cell, direction);
}

// gamemd 0x572DA0 MapClass::BreakBridgeBottomLeft(CellStruct const *, int) (?)
void MapClass::BreakBridgeBottomLeft(CellStruct const * cell, int direction)
{
	BreakBridgeEnd(this, ConcreteBottomLeft, cell, direction);
}

// gamemd 0x573170 MapClass::BreakBridgeTopRight(CellStruct const *, int) (?)
void MapClass::BreakBridgeTopRight(CellStruct const * cell, int direction)
{
	BreakBridgeEnd(this, ConcreteTopRight, cell, direction);
}

namespace {

// The middle piece's cells across the bridge blow up and its tile becomes
// the gap: what the two damage functions do to a piece damaged on both
// sides. `at` is the piece's centre cell. Answers the cell the bookkeeping
// that follows is done from.
// (The second branch of each way cannot be reached from the damage
// functions, which only come here with the centre cell: tile cell 4 along
// X, 2 along Y. It is kept as written.)
CellStruct DestroyMiddlePiece(MapClass * map, bool alongY, int gapTile, CellClass * at)
{
	CellStruct const coords = at->MapCoords; // +0x24
	CellStruct base = coords;
	int level;
	if (!alongY) {
		if ((static_cast<unsigned char>(at->SubTileIndex) & 1) == 0) { // +0x11A
			MapClass::Instance.GetCellAt(Offset(coords, 0, -1))->BlowUpBridge();
			MapClass::Instance.GetCellAt(coords)->BlowUpBridge();
			MapClass::Instance.GetCellAt(Offset(coords, 0, 1))->BlowUpBridge();
			level = at->Level; // +0x11B
		} else {
			base = Offset(coords, -1, 0);
			MapClass::Instance.GetCellAt(Offset(coords, -1, -1))->BlowUpBridge();
			MapClass::Instance.GetCellAt(Offset(coords, -1, 0))->BlowUpBridge();
			MapClass::Instance.GetCellAt(Offset(coords, -1, 1))->BlowUpBridge();
			level = MapClass::Instance.GetCellAt(Offset(coords, -1, 0))->Level;
		}
	} else {
		if (static_cast<unsigned char>(at->SubTileIndex) < 5) {
			MapClass::Instance.GetCellAt(Offset(coords, -1, 0))->BlowUpBridge();
			MapClass::Instance.GetCellAt(coords)->BlowUpBridge();
			MapClass::Instance.GetCellAt(Offset(coords, 1, 0))->BlowUpBridge();
			level = at->Level;
		} else {
			base = Offset(coords, 0, -1);
			MapClass::Instance.GetCellAt(Offset(coords, -1, -1))->BlowUpBridge();
			MapClass::Instance.GetCellAt(Offset(coords, 0, -1))->BlowUpBridge();
			MapClass::Instance.GetCellAt(Offset(coords, 1, -1))->BlowUpBridge();
			level = MapClass::Instance.GetCellAt(Offset(coords, 0, -1))->Level;
		}
	}
	CellStruct position = at->MapCoords;
	map->ReplaceTile(&position, gapTile, -1, level - 4, false);
	return base;
}

// 0x570AE0 and 0x576200 (the same text but for the set and the lay
// function). See MapClass::CollapseWoodBridgeSpan.
bool CollapseSpan(MapClass * map, bool concrete, CellStruct const * cell, int direction, RectangleStruct * rect)
{
	int set = concrete ? IsometricTileTypeClass::BridgeSet : IsometricTileTypeClass::WoodBridgeSet;
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 TrainBridgeSet (1.05): a rail bridge in hand
		// takes its own set.
		set = Library::Alpha2::Work_Set(concrete, set);
	}
	CellClass * walk = MapClass::Instance.GetCellAt(*cell); // in line, the global map's
	CellStruct const first = Step(walk->MapCoords, direction);

	// To the centre cell of the next head or middle piece: at most 29
	// cells on.
	int count = 1;
	CellStruct end;
	for (;;) {
		end = Step(walk->MapCoords, direction);
		walk = MapClass::Instance.GetCellAt(end);
		int const offset = walk->IsoTileTypeIndex - set + 1; // +0x38
		unsigned char const tileCell = static_cast<unsigned char>(walk->SubTileIndex); // +0x11A
		bool found = false;
		if (direction == 2) {
			int const middle = IsometricTileTypeClass::BridgeMiddle1;
			found = tileCell == 4 && (offset == IsometricTileTypeClass::BridgeBottomRight1
				|| offset == IsometricTileTypeClass::BridgeBottomRight2
				|| offset == middle || offset == middle + 3 || offset == middle + 1 || offset == middle + 2);
		} else if (direction == 4) {
			int const middle = IsometricTileTypeClass::BridgeMiddle2;
			found = tileCell == 2 && (offset == IsometricTileTypeClass::BridgeBottomLeft1
				|| offset == IsometricTileTypeClass::BridgeBottomLeft2
				|| offset == middle || offset == middle + 3 || offset == middle + 1 || offset == middle + 2);
		}
		if (found) {
			break;
		}
		if (++count >= 0x1E) {
			return false;
		}
	}

	CellClass * cursor = MapClass::Instance.GetCellAt(*cell);
	if (rect != nullptr) {
		// The stretch on the screen, both ends at the first cell's level,
		// with a margin of 64 pixels, joined to `rect` (the rectangle
		// union in line, with its one-pixel overshoot).
		bool view = true; // TacticalClass::Instance (0x887324) used unchecked
		if constexpr (Fixes::Enabled) {
			// FIX HighBridgeNoView (noted at CollapseWoodBridgeSpan): the executable converts
			// through TacticalClass::Instance unchecked (a fault without a view); this leaves the
			// rectangle alone then.
			view = TacticalClass::Instance != nullptr;
		}
		if (view) {
			int const height = cursor->Level * MapClass::LevelHeight; // +0x11B; 0xABDE88
			CoordStruct here{cell->X * 256 + 128, cell->Y * 256 + 128, height};
			Point2D a{0, 0};
			TacticalClass::Instance->CoordsToClient(&here, &a);
			CoordStruct there{end.X * 256 + 128, end.Y * 256 + 128, height};
			Point2D b{0, 0};
			TacticalClass::Instance->CoordsToClient(&there, &b);
			int const dx = a.X - b.X;
			int const dy = a.Y - b.Y;
			RectangleStruct const stretch{(a.X < b.X ? a.X : b.X) - 0x40, (a.Y < b.Y ? a.Y : b.Y) - 0x40,
				(dx < 0 ? -dx : dx) + 0x80, (dy < 0 ? -dy : dy) + 0x80};
			RectangleStruct const before = *rect;
			Drawing::Union(rect, before, stretch);
		}
	}

	// Along the stretch: an owner cell that follows a cell without the
	// owner flag is remembered; the first cell without the flag that
	// follows an owner cell once one is remembered ends a span of overlay
	// that hangs free: the span is laid down from the cell before it, its
	// overlay removed, and the whole check run again.
	CellStruct remembered{-1, -1};
	bool previousFree = false;
	bool raised = false;
	for (int i = 0; i < count; ++i) {
		bool const owner = (cursor->Flags & static_cast<unsigned>(CellFlag::BridgeOwner)) != 0; // +0x140, 0x80
		if (owner && previousFree) {
			remembered = cursor->MapCoords;
		}
		if (!owner && !previousFree && (remembered.X != -1 || remembered.Y != -1)) {
			CellClass * const span = MapClass::Instance.GetCellAt(Step(cursor->MapCoords, direction - 4));
			int const lay = direction == 2 ? 0 : 6;
			if (concrete) {
				span->LayBridge(lay, false); // 0x47E040
			} else {
				span->LayWoodBridge(lay, false); // 0x47E470
			}
			span->OverlayData = 0;       // +0x11E
			span->OverlayTypeIndex = -1; // +0x44
			RadarClass::Instance.QueueCell(&span->MapCoords);
			CollapseSpan(map, concrete, cell, direction, rect);
			return true;
		}
		previousFree = !owner;
		// The bridge events of the stretch, once, at its first free cell.
		if (previousFree && !raised) {
			raised = true;
			map->RaiseBridgeEvents(first, end); // 0x575EE0
		}
		cursor = MapClass::Instance.GetCellAt(Step(cursor->MapCoords, direction));
	}
	return false;
}

// 0x571050 and 0x576770. See MapClass::CollapseWoodBridgeNear.
void CollapseNear(MapClass * map, bool concrete, CellStruct const * cell)
{
	int set = concrete ? IsometricTileTypeClass::BridgeSet : IsometricTileTypeClass::WoodBridgeSet;
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 TrainBridgeSet (1.05): a rail bridge in hand
		// takes its own set.
		set = Library::Alpha2::Work_Set(concrete, set);
	}
	// The first neighbour, from the north round, with a bridge overlay
	// (BridgeHead) or a laid-down bridge (BridgeBody); the last one tried
	// when there is none.
	CellClass * found = nullptr;
	for (int face = 0; face < 8; ++face) {
		found = MapClass::Instance.GetCellAt(Step(*cell, face));
		if ((found->Flags & 0x500u) != 0) { // +0x140
			break;
		}
	}
	unsigned const flags = found->Flags;
	if ((flags & 0x100u) == 0 && (flags & 0x400u) == 0) {
		return;
	}
	CellStruct start;
	if ((flags & 0x100u) != 0) {
		if ((flags & 0x80u) != 0) {
			start = found->MapCoords; // +0x24
		} else {
			if constexpr (Fixes::Enabled) {
				// FIX HighBridgeNoOwner (noted at CollapseWoodBridgeNear): the executable reads the
				// owner cell's coordinates through a null BridgeOwnerCell (a fault); this starts
				// nowhere then.
				if (found->BridgeOwnerCell == nullptr) { // +0x2C
					return;
				}
			}
			start = found->BridgeOwnerCell->MapCoords; // +0x2C, unchecked
		}
	} else {
		// A laid-down bridge: past its body (at most four cells), then two
		// cells back.
		int const face = (flags & 0x800u) != 0 ? 4 : 2;
		CellStruct at = found->MapCoords;
		int tries = 0;
		for (;;) {
			at = Step(at, face);
			if ((MapClass::Instance.GetCellAt(at)->Flags & 0x400u) == 0) {
				break;
			}
			if (++tries >= 4) {
				return;
			}
		}
		start = Step(Step(at, face - 4), face - 4);
	}

	// From there toward the north (or the west for a bridge with flag
	// 0x800) while on the map: the first head or middle piece met by its
	// cell before the centre has its stretch checked, and the walk ends.
	int const walkFace = (found->Flags & 0x800u) != 0 ? 6 : 0;
	RectangleStruct area{0, 0, 0, 0}; // the zero rectangle at 0xABD470
	CellStruct at = start;
	for (;;) {
		int const x = at.X;
		int const y = at.Y;
		if (!concrete) {
			// The wood function tests the map's coordinate bounds.
			LTRBStruct const & bounds = map->MapCoordBounds; // +0x124
			if (x < bounds.Left || x > bounds.Left + bounds.Right || y < bounds.Top || y > bounds.Top + bounds.Bottom) {
				return;
			}
		} else {
			// The concrete one the global map's playable diamond.
			int const width = MapClass::Instance.MapRect.Width;   // 0x87F8DC
			int const height = MapClass::Instance.MapRect.Height; // 0x87F8E0
			if (x + y <= width || x - y >= width || y - x >= width || x + y > width + height * 2) {
				return;
			}
		}
		int const index = y * 0x200 + x;
		// This map's own cell array, unchecked in the original.
		if (index >= 0 && index < map->Cells.Capacity && map->Cells.Items != nullptr && map->Cells.Items[index] != nullptr) { // +0x13C
			CellClass const * const here = MapClass::Instance.GetCellAt(at);
			int const offset = here->IsoTileTypeIndex - set + 1; // +0x38
			unsigned char const tileCell = static_cast<unsigned char>(here->SubTileIndex); // +0x11A
			int const middle1 = IsometricTileTypeClass::BridgeMiddle1;
			int const middle2 = IsometricTileTypeClass::BridgeMiddle2;
			int direction = -1;
			if ((offset == IsometricTileTypeClass::BridgeTopLeft1 || offset == IsometricTileTypeClass::BridgeTopLeft2)
				&& tileCell == 8) {
				direction = 2;
			} else if ((offset == middle1 || offset == middle1 + 3 || offset == middle1 + 1 || offset == middle1 + 2)
				&& tileCell == 5) {
				direction = 2;
			} else if ((offset == IsometricTileTypeClass::BridgeTopRight1 || offset == IsometricTileTypeClass::BridgeTopRight2)
				&& tileCell == 0xC) {
				direction = 4;
			} else if ((offset == middle2 || offset == middle2 + 3 || offset == middle2 + 2 || offset == middle2 + 1)
				&& tileCell == 7) {
				direction = 4;
			}
			if (direction != -1) {
				if (!CollapseSpan(map, concrete, &at, direction, &area)) {
					return;
				}
				if (area.X != 0 || area.Y != 0 || area.Width != 0 || area.Height != 0) {
					if constexpr (Fixes::Enabled) {
						if (TacticalClass::Instance == nullptr) { // FIX HighBridgeNoView
							return;
						}
					}
					TacticalClass::Instance->RegisterDirtyArea(area, false); // 0x887324, unchecked
				}
				return;
			}
		}
		at = Step(at, walkFace);
	}
}

// 0x571490 and 0x576BA0. See MapClass::DamageHighWoodBridge.
bool DamageHigh(MapClass * map, bool concrete, CellStruct const * cell)
{
	int set = concrete ? IsometricTileTypeClass::BridgeSet : IsometricTileTypeClass::WoodBridgeSet;
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 TrainBridgeSet (1.05): a rail bridge in hand
		// takes its own set.
		set = Library::Alpha2::Work_Set(concrete, set);
	}
	int const middle1 = IsometricTileTypeClass::BridgeMiddle1;
	int const middle2 = IsometricTileTypeClass::BridgeMiddle2;
	CellClass * at = MapClass::Instance.GetCellAt(*cell); // in line, the global map's
	int const offset = at->IsoTileTypeIndex - set + 1;    // +0x38
	bool const overlay = (at->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0; // +0x140, 0x100
	bool const alongX = offset == middle1 || offset == middle1 + 1 || offset == middle1 + 2 || offset == middle1 + 3;
	bool const alongY = offset == middle2 || offset == middle2 + 1 || offset == middle2 + 2 || offset == middle2 + 3;
	if (!overlay && !alongX && !alongY) {
		return false;
	}

	auto const weakBR = [&](CellStruct * c, int d) { concrete ? map->WeakenBridgeBottomRight(c, d) : map->WeakenWoodBridgeBottomRight(c, d); };
	auto const weakTL = [&](CellStruct * c, int d) { concrete ? map->WeakenBridgeTopLeft(c, d) : map->WeakenWoodBridgeTopLeft(c, d); };
	auto const weakBL = [&](CellStruct * c, int d) { concrete ? map->WeakenBridgeBottomLeft(c, d) : map->WeakenWoodBridgeBottomLeft(c, d); };
	auto const weakTR = [&](CellStruct * c, int d) { concrete ? map->WeakenBridgeTopRight(c, d) : map->WeakenWoodBridgeTopRight(c, d); };
	auto const breakBR = [&](CellStruct * c, int d) { concrete ? map->BreakBridgeBottomRight(c, d) : map->BreakWoodBridgeBottomRight(c, d); };
	auto const breakTL = [&](CellStruct * c, int d) { concrete ? map->BreakBridgeTopLeft(c, d) : map->BreakWoodBridgeTopLeft(c, d); };
	auto const breakBL = [&](CellStruct * c, int d) { concrete ? map->BreakBridgeBottomLeft(c, d) : map->BreakWoodBridgeBottomLeft(c, d); };
	auto const breakTR = [&](CellStruct * c, int d) { concrete ? map->BreakBridgeTopRight(c, d) : map->BreakWoodBridgeTopRight(c, d); };
	auto const collapseNear = [&](CellStruct const * c) { concrete ? map->CollapseBridgeNear(c) : map->CollapseWoodBridgeNear(c); };

	if (!overlay) {
		// A bare middle piece. From the cell hit to the piece's centre
		// cell (tile cell 4 along X, 2 along Y), a cell at a time. Quirk
		// kept: the walk goes on for ever when it never meets that cell
		// (FIX HighBridgeWalkBound gives up after one turn of the map's
		// width).
		unsigned char tileCell = static_cast<unsigned char>(at->SubTileIndex); // +0x11A
		CellStruct coords = at->MapCoords;                              // +0x24
		if (alongX) {
			if ((tileCell & 1) != 0) {
				return false;
			}
			for (int steps = 0; tileCell != 4; ++steps) {
				if constexpr (Fixes::Enabled) {
					// FIX HighBridgeWalkBound (noted at DamageHighWoodBridge): the executable walks
					// on for ever when the piece's centre cell never comes (a hang); this gives up
					// after 0x200 cells.
					if (steps >= 0x200) {
						return false;
					}
				}
				coords = Step(coords, tileCell >= 4 ? 0 : 4);
				tileCell = static_cast<unsigned char>(MapClass::Instance.GetCellAt(coords)->SubTileIndex);
			}
		} else {
			if (tileCell > 4) {
				return false;
			}
			for (int steps = 0; tileCell != 2; ++steps) {
				if constexpr (Fixes::Enabled) {
					if (steps >= 0x200) { // FIX HighBridgeWalkBound
						return false;
					}
				}
				coords = Step(coords, tileCell >= 2 ? 6 : 2);
				tileCell = static_cast<unsigned char>(MapClass::Instance.GetCellAt(coords)->SubTileIndex);
			}
		}
		at = MapClass::Instance.GetCellAt(coords);
		int const middle = alongX ? middle1 : middle2;

		if (offset == middle + 3) {
			// Damaged on both sides already: the piece goes.
			CellStruct base = DestroyMiddlePiece(map, !alongX, middle + 3 + set, at);
			CellStruct here = at->MapCoords;
			if (alongX) {
				breakBR(&here, 2);
				here = at->MapCoords;
				breakTL(&here, 6);
				CellStruct side = Step(at->MapCoords, 6);
				collapseNear(&side);
				side = Step(at->MapCoords, 2);
				collapseNear(&side);
			} else {
				breakBL(&here, 4);
				here = at->MapCoords;
				breakTR(&here, 0);
				CellStruct side = Step(at->MapCoords, 0);
				collapseNear(&side);
				side = Step(at->MapCoords, 4);
				collapseNear(&side);
			}
			if (map->DisconnectBridgeAt(&base)) {
				map->Update_Pathfinding_1();
			}
			// The ten cells around the gap are worked out afresh: two
			// columns of five along X, two rows of five along Y (a local
			// vector, growing by 10).
			DynamicVectorClass<CellStruct> changed;
			for (int outer = 0; outer < 2; ++outer) {
				for (int inner = -2; inner < 3; ++inner) {
					changed.AddItem(alongX ? Offset(base, outer, inner) : Offset(base, inner, outer));
				}
			}
			MapClass::Instance.Update_Pathfinding_2(changed); // the Map object 0x87F7E8
		}
		if (offset == middle || offset == middle + 1 || offset == middle + 2) {
			// The first hit: damaged on both sides at once, and the pieces
			// either side show it.
			CellStruct here = at->MapCoords;
			map->ReplaceTile(&here, middle + 2 + set, -1, -1, false);
			here = at->MapCoords;
			if (alongX) {
				weakBR(&here, 2);
				here = at->MapCoords;
				weakTL(&here, 6);
			} else {
				// Quirk kept: the wood function calls the concrete
				// bridge's two helpers here (0x572B80, 0x572C90), so the
				// neighbours of a wooden piece along Y are compared with
				// the concrete set.
				map->WeakenBridgeBottomLeft(&here, 4);
				here = at->MapCoords;
				map->WeakenBridgeTopRight(&here, 0);
			}
		}
		return false;
	}

	// A cell under a bridge overlay: the overlay's owner cell takes the
	// hit.
	CellClass * owner = at;
	if ((at->Flags & static_cast<unsigned>(CellFlag::BridgeOwner)) == 0) { // 0x80
		owner = at->BridgeOwnerCell; // +0x2C
		if constexpr (Fixes::Enabled) {
			if (owner == nullptr) { // FIX HighBridgeNoOwner (read through null)
				return false;
			}
		}
	}
	int const frame = owner->OverlayData;        // +0x11E
	int const nearFace = frame >= 9 ? 4 : 2;     // toward the near side
	int const farFace = (nearFace - 4) & 7;      // 6 or 0
	CellStruct here = owner->MapCoords;
	int lay;
	if (frame <= 5) {
		// Whole or damaged along X: damaged on both sides, the
		// neighbours show it.
		owner->OverlayData = 6;
		weakBR(&here, nearFace);
		here = owner->MapCoords;
		weakTL(&here, farFace);
		return false;
	} else if (frame == 6) {
		breakBR(&here, nearFace);
		here = owner->MapCoords;
		breakTL(&here, farFace);
		lay = 0;
	} else if (frame == 7) {
		breakBR(&here, nearFace);
		lay = 0;
	} else if (frame == 8) {
		breakTL(&here, farFace);
		lay = 0;
	} else if (frame <= 0xE) {
		// The same along Y.
		owner->OverlayData = 0xF;
		weakBL(&here, nearFace);
		here = owner->MapCoords;
		weakTR(&here, farFace);
		return false;
	} else if (frame == 0xF) {
		breakBL(&here, nearFace);
		here = owner->MapCoords;
		breakTR(&here, farFace);
		lay = 6;
	} else if (frame == 0x10) {
		breakTR(&here, farFace);
		lay = 6;
	} else if (frame == 0x11) {
		breakBL(&here, nearFace);
		lay = 6;
	} else {
		return false;
	}
	// Broken on both sides: the span comes down.
	if (concrete) {
		owner->LayBridge(lay, false); // 0x47E040
	} else {
		owner->LayWoodBridge(lay, false); // 0x47E470
	}
	owner->OverlayData = 0;
	owner->OverlayTypeIndex = -1; // +0x44
	collapseNear(cell);
	if (map->DisconnectBridgeAt(&owner->MapCoords)) {
		map->Update_Pathfinding_1();
	}
	return true;
}

} // namespace

// gamemd 0x570AE0 MapClass::CollapseWoodBridgeSpan(CellStruct const *, int, RectangleStruct *) (?)
bool MapClass::CollapseWoodBridgeSpan(CellStruct const * cell, int direction, RectangleStruct * rect)
{
	// FIX HighBridgeNoView: in CollapseSpan, the executable converts through
	// TacticalClass::Instance unchecked (a fault without a view); this leaves
	// the rectangle alone then.
	return CollapseSpan(this, false, cell, direction, rect);
}

// gamemd 0x576200 MapClass::CollapseBridgeSpan(CellStruct const *, int, RectangleStruct *) (?)
bool MapClass::CollapseBridgeSpan(CellStruct const * cell, int direction, RectangleStruct * rect)
{
	return CollapseSpan(this, true, cell, direction, rect);
}

// gamemd 0x571050 MapClass::CollapseWoodBridgeNear(CellStruct const *) (?)
void MapClass::CollapseWoodBridgeNear(CellStruct const * cell)
{
	// FIX HighBridgeNoOwner: in CollapseNear, the executable reads the owner
	// cell's coordinates through a null BridgeOwnerCell (a fault); this starts
	// nowhere then.
	CollapseNear(this, false, cell);
}

// gamemd 0x576770 MapClass::CollapseBridgeNear(CellStruct const *) (?)
void MapClass::CollapseBridgeNear(CellStruct const * cell)
{
	CollapseNear(this, true, cell);
}

// gamemd 0x571490 MapClass::DamageHighWoodBridge(CellStruct const *) (?)
bool MapClass::DamageHighWoodBridge(CellStruct const * cell)
{
	// FIX HighBridgeWalkBound: in DamageHigh, the executable walks on for ever
	// when the piece's centre cell never comes (a hang); this gives up after
	// 0x200 cells.
	return DamageHigh(this, false, cell);
}

// gamemd 0x576BA0 MapClass::DamageHighBridge(CellStruct const *) (?)
bool MapClass::DamageHighBridge(CellStruct const * cell)
{
	return DamageHigh(this, true, cell);
}

// gamemd 0x587180 MapClass::DamageBridgeAt(CellStruct const *) (?)
// (Ghidra's FUN_00587180; from the disassembly.)
bool MapClass::DamageBridgeAt(CellStruct const * cell)
{
	bool result = false;
	CellStructs1.Clear(); // +0xD4, slot 3
	CellClass const * const at = Instance.GetCellAt(*cell); // in line, the global map's
	int const overlay = at->OverlayTypeIndex; // +0x44
	if (overlay >= 0x4A && overlay <= 0x63) {
		result = DamageWoodBridge(cell); // a low wood bridge
	} else if (overlay >= 0xCD && overlay <= 0xE6) {
		result = DamageConcreteBridge(cell); // a low concrete bridge
	} else {
		// A high bridge: concrete when the overlay on it (its owner
		// cell's) is 0x18 or 0x19, or the tile is a middle piece of the
		// concrete set; wood when that overlay is 0xED or 0xEE, or the
		// tile is a middle piece of the wood set.
		int const middle1 = IsometricTileTypeClass::BridgeMiddle1;
		int const middle2 = IsometricTileTypeClass::BridgeMiddle2;
		auto const isMiddle = [&](int offset) {
			return offset == middle1 || offset == middle1 + 1 || offset == middle1 + 2 || offset == middle1 + 3
				|| offset == middle2 || offset == middle2 + 1 || offset == middle2 + 2 || offset == middle2 + 3;
		};
		CellClass const * owner = nullptr;
		if ((at->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) { // +0x140, 0x100
			if ((at->Flags & static_cast<unsigned>(CellFlag::BridgeOwner)) != 0) { // 0x80
				owner = Instance.GetCellAt(at->MapCoords);
			} else if (at->BridgeOwnerCell != nullptr) { // +0x2C; read unchecked in the original
				owner = Instance.GetCellAt(at->BridgeOwnerCell->MapCoords);
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Alpha2 TrainBridgeSet (1.05): gamemd's two kinds with
			// no rail bridge in hand.
			Library::Alpha2::Push_Rail_Work(false);
		}
		if ((owner != nullptr && (owner->OverlayTypeIndex == 0x18 || owner->OverlayTypeIndex == 0x19))
			|| isMiddle(at->IsoTileTypeIndex - IsometricTileTypeClass::BridgeSet + 1)) { // +0x38; 0xAA0E28
			result = DamageHighBridge(cell); // 0x576BA0
		} else if ((owner != nullptr && (owner->OverlayTypeIndex == 0xED || owner->OverlayTypeIndex == 0xEE))
			|| isMiddle(at->IsoTileTypeIndex - IsometricTileTypeClass::WoodBridgeSet + 1)) { // 0xABAD1C
			result = DamageHighWoodBridge(cell); // 0x571490
		}
		if constexpr (Library::Points) {
			Library::Alpha2::Pop_Rail_Work();
			// A rail bridge when neither took the hit: the concrete
			// bridge's function with the rail one in hand.
			if (Library::Alpha2::Rail_Takes_Hit(owner, at)) {
				Library::Alpha2::Push_Rail_Work(true);
				result = DamageHighBridge(cell);
				Library::Alpha2::Pop_Rail_Work();
			}
		}
	}
	// What was moving onto the cells that blew up (CellClass::BlowUpBridge
	// lists them) is killed; the count is read again each time round.
	for (int i = 0; i < CellStructs1.Count; ++i) { // +0xE4
		Instance.GetCellAt(CellStructs1.Items[i])->KillFeetMovingHere(); // 0x487720
	}
	CellStructs1.Clear();
	return result;
}

// The repair of a high bridge (a bridge repair hut's engineer): the
// reverse of the collapse above.

namespace {

// Whether `offset` (tile - set + 1) is one of the middle pieces from
// `middle`: whole, damaged near, far or both, or the gap.
bool IsMiddleOrGap(int offset, int middle)
{
	return offset == middle || offset == middle + 3 || offset == middle + 4 || offset == middle + 1
		|| offset == middle + 2;
}

// 0x569760 and 0x568E40 (the same text but for the set and the two
// overlay types; the disassemblies differ in nothing else). See
// MapClass::RepairWoodBridgeSpan.
void RepairSpan(MapClass * map, bool concrete, CellClass * start, int direction, RectangleStruct * rect)
{
	int set = concrete ? IsometricTileTypeClass::BridgeSet : IsometricTileTypeClass::WoodBridgeSet; // 0xAA0E28, 0xABAD1C
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 TrainBridgeSet (1.05): a rail bridge in hand
		// takes its own set.
		set = Library::Alpha2::Work_Set(concrete, set);
	}
	CellClass * walk = MapClass::Instance.GetCellAt(start->MapCoords); // in line, the global map's
	bool relink = false;
	// The cells around each gap filled, worked out afresh at the end (a
	// local vector, growing by 10).
	DynamicVectorClass<CellStruct> changed;

	// To the centre cell of the head that ends the bridge, at most 29
	// cells on; the gaps and middle pieces met on the way are made whole.
	int count = 1;
	CellStruct next{0, 0}; // the zero cell, 0xABD480
	for (; count < 0x1E; ++count) {
		next = Step(walk->MapCoords, direction); // +0x24
		walk = MapClass::Instance.GetCellAt(next);
		int const offset = walk->IsoTileTypeIndex - set + 1;                     // +0x38
		unsigned char const tileCell = static_cast<unsigned char>(walk->SubTileIndex); // +0x11A
		if (direction != 2 && direction != 4) {
			continue;
		}
		bool const alongX = direction == 2;
		int const middle = alongX ? IsometricTileTypeClass::BridgeMiddle1 : IsometricTileTypeClass::BridgeMiddle2; // 0xABAD30, 0xAA1028
		unsigned char const centre = alongX ? 4 : 2;
		bool const head = alongX
			? offset == IsometricTileTypeClass::BridgeBottomRight1 || offset == IsometricTileTypeClass::BridgeBottomRight2 // 0xABC1E8, 0xAA0E38
			: offset == IsometricTileTypeClass::BridgeBottomLeft1 || offset == IsometricTileTypeClass::BridgeBottomLeft2;   // 0xABC1D0, 0xAA1540
		if (head && tileCell == centre) {
			// The end: the head is whole again (flag 0x2000 off), and the
			// cell before it joins the zones.
			map->SetTileFlag2000(&next, false, false);
			CellStruct before = Step(next, alongX ? 6 : 0);
			relink |= map->ConnectBridgeAt(&before);
			break;
		}
		if (IsMiddleOrGap(offset, middle) && tileCell == centre) {
			map->ReplaceTile(&next, set + middle - 1, -1, -1, false); // the whole piece
			relink |= map->ConnectBridgeAt(&next);
			// The middle number is read again here.
			int const gap = (alongX ? IsometricTileTypeClass::BridgeMiddle1 : IsometricTileTypeClass::BridgeMiddle2) + 4;
			if (offset == gap) {
				// A gap filled: the piece's three cells across come up
				// to the bridge's height again, and the ten cells around
				// (two columns of five along X, two rows along Y) are
				// listed.
				int const sideA = alongX ? 0 : 2;
				CellClass * const here = MapClass::Instance.GetCellAt(next);
				here->Level = static_cast<char>(here->Level + 4); // +0x11B
				CellClass * const a = MapClass::Instance.GetCellAt(Step(next, sideA));
				a->Level = static_cast<char>(a->Level + 4);
				CellClass * const b = MapClass::Instance.GetCellAt(Step(next, sideA + 4));
				b->Level = static_cast<char>(b->Level + 4);
				for (int outer = 0; outer < 2; ++outer) {
					for (int inner = -2; inner < 3; ++inner) {
						changed.AddItem(alongX ? Offset(next, outer, inner) : Offset(next, inner, outer));
					}
				}
			}
		}
	}
	if (count == 0x1E) {
		// Quirk kept: no end found, and whatever was already joined or
		// filled on the way is left without the zones made afresh.
		return;
	}

	// TacticalClass::Instance (0x887324) is used unchecked.
	bool view = rect != nullptr;
	if constexpr (Fixes::Enabled) {
		// FIX HighBridgeNoView (converted through a null view): the
		// rectangle is left alone without one.
		view = view && TacticalClass::Instance != nullptr;
	}
	if (view) {
		CoordStruct here{start->MapCoords.X * 256 + 128, start->MapCoords.Y * 256 + 128,
			start->Level * MapClass::LevelHeight}; // 0xABDE88
		Point2D point{0, 0};
		TacticalClass::Instance->CoordsToClient(&here, &point);
		rect->X = point.X;
		rect->Y = point.Y;
	}

	// The bridge overlay laid along the stretch, from the first cell to
	// the one before the head; not on the even tile cells of a middle
	// piece along X, nor on tile cells 0 to 4 of one along Y.
	OverlayTypeClass * type = OverlayTypeClass::ArrayItems[concrete ? (direction == 2 ? 0x18 : 0x19)
		: (direction == 2 ? 0xED : 0xEE)]; // 0xA83D84
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 TrainBridgeSet (1.05): a rail bridge in hand gets
		// its own overlay (the concrete one when the rules have none).
		if (OverlayTypeClass * const rail = Library::Alpha2::Work_Overlay(concrete, direction)) {
			type = rail;
		}
	}
	CellClass * cursor = MapClass::Instance.GetCellAt(start->MapCoords);
	CellStruct last = next;
	for (int i = count; i > 0; --i) {
		int const offset = cursor->IsoTileTypeIndex - set + 1;
		unsigned char const tileCell = static_cast<unsigned char>(cursor->SubTileIndex);
		bool const bare = (offset == IsometricTileTypeClass::BridgeMiddle1 && (tileCell & 1) == 0)
			|| (offset == IsometricTileTypeClass::BridgeMiddle2 && tileCell <= 4);
		if (!bare) {
			new OverlayClass(type, cursor->MapCoords, -1); // operator new(0xB0), 0x5FC380
		}
		last = Step(cursor->MapCoords, direction);
		cursor = MapClass::Instance.GetCellAt(last);
	}

	if (view) {
		// The stretch on the screen, from the first cell to the head at
		// its own height, with a margin of 64 pixels; it replaces what
		// `rect` held.
		CoordStruct there{last.X * 256 + 128, last.Y * 256 + 128,
			MapClass::Instance.GetCellAt(last)->Level * MapClass::LevelHeight};
		Point2D point{0, 0};
		TacticalClass::Instance->CoordsToClient(&there, &point);
		int const x = rect->X;
		int const y = rect->Y;
		int const dx = x - point.X;
		int const dy = y - point.Y;
		rect->X = (point.X <= x ? point.X : x) - 0x40;
		rect->Y = (point.Y <= y ? point.Y : y) - 0x40;
		rect->Width = (dx < 0 ? -dx : dx) + 0x80;
		rect->Height = (dy < 0 ? -dy : dy) + 0x80;
	}

	if (relink) {
		map->Update_Pathfinding_1(); // 0x56C510
	}
	if (changed.Count != 0) {
		map->Update_Pathfinding_2(changed); // 0x586990
	}
}

// 0x570050 and 0x573540. See MapClass::RepairWoodBridgeAt.
void RepairAt(MapClass * map, bool concrete, CellStruct const & cell)
{
	// A low bridge of the kind within two cells (columns of X from the
	// west, each from the north) is made whole, and that is all.
	int const low = concrete ? 0xCD : 0x4A;
	for (int dx = -2; dx < 3; ++dx) {
		for (int dy = -2; dy < 3; ++dy) {
			CellStruct at = Offset(cell, dx, dy);
			int const overlay = MapClass::Instance.GetCellAt(at)->OverlayTypeIndex; // 0x5657A0; +0x44
			if (overlay >= low && overlay <= low + 0x1B) {
				if (concrete) {
					map->RestoreConcreteBridge(&at); // 0x57F440
				} else {
					map->RestoreWoodBridge(&at); // 0x57F200
				}
				return;
			}
		}
	}

	// Otherwise a high bridge at the cell, or one to three cells away in
	// the eight directions from the north round: the first cell with a
	// bridge overlay (0x100) or a laid-down bridge (0x400); the last one
	// tried when there is none.
	CellClass * found = MapClass::Instance.GetCellAt(cell);
	if ((found->Flags & 0x500u) == 0) { // +0x140
		bool met = false;
		for (int face = 0; face < 8 && !met; ++face) {
			CellStruct at = cell;
			for (int distance = 0; distance < 3; ++distance) {
				at = Step(at, face);
				found = MapClass::Instance.GetCellAt(at);
				if ((found->Flags & 0x500u) != 0) {
					met = true;
					break;
				}
			}
		}
	}
	unsigned const flags = found->Flags;
	if ((flags & 0x100u) == 0 && (flags & 0x400u) == 0) {
		return;
	}
	CellStruct start;
	if ((flags & 0x100u) != 0) {
		if ((flags & 0x80u) != 0) {
			start = found->MapCoords;
		} else {
			if constexpr (Fixes::Enabled) {
				if (found->BridgeOwnerCell == nullptr) { // FIX HighBridgeNoOwner (read through null)
					return;
				}
			}
			start = found->BridgeOwnerCell->MapCoords; // +0x2C, unchecked
		}
	} else {
		// A laid-down bridge: past its body (at most four cells), then two
		// cells back.
		int const face = (flags & 0x800u) != 0 ? 4 : 2;
		CellStruct at = found->MapCoords;
		int tries = 0;
		for (;;) {
			at = Step(at, face);
			if ((MapClass::Instance.GetCellAt(at)->Flags & 0x400u) == 0) {
				break;
			}
			if (++tries >= 4) {
				return;
			}
		}
		start = Step(Step(at, face - 4), face - 4);
	}

	// From there toward the north (the west for a bridge with flag 0x800)
	// while on the map, to the first head or middle piece met by the tile
	// cell that starts it; the stretch from there is repaired.
	int const walkFace = (found->Flags & 0x800u) != 0 ? 6 : 0;
	int set = concrete ? IsometricTileTypeClass::BridgeSet : IsometricTileTypeClass::WoodBridgeSet;
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 TrainBridgeSet (1.05): a rail bridge in hand
		// takes its own set.
		set = Library::Alpha2::Work_Set(concrete, set);
	}
	bool relink = false;
	DynamicVectorClass<CellStruct> changed; // growing by 10
	// The rectangle is left as the stack had it, and a span that finds no
	// end does not write it (quirk kept: then the redraw below takes the
	// stack's words).
	RectangleStruct area; // uninitialized, as in the executable
	if constexpr (Fixes::Enabled) {
		// FIX HighBridgeRepairArea (noted at RepairWoodBridgeAt): the executable redraws a
		// rectangle of uninitialized stack words when the span finds no end (garbage C++ cannot
		// reproduce); this starts it as the zero rectangle.
		area = RectangleStruct{0, 0, 0, 0};
	}
	auto const span = [&](CellStruct const & at, int direction) {
		CellClass * const from = MapClass::Instance.GetCellAt(at);
		if (concrete) {
			map->RepairBridgeSpan(from, direction, &area); // 0x568E40
		} else {
			map->RepairWoodBridgeSpan(from, direction, &area); // 0x569760
		}
		if constexpr (Fixes::Enabled) {
			if (TacticalClass::Instance == nullptr) { // FIX HighBridgeNoView
				return;
			}
		}
		TacticalClass::Instance->RegisterDirtyArea(area, false); // 0x887324, unchecked; 0x6D2790
	};
	auto const again = [&](CellStruct const & at) {
		if (concrete) {
			map->RepairConcreteBridgeAt(at);
		} else {
			map->RepairWoodBridgeAt(at);
		}
	};
	CellStruct at = start;
	for (;; at = Step(at, walkFace)) {
		int const x = at.X;
		int const y = at.Y;
		if (!concrete) {
			// The wood function tests the global map's playable diamond.
			int const width = MapClass::Instance.MapRect.Width;   // 0x87F8DC
			int const height = MapClass::Instance.MapRect.Height; // 0x87F8E0
			if (x + y <= width || x - y >= width || y - x >= width || x + y > width + height * 2) {
				break;
			}
		} else {
			// The concrete one this map's coordinate bounds.
			LTRBStruct const & bounds = map->MapCoordBounds; // +0x124
			if (x < bounds.Left || x > bounds.Left + bounds.Right || y < bounds.Top || y > bounds.Top + bounds.Bottom) {
				break;
			}
		}
		int const index = y * 0x200 + x;
		// This map's own cell array, unchecked in the original.
		if (!(index >= 0 && index < map->Cells.Capacity && map->Cells.Items != nullptr && map->Cells.Items[index] != nullptr)) { // +0x13C
			continue;
		}
		CellClass const * const here = MapClass::Instance.GetCellAt(at);
		int const offset = here->IsoTileTypeIndex - set + 1;                           // +0x38
		unsigned char const tileCell = static_cast<unsigned char>(here->SubTileIndex); // +0x11A
		int const middle1 = IsometricTileTypeClass::BridgeMiddle1;
		int const middle2 = IsometricTileTypeClass::BridgeMiddle2;
		if ((offset == IsometricTileTypeClass::BridgeTopLeft1 || offset == IsometricTileTypeClass::BridgeTopLeft2) // 0xABC2B4, 0xAA1130
			&& tileCell == 8) {
			map->SetTileFlag2000(&at, false, false);
			span(at, 2);
			break;
		}
		if (IsMiddleOrGap(offset, middle1) && tileCell == 5) {
			if (offset == middle1 + 4) {
				// The bridge starts at a gap: it is filled, its three cells
				// across (from the cell to the west) come up again, that
				// cell joins the zones, and the ten cells around it are
				// worked out afresh.
				map->ReplaceTile(&at, middle1 - 1 + set, -1, -1, false);
				CellStruct const side = Step(at, 6);
				CellClass * const a = MapClass::Instance.GetCellAt(side);
				a->Level = static_cast<char>(a->Level + 4); // +0x11B
				CellClass * const b = MapClass::Instance.GetCellAt(Step(side, 0));
				b->Level = static_cast<char>(b->Level + 4);
				CellClass * const c = MapClass::Instance.GetCellAt(Step(side, 4));
				c->Level = static_cast<char>(c->Level + 4);
				relink = map->ConnectBridgeAt(&side);
				for (int dx = 0; dx < 2; ++dx) {
					for (int dy = -2; dy < 3; ++dy) {
						changed.AddItem(Offset(side, dx, dy));
					}
				}
			}
			// The bridge before it is repaired first.
			again(Offset(at, -2, 0));
			span(at, 2);
			if (relink) {
				map->Update_Pathfinding_1(); // 0x56C510
			}
			break;
		}
		if ((offset == IsometricTileTypeClass::BridgeTopRight1 || offset == IsometricTileTypeClass::BridgeTopRight2) // 0xAA1548, 0xAA0740
			&& tileCell == 0xC) {
			map->SetTileFlag2000(&at, false, false);
			span(at, 4);
			break;
		}
		if (IsMiddleOrGap(offset, middle2) && tileCell == 7) {
			if (offset == middle2 + 4) {
				// The same along Y, from the cell to the north.
				map->ReplaceTile(&at, middle2 - 1 + set, -1, -1, false);
				CellStruct const side = Step(at, 0);
				CellClass * const a = MapClass::Instance.GetCellAt(side);
				a->Level = static_cast<char>(a->Level + 4);
				CellClass * const b = MapClass::Instance.GetCellAt(Step(side, 2));
				b->Level = static_cast<char>(b->Level + 4);
				CellClass * const c = MapClass::Instance.GetCellAt(Step(side, 6));
				c->Level = static_cast<char>(c->Level + 4);
				relink = map->ConnectBridgeAt(&side);
				for (int dy = 0; dy < 2; ++dy) {
					for (int dx = -2; dx < 3; ++dx) {
						changed.AddItem(Offset(side, dx, dy));
					}
				}
			}
			again(Offset(at, 0, -2));
			span(at, 4);
			if (relink) {
				map->Update_Pathfinding_1();
			}
			break;
		}
	}
	if (changed.Count > 0) {
		map->Update_Pathfinding_2(changed); // 0x586990
	}
}

// 0x56A980 and 0x56A4C0 (the same text but for the set and the span
// function; the disassemblies differ in nothing else). See
// MapClass::RepairWoodBridgeAround.
void RepairAround(MapClass * map, bool concrete, CellStruct const * cell)
{
	LTRBStruct const & bounds = map->MapCoordBounds; // +0x124
	auto const span = [&](CellClass * from, int direction) {
		if (concrete) {
			map->RepairBridgeSpan(from, direction, nullptr); // 0x568E40
		} else {
			map->RepairWoodBridgeSpan(from, direction, nullptr); // 0x569760
		}
	};
	// Each cell's level raised by 4.
	auto const raise = [](CellStruct const & at) {
		CellClass * const raised = MapClass::Instance.GetCellAt(at); // in line, the global map's
		raised->Level = static_cast<char>(raised->Level + 4); // +0x11B
	};
	for (int n = 1, low = -1;; ++n, --low) {
		// The larger of Right and Bottom (+0x12C, +0x130), read each round.
		int const limit = bounds.Right > bounds.Bottom ? bounds.Right : bounds.Bottom;
		if (n >= limit) {
			return;
		}
		for (int dy = low; dy < n; ++dy) {
			for (int dx = low; dx < n; ++dx) {
				CellStruct at{static_cast<short>(cell->X + dx), static_cast<short>(cell->Y + dy)};
				int const x = at.X;
				int const y = at.Y;
				if (x < bounds.Left || x > bounds.Left + bounds.Right || y < bounds.Top || y > bounds.Top + bounds.Bottom) {
					continue;
				}
				if (map->Cells.Items[y * 0x200 + x] == nullptr) { // this map's own array (+0x13C), unchecked
					continue;
				}
				CellClass * const here = MapClass::Instance.GetCellAt(at); // in line, the global map's (0x87F924)
				int const set = concrete ? IsometricTileTypeClass::BridgeSet : IsometricTileTypeClass::WoodBridgeSet; // 0xAA0E28, 0xABAD1C
				int const offset = here->IsoTileTypeIndex - set + 1;                           // +0x38
				unsigned char const tileCell = static_cast<unsigned char>(here->SubTileIndex); // +0x11A
				int const middle1 = IsometricTileTypeClass::BridgeMiddle1; // 0xABAD30
				int const middle2 = IsometricTileTypeClass::BridgeMiddle2; // 0xAA1028
				if ((offset == IsometricTileTypeClass::BridgeTopLeft1 || offset == IsometricTileTypeClass::BridgeTopLeft2) // 0xABC2B4, 0xAA1130
					&& tileCell == 8) {
					map->SetTileFlag2000(&at, false, false); // 0x56E990
					span(here, 2);
					return;
				}
				if (IsMiddleOrGap(offset, middle1) && tileCell == 5) {
					if (offset == middle1 + 4) {
						// A gap: filled, and its three cells across (from
						// the cell to the west) come up again.
						map->ReplaceTile(&at, middle1 - 1 + set, -1, -1, false); // 0x56EB80
						CellStruct const side = Step(at, 6);
						raise(side);
						raise(Step(side, 0));
						raise(Step(side, 4));
					}
					span(here, 2);
					return;
				}
				if ((offset == IsometricTileTypeClass::BridgeTopRight1 || offset == IsometricTileTypeClass::BridgeTopRight2) // 0xAA1548, 0xAA0740
					&& tileCell == 0xC) {
					map->SetTileFlag2000(&at, false, false);
					span(here, 4);
					return;
				}
				if (IsMiddleOrGap(offset, middle2) && tileCell == 7) {
					if (offset == middle2 + 4) {
						// The same along Y, from the cell to the north.
						map->ReplaceTile(&at, middle2 - 1 + set, -1, -1, false);
						CellStruct const side = Step(at, 0);
						raise(side);
						raise(Step(side, 2));
						raise(Step(side, 6));
					}
					span(here, 4);
					return;
				}
			}
		}
	}
}

} // namespace

// gamemd 0x569760 MapClass::RepairWoodBridgeSpan(CellClass *, int, RectangleStruct *) (?)
void MapClass::RepairWoodBridgeSpan(CellClass * start, int direction, RectangleStruct * rect)
{
	RepairSpan(this, false, start, direction, rect);
}

// gamemd 0x568E40 MapClass::RepairBridgeSpan(CellClass *, int, RectangleStruct *) (?)
void MapClass::RepairBridgeSpan(CellClass * start, int direction, RectangleStruct * rect)
{
	RepairSpan(this, true, start, direction, rect);
}

// gamemd 0x570050 MapClass::RepairWoodBridgeAt(CellStruct const &)
void MapClass::RepairWoodBridgeAt(CellStruct const & cell)
{
	// FIX HighBridgeRepairArea: in RepairAt, the executable redraws a rectangle
	// of uninitialized stack words when the span finds no end (garbage C++
	// cannot reproduce); this starts it as the zero rectangle.
	RepairAt(this, false, cell);
}

// gamemd 0x573540 MapClass::RepairConcreteBridgeAt(CellStruct const &)
void MapClass::RepairConcreteBridgeAt(CellStruct const & cell)
{
	RepairAt(this, true, cell);
}

// gamemd 0x56A080 MapClass::RepairAllBridges() (?)
void MapClass::RepairAllBridges()
{
	// Each cell's level raised by 4 (GetCellAt in line, the global map's;
	// the last of the second three through the call 0x5657A0).
	auto const raise = [](CellStruct const & at) {
		CellClass * const raised = Instance.GetCellAt(at);
		raised->Level = static_cast<char>(raised->Level + 4); // +0x11B
	};
	// The bounds (+0x124 .. +0x130) are read again at each step.
	for (int y = MapCoordBounds.Top; y < MapCoordBounds.Top + MapCoordBounds.Bottom; ++y) {
		for (int x = MapCoordBounds.Left; x < MapCoordBounds.Left + MapCoordBounds.Right; ++x) {
			CellStruct const at{static_cast<short>(x), static_cast<short>(y)};
			if (Cells.Items[at.Y * 0x200 + at.X] == nullptr) { // this map's own array (+0x13C), unchecked
				continue;
			}
			CellClass * const here = Instance.GetCellAt(at); // in line, the global map's (0x87F924)
			// The offset from the concrete set, worked out once for the
			// four tests; the middle numbers (0xABAD30, 0xAA1028) are read
			// before the rows and again after each span, which leaves
			// them as they were.
			int const offset = here->IsoTileTypeIndex - IsometricTileTypeClass::BridgeSet + 1; // +0x38; 0xAA0E28
			if ((offset == IsometricTileTypeClass::BridgeTopLeft1 || offset == IsometricTileTypeClass::BridgeTopLeft2) // 0xABC2B4, 0xAA1130
				&& here->SubTileIndex == 8) { // +0x11A
				RepairBridgeSpan(here, 2, nullptr); // 0x568E40
			}
			int const middle1 = IsometricTileTypeClass::BridgeMiddle1;
			if (IsMiddleOrGap(offset, middle1) && here->SubTileIndex == 5) {
				if (offset == middle1 + 4) {
					// A gap: filled, and its three cells across (from the
					// cell to the west) come up again.
					ReplaceTile(&at, middle1 - 1 + IsometricTileTypeClass::BridgeSet, -1, -1, false); // 0x56EB80
					CellStruct const side = Step(at, 6); // 0x89F6A0
					raise(side);
					raise(Step(side, 0)); // 0x89F688
					raise(Step(side, 4)); // 0x89F698
				}
				RepairBridgeSpan(here, 2, nullptr);
			}
			if ((offset == IsometricTileTypeClass::BridgeTopRight1 || offset == IsometricTileTypeClass::BridgeTopRight2) // 0xAA1548, 0xAA0740
				&& here->SubTileIndex == 0xC) {
				RepairBridgeSpan(here, 4, nullptr);
			}
			int const middle2 = IsometricTileTypeClass::BridgeMiddle2;
			if (IsMiddleOrGap(offset, middle2) && here->SubTileIndex == 7) {
				if (offset == middle2 + 4) {
					// The same along Y, from the cell to the north; the
					// other two from that cell (CellStruct::operator+
					// 0x42D510 each time on it).
					ReplaceTile(&at, middle2 - 1 + IsometricTileTypeClass::BridgeSet, -1, -1, false);
					CellStruct const side = Step(at, 0); // 0x89F688
					raise(side);
					raise(Step(side, 2)); // 0x89F690
					raise(Step(side, 6)); // 0x89F6A0
				}
				RepairBridgeSpan(here, 4, nullptr);
			}
		}
	}
}

// gamemd 0x56A980 MapClass::RepairWoodBridgeAround(CellStruct const *) (?)
void MapClass::RepairWoodBridgeAround(CellStruct const * cell)
{
	RepairAround(this, false, cell);
}

// gamemd 0x56A4C0 MapClass::RepairBridgeAround(CellStruct const *) (?)
void MapClass::RepairBridgeAround(CellStruct const * cell)
{
	RepairAround(this, true, cell);
}
