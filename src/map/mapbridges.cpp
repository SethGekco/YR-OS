// MapClass: damage to the low bridges (the overlay kind) and the helpers
// around it.
//
// A low bridge is three cells wide and made of overlays. The executable has
// its bridge code four times over: for the wood bridge (overlays 0x4A to
// 0x65) and the concrete one (0xCD to 0xE8, the same numbers 0x83 higher),
// each once for a bridge that runs along X and once for one along Y. The
// eight concrete functions here were compared with the wood ones through
// their pseudocode: with the overlay numbers shifted they are the same text
// (but for 0x57D530, see DestroyBridgeSection). The X and Y functions were
// read side by side. Each family is therefore one body here, with one
// marked function per function of the executable.
//
// The overlays of a kind, counted from its first (B):
//   B+0  .. B+8    sections of a bridge along X   (wood 0x4A .. 0x52)
//   B+9  .. B+17   sections of a bridge along Y   (0x53 .. 0x5B)
//   B+18 .. B+21   the two ends of one along X, whole and damaged
//                  (0x5C, 0x5D and 0x5E, 0x5F)
//   B+22 .. B+25   the same for one along Y       (0x60 .. 0x63)
//   B+26, B+27     a destroyed section, along X and along Y (0x64, 0x65)

#include "map/mapclass.h"

#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "radar/radarclass.h"
#include "tactical/tacticalclass.h"
#include "trigger/tagclass.h"

namespace {

// One of the four bridge families.
struct BridgeKind
{
	int Base;     // the kind's first overlay: 0x4A wood, 0xCD concrete
	bool AlongY;  // which way the bridge runs

	bool Has(int overlay) const { return overlay >= Base && overlay <= Base + 27; }
	int Section() const { return Base + (AlongY ? 9 : 0); }
	int End() const { return Base + (AlongY ? 22 : 18); }
	int Gone() const { return Base + (AlongY ? 27 : 26); }
	// One step along the bridge toward higher coordinates, and one across.
	CellStruct Along() const { return AlongY ? CellStruct{0, 1} : CellStruct{1, 0}; }
	CellStruct Across() const { return AlongY ? CellStruct{1, 0} : CellStruct{0, 1}; }
	// Which way "ahead" lies along the bridge in the overlay numbering:
	// toward higher X, but toward lower Y.
	int Ahead() const { return AlongY ? -1 : 1; }
};

constexpr BridgeKind WoodX{0x4A, false};
constexpr BridgeKind WoodY{0x4A, true};
constexpr BridgeKind ConcreteX{0xCD, false};
constexpr BridgeKind ConcreteY{0xCD, true};

// `cell` moved by `steps` times `step`, the sums cut to 16 bits.
CellStruct Moved(CellStruct const & cell, CellStruct const & step, int steps)
{
	return CellStruct{static_cast<short>(cell.X + step.X * steps), static_cast<short>(cell.Y + step.Y * steps)};
}

// The overlay picture's rectangle and its shadow's, joined (the rectangle
// union 0x487F40 in line, with its one-pixel overshoot). The executable
// asks for the two in one order before a change and in the other after.
RectangleStruct OverlayRect(CellClass * cell, bool shapeFirst)
{
	RectangleStruct shape;
	RectangleStruct containing;
	if (shapeFirst) {
		cell->ShapeRect(&shape);
		cell->GetContainingRect(&containing);
	} else {
		cell->GetContainingRect(&containing);
		cell->ShapeRect(&shape);
	}
	RectangleStruct both;
	Drawing::Union(&both, containing, shape);
	return both;
}

// The two rectangles joined and handed to the view for a redraw, made
// relative to the view's corner (the point at 0x886FA0). The original
// calls through the view pointer unchecked; without a view nothing is
// redrawn.
void RedrawOverlay(RectangleStruct const & before, RectangleStruct const & after)
{
	RectangleStruct all;
	Drawing::Union(&all, before, after);
	if (TacticalClass::Instance != nullptr) { // 0x887324
		TacticalClass::Instance->RegisterDirtyArea(
			RectangleStruct{all.X - DSurface::ViewBounds.X, all.Y - DSurface::ViewBounds.Y, all.Width, all.Height}, false);
	}
}

// What the sections before and after `cell` say about it, as four bits:
// from the section ahead, 1 when it is one of the pictures with a broken
// near side or the damaged far end, 2 when it is the last stump or gone;
// from the section behind, 4 and 8 likewise. The 4 case answers at once.
int BridgeState(BridgeKind const & kind, CellStruct const * cell)
{
	// The cell at the lower coordinate is looked up first.
	CellClass const * const lower = MapClass::Instance.GetCellAt(Moved(*cell, kind.Along(), -1));
	CellClass const * const upper = MapClass::Instance.GetCellAt(Moved(*cell, kind.Along(), 1));
	int const ahead = (kind.Ahead() > 0 ? upper : lower)->OverlayTypeIndex;  // +0x44
	int const behind = (kind.Ahead() > 0 ? lower : upper)->OverlayTypeIndex;
	int const section = kind.Section();
	int state = 0;
	if (ahead == section + 4 || ahead == section + 6 || ahead == section + 8 || ahead == kind.End() + 1) {
		state = 1;
	} else if (ahead == section + 7 || ahead == kind.Gone()) {
		state = 2;
	}
	if (behind == section + 5 || behind == section + 6 || behind == section + 7 || behind == kind.End() + 3) {
		return state | 4;
	}
	if (behind == section + 8 || behind == kind.Gone()) {
		state |= 8;
	}
	return state;
}

// The section at `cell` (its middle cell) takes the picture that fits what
// is left of its neighbours.
void AdjustBridgeSection(BridgeKind const & kind, CellStruct const * cell)
{
	if (!kind.Has(MapClass::Instance.GetCellAt(*cell)->OverlayTypeIndex)) {
		return;
	}
	CellClass * const centre = MapClass::Instance.GetCellAt(*cell);
	CellClass * const first = MapClass::Instance.GetCellAt(Moved(*cell, kind.Across(), -1));
	CellClass * const second = MapClass::Instance.GetCellAt(Moved(*cell, kind.Across(), 1));
	bool gone = false;
	RectangleStruct const before = OverlayRect(centre, true);

	// The picture for each state; -1 where the executable's table has it.
	int const section = kind.Section();
	int const pictures[16] = {
		-1, section + 5, section + 8, -1, section + 4, section + 6, section + 8, -1,
		section + 7, section + 7, kind.Gone(), -1, -1, -1, -1, -1,
	};
	int const state = BridgeState(kind, cell);
	int const overlay = MapClass::Instance.GetCellAt(*cell)->OverlayTypeIndex;
	if (state <= 0) {
		return;
	}
	int picture;
	if (overlay < kind.End()) {
		picture = pictures[state];
		if (overlay == picture) {
			return;
		}
	} else if (overlay == kind.End()) {
		picture = kind.End() + 1;
	} else if (overlay == kind.End() + 2) {
		picture = kind.End() + 3;
	} else {
		return;
	}
	centre->OverlayTypeIndex = picture;
	first->OverlayTypeIndex = picture;
	second->OverlayTypeIndex = picture;
	RedrawOverlay(before, OverlayRect(centre, false));

	if (picture == kind.Gone()) {
		gone = true;
		RadarClass::Instance.QueueCell(cell);
		CellStruct const after = Moved(*cell, kind.Across(), 1);
		RadarClass::Instance.QueueCell(&after);
		CellStruct const previous = Moved(*cell, kind.Across(), -1);
		RadarClass::Instance.QueueCell(&previous);
	}
	centre->RecalcAttributes(-1);
	first->RecalcAttributes(-1);
	second->RecalcAttributes(-1);
	centre->KillStranded(gone);
	first->KillStranded(gone);
	second->KillStranded(gone);
}

// The whole bridge through `cell` along its direction: from the last
// bridge cell toward lower coordinates to the last one toward higher.
// (Hazard kept in spirit: a row of bridge overlays without an end would
// never end the walk; here it stops after one turn of the 16-bit
// coordinate.)
void BridgeExtent(BridgeKind const & kind, CellStruct cell, CellStruct * from, CellStruct * to)
{
	CellStruct const along = kind.Along();
	CellStruct at = cell;
	for (int steps = 0; steps < 0x10000; ++steps) {
		at = Moved(at, along, -1);
		if (!kind.Has(MapClass::Instance.GetCellAt(at)->OverlayTypeIndex)) {
			break;
		}
	}
	*from = Moved(at, along, 1);
	at = cell;
	for (int steps = 0; steps < 0x10000; ++steps) {
		at = Moved(at, along, 1);
		if (!kind.Has(MapClass::Instance.GetCellAt(at)->OverlayTypeIndex)) {
			break;
		}
	}
	*to = Moved(at, along, -1);
}

// One section of the bridge (its middle cell at `cell`) takes a hit: an
// end piece becomes its damaged picture, a whole section the half-broken
// one, a broken one is destroyed. The neighbouring sections adjust. True
// when the section was destroyed.
//
// `alwaysKill`: the concrete bridge's function for the Y direction
// (0x57D530) hands KillStranded true whatever happened; the other three
// hand it whether the section was destroyed.
bool DestroyBridgeSection(MapClass * map, BridgeKind const & kind, CellStruct const * cell, bool alwaysKill)
{
	CellClass * const centre = MapClass::Instance.GetCellAt(*cell);
	CellClass * const first = MapClass::Instance.GetCellAt(Moved(*cell, kind.Across(), -1));
	CellClass * const second = MapClass::Instance.GetCellAt(Moved(*cell, kind.Across(), 1));
	int const overlay = centre->OverlayTypeIndex; // +0x44
	bool gone = false;
	bool destroyed = false;
	RectangleStruct const before = OverlayRect(centre, true);
	RectangleStruct changed{0, 0, 0, 0};

	auto const all = [&](int picture) {
		first->OverlayTypeIndex = picture;
		second->OverlayTypeIndex = picture;
		centre->OverlayTypeIndex = picture;
	};
	auto const adjust = [&](int steps, CellStruct const & step) {
		CellStruct const neighbour = Moved(*cell, step, steps);
		AdjustBridgeSection(kind, &neighbour);
	};

	if (overlay == kind.End()) {
		all(kind.End() + 1);
		adjust(-kind.Ahead(), kind.Along());
	} else if (overlay == kind.End() + 2) {
		all(kind.End() + 3);
		adjust(kind.Ahead(), kind.Along());
	} else if (overlay < kind.Section() + 6) {
		// Anything below the half-broken picture, whatever it is.
		all(kind.Section() + 6);
		adjust(-1, kind.Along());
		adjust(1, kind.Along());
	} else {
		if (overlay > kind.Section() + 8) {
			return destroyed;
		}
		all(kind.Gone());
		RadarClass::Instance.QueueCell(&first->MapCoords);  // +0x24
		RadarClass::Instance.QueueCell(&second->MapCoords);
		RadarClass::Instance.QueueCell(&centre->MapCoords);
		gone = true;
		adjust(-1, kind.Along());
		adjust(1, kind.Along());
		CellStruct from;
		CellStruct to;
		BridgeExtent(kind, *cell, &from, &to);
		map->RaiseBridgeEvents(from, to);
		changed = RectangleStruct{cell->X - 1, cell->Y - 1, 3, 3};
		destroyed = true;
	}

	RedrawOverlay(before, OverlayRect(centre, false));
	centre->RecalcAttributes(-1);
	first->RecalcAttributes(-1);
	second->RecalcAttributes(-1);
	bool const kill = alwaysKill || gone;
	centre->KillStranded(kill);
	first->KillStranded(kill);
	second->KillStranded(kill);
	if (destroyed) {
		map->Update_Pathfinding_1();
	}
	if (changed.Width > 0 && changed.Height > 0) {
		map->Update_Pathfinding_In(changed);
	}
	return destroyed;
}

// A hit on any cell of a bridge of the kind: the section's middle cell is
// found (the cell itself when it has bridge on one side across only and
// not two cells further; else the next cell that way) and takes the hit.
bool DamageBridge(MapClass * map, int base, CellStruct const * cell, bool concrete)
{
	BridgeKind const x{base, false};
	BridgeKind const y{base, true};
	int const overlay = MapClass::Instance.GetCellAt(*cell)->OverlayTypeIndex;

	auto const hit = [&](BridgeKind const & kind) {
		CellStruct const across = kind.Across();
		bool const alwaysKill = concrete && kind.AlongY;
		CellStruct const before = Moved(*cell, across, -1);
		if (!kind.Has(MapClass::Instance.GetCellAt(before)->OverlayTypeIndex)) {
			CellStruct const after = Moved(*cell, across, 1);
			return DestroyBridgeSection(map, kind, &after, alwaysKill);
		}
		CellStruct const twoBefore = Moved(*cell, across, -2);
		if (kind.Has(MapClass::Instance.GetCellAt(twoBefore)->OverlayTypeIndex)) {
			return DestroyBridgeSection(map, kind, &before, alwaysKill);
		}
		return DestroyBridgeSection(map, kind, cell, alwaysKill);
	};

	if ((overlay >= base && overlay <= base + 8) || (overlay >= base + 18 && overlay <= base + 21)
		|| overlay == base + 26) {
		return hit(x);
	}
	if ((overlay >= base + 9 && overlay <= base + 17) || (overlay >= base + 22 && overlay <= base + 25)
		|| overlay == base + 27) {
		return hit(y);
	}
	return false;
}

} // namespace

namespace {

// One of the four tiles from `first`, in the executable's order of
// comparison (first, +3, +1, +2).
bool InFourFrom(int tile, int first)
{
	return tile == first || tile == first + 3 || tile == first + 1 || tile == first + 2;
}

} // namespace

// gamemd 0x574600 MapClass::IsBridgeEndCell(int, int, CellClass const *) (?)
bool MapClass::IsBridgeEndCell(int bridgeTile, int direction, CellClass const * cell)
{
	// +0x11A: the cell's number within its tile.
	if (direction == 2) {
		if (bridgeTile == IsometricTileTypeClass::BridgeBottomRight1 && cell->SubTileIndex == 4) {
			return true;
		}
		if (bridgeTile == IsometricTileTypeClass::BridgeBottomRight2 && cell->SubTileIndex == 4) {
			return true;
		}
		return InFourFrom(bridgeTile, IsometricTileTypeClass::BridgeMiddle1) && cell->SubTileIndex == 4;
	}
	if (direction == 4) {
		if (bridgeTile == IsometricTileTypeClass::BridgeBottomLeft1 && cell->SubTileIndex == 2) {
			return true;
		}
		if (bridgeTile == IsometricTileTypeClass::BridgeBottomLeft2 && cell->SubTileIndex == 2) {
			return true;
		}
		return InFourFrom(bridgeTile, IsometricTileTypeClass::BridgeMiddle2) && cell->SubTileIndex == 2;
	}
	return false;
}

// gamemd 0x5746C0 MapClass::IsBridgeStartCell(int, CellClass const *) (?)
bool MapClass::IsBridgeStartCell(int bridgeTile, CellClass const * cell)
{
	if (bridgeTile == IsometricTileTypeClass::BridgeTopRight1 && cell->SubTileIndex == 12) { // +0x11A
		return true;
	}
	if (bridgeTile == IsometricTileTypeClass::BridgeTopRight2 && cell->SubTileIndex == 12) {
		return true;
	}
	if (InFourFrom(bridgeTile, IsometricTileTypeClass::BridgeMiddle1) && cell->SubTileIndex == 4) {
		return true;
	}
	if (bridgeTile == IsometricTileTypeClass::BridgeTopLeft1 && cell->SubTileIndex == 8) {
		return true;
	}
	if (bridgeTile == IsometricTileTypeClass::BridgeTopLeft2 && cell->SubTileIndex == 8) {
		return true;
	}
	return InFourFrom(bridgeTile, IsometricTileTypeClass::BridgeMiddle2) && cell->SubTileIndex == 2;
}

// gamemd 0x57B870 MapClass::WoodBridgeStateX(CellStruct const *) (?)
int MapClass::WoodBridgeStateX(CellStruct const * cell)
{
	return BridgeState(WoodX, cell);
}

// gamemd 0x57B990 MapClass::WoodBridgeStateY(CellStruct const *) (?)
int MapClass::WoodBridgeStateY(CellStruct const * cell)
{
	return BridgeState(WoodY, cell);
}

// gamemd 0x57CAB0 MapClass::ConcreteBridgeStateX(CellStruct const *) (?)
int MapClass::ConcreteBridgeStateX(CellStruct const * cell)
{
	return BridgeState(ConcreteX, cell);
}

// gamemd 0x57CBE0 MapClass::ConcreteBridgeStateY(CellStruct const *) (?)
int MapClass::ConcreteBridgeStateY(CellStruct const * cell)
{
	return BridgeState(ConcreteY, cell);
}

// gamemd 0x57DD50 MapClass::AdjustWoodBridgeSectionX(CellStruct const *) (?)
void MapClass::AdjustWoodBridgeSectionX(CellStruct const * cell)
{
	AdjustBridgeSection(WoodX, cell);
}

// gamemd 0x57E2A0 MapClass::AdjustWoodBridgeSectionY(CellStruct const *) (?)
void MapClass::AdjustWoodBridgeSectionY(CellStruct const * cell)
{
	AdjustBridgeSection(WoodY, cell);
}

// gamemd 0x57E7A0 MapClass::AdjustConcreteBridgeSectionX(CellStruct const *) (?)
void MapClass::AdjustConcreteBridgeSectionX(CellStruct const * cell)
{
	AdjustBridgeSection(ConcreteX, cell);
}

// gamemd 0x57ED00 MapClass::AdjustConcreteBridgeSectionY(CellStruct const *) (?)
void MapClass::AdjustConcreteBridgeSectionY(CellStruct const * cell)
{
	AdjustBridgeSection(ConcreteY, cell);
}

// gamemd 0x575EE0 MapClass::RaiseBridgeEvents(CellStruct, CellStruct) (?)
void MapClass::RaiseBridgeEvents(CellStruct from, CellStruct to)
{
	// Along a row when the two have the same Y, else down a column; from
	// the lower end.
	bool const alongX = from.Y == to.Y;
	if (alongX ? to.X < from.X : to.Y < from.Y) {
		CellStruct const swap = from;
		from = to;
		to = swap;
	}
	// The cell's tag hears event 0x1F, with no object, the zero cell
	// (0xABD480) and no source.
	auto const raise = [](CellClass const * cell) {
		if (cell->AttachedTag != nullptr) { // +0x3C
			cell->AttachedTag->RaiseEvent(0x1F, nullptr, CellStruct{0, 0}, false, nullptr);
		}
	};
	// Deliberate: down a column whose two ends are not in one column the
	// original never arrives (it compares both coordinates); here the walk
	// ends at the far end's Y.
	while (alongX ? !(from.X == to.X && from.Y == to.Y) : from.Y != to.Y) {
		raise(Instance.GetCellAt(from));
		if (alongX) {
			// The cell below, the one above and the one above that (the
			// last from the coordinates of the cell found before it).
			raise(Instance.GetCellAt(Moved(from, Unsorted::AdjacentCell[4], 1))); // 0x89F698
			CellClass const * const above = Instance.GetCellAt(Moved(from, Unsorted::AdjacentCell[0], 1)); // 0x89F688
			raise(above);
			raise(Instance.GetCellAt(Moved(above->MapCoords, Unsorted::AdjacentCell[0], 1))); // +0x24
			++from.X;
		} else {
			// The cell to the east, the one to the west and the one west
			// of that.
			raise(Instance.GetCellAt(Moved(from, Unsorted::AdjacentCell[2], 1))); // 0x89F690
			CellClass const * const west = Instance.GetCellAt(Moved(from, Unsorted::AdjacentCell[6], 1)); // 0x89F6A0
			raise(west);
			raise(Instance.GetCellAt(Moved(west->MapCoords, Unsorted::AdjacentCell[6], 1)));
			++from.Y;
		}
	}
}

// gamemd 0x57C990 MapClass::RaiseWoodBridgeEventsX(CellStruct) (?)
void MapClass::RaiseWoodBridgeEventsX(CellStruct cell)
{
	CellStruct from;
	CellStruct to;
	BridgeExtent(WoodX, cell, &from, &to);
	RaiseBridgeEvents(from, to);
}

// gamemd 0x57C870 MapClass::RaiseWoodBridgeEventsY(CellStruct) (?)
void MapClass::RaiseWoodBridgeEventsY(CellStruct cell)
{
	CellStruct from;
	CellStruct to;
	BridgeExtent(WoodY, cell, &from, &to);
	RaiseBridgeEvents(from, to);
}

// gamemd 0x57DC20 MapClass::RaiseConcreteBridgeEventsX(CellStruct) (?)
void MapClass::RaiseConcreteBridgeEventsX(CellStruct cell)
{
	CellStruct from;
	CellStruct to;
	BridgeExtent(ConcreteX, cell, &from, &to);
	RaiseBridgeEvents(from, to);
}

// gamemd 0x57DAF0 MapClass::RaiseConcreteBridgeEventsY(CellStruct) (?)
void MapClass::RaiseConcreteBridgeEventsY(CellStruct cell)
{
	CellStruct from;
	CellStruct to;
	BridgeExtent(ConcreteY, cell, &from, &to);
	RaiseBridgeEvents(from, to);
}

// gamemd 0x57BCF0 MapClass::DestroyWoodBridgeSectionX(CellStruct const *) (?)
bool MapClass::DestroyWoodBridgeSectionX(CellStruct const * cell)
{
	return DestroyBridgeSection(this, WoodX, cell, false);
}

// gamemd 0x57C2B0 MapClass::DestroyWoodBridgeSectionY(CellStruct const *) (?)
bool MapClass::DestroyWoodBridgeSectionY(CellStruct const * cell)
{
	return DestroyBridgeSection(this, WoodY, cell, false);
}

// gamemd 0x57CF60 MapClass::DestroyConcreteBridgeSectionX(CellStruct const *) (?)
bool MapClass::DestroyConcreteBridgeSectionX(CellStruct const * cell)
{
	return DestroyBridgeSection(this, ConcreteX, cell, false);
}

// gamemd 0x57D530 MapClass::DestroyConcreteBridgeSectionY(CellStruct const *) (?)
bool MapClass::DestroyConcreteBridgeSectionY(CellStruct const * cell)
{
	// Quirk kept: this one of the four always hands KillStranded true.
	return DestroyBridgeSection(this, ConcreteY, cell, true);
}

// gamemd 0x57BAA0 MapClass::DamageWoodBridge(CellStruct const *) (?)
bool MapClass::DamageWoodBridge(CellStruct const * cell)
{
	return DamageBridge(this, 0x4A, cell, false);
}

// gamemd 0x57CCF0 MapClass::DamageConcreteBridge(CellStruct const *) (?)
bool MapClass::DamageConcreteBridge(CellStruct const * cell)
{
	return DamageBridge(this, 0xCD, cell, true);
}

// gamemd 0x56EB80 MapClass::ReplaceTile(CellStruct const *, int, int, int, bool) (?)
void MapClass::ReplaceTile(CellStruct const * cell, int tile, int oldTile, int level, bool spreading)
{
	CellClass * const at = Instance.GetCellAt(*cell);
	if (!spreading) {
		// The cell's place on the screen is redrawn: 256 x 256 pixels
		// around it, lifted 15 pixels a level. (The original calls
		// through the view pointer unchecked; no view, no redraw.)
		if (TacticalClass::Instance != nullptr) { // 0x887324
			CoordStruct const centre{cell->X * 0x100 + 0x80, cell->Y * 0x100 + 0x80, 0};
			Point2D client;
			TacticalClass::Instance->CoordsToClient(&centre, &client);
			client.Y += at->Level * -15; // +0x11B
			TacticalClass::Instance->RegisterDirtyArea(RectangleStruct{client.X - 0x80, client.Y - 0x80, 0x100, 0x100}, false);
		}
		oldTile = at->IsoTileTypeIndex; // +0x38
		if (tile == oldTile) {
			return;
		}
	}
	if (at->IsoTileTypeIndex == tile) {
		return;
	}
	at->IsoTileTypeIndex = tile;
	at->RecalcAttributes(level);
	RadarClass::Instance.QueueCell(&at->MapCoords); // +0x24
	// Every neighbour that still has the old tile follows.
	for (int facing = 0; facing < 8; ++facing) {
		CellStruct const neighbour = Moved(*cell, Unsorted::AdjacentCell[facing], 1); // 0x89F688
		if (Instance.GetCellAt(neighbour)->IsoTileTypeIndex == oldTile) {
			ReplaceTile(&neighbour, tile, oldTile, level, true);
		}
	}
}

// gamemd 0x56E990 MapClass::SetTileFlag2000(CellStruct const *, bool, bool) (?)
void MapClass::SetTileFlag2000(CellStruct const * cell, bool value, bool spreading)
{
	CellClass * const at = Instance.GetCellAt(*cell);
	if (!spreading) {
		int const tile = at->IsoTileTypeIndex; // +0x38
		if (tile == 0xFFFF || tile == 0xFF) {
			return;
		}
		// The tile's cell must have flag 4. The original indexes the tile
		// types (0xA8ED2C) unchecked; a number outside them has no flag
		// here.
		if (tile < 0 || tile >= IsometricTileTypeClass::Array.Count
			|| !IsometricTileTypeClass::Array.Items[tile]->GetCellFlag4(static_cast<unsigned char>(at->SubTileIndex))) { // +0x11A
			return;
		}
		if (TacticalClass::Instance != nullptr) { // as in ReplaceTile
			CoordStruct const centre{cell->X * 0x100 + 0x80, cell->Y * 0x100 + 0x80, 0};
			Point2D client;
			TacticalClass::Instance->CoordsToClient(&centre, &client);
			client.Y += at->Level * -15;
			TacticalClass::Instance->RegisterDirtyArea(RectangleStruct{client.X - 0x80, client.Y - 0x80, 0x100, 0x100}, false);
		}
	}
	if (value == ((at->Flags >> 13 & 1) != 0)) { // +0x140
		return;
	}
	int const tile = at->IsoTileTypeIndex;
	at->Flags = (value ? 0x2000u : 0u) | (at->Flags & 0xFFFFDFFFu);
	RadarClass::Instance.QueueCell(&at->MapCoords);
	// Every neighbour on the same tile follows.
	for (int facing = 0; facing < 8; ++facing) {
		CellStruct const neighbour = Moved(*cell, Unsorted::AdjacentCell[facing], 1);
		if (Instance.GetCellAt(neighbour)->IsoTileTypeIndex == tile) {
			SetTileFlag2000(&neighbour, value, true);
		}
	}
}
