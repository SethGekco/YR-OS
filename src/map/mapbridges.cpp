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

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "library/alpha2.h"
#include "library/delta2.h"
#include "library/library.h"
#include "mapseed/mapseedrandom.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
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

// 1 / 0x7FFFFFFE as the executable holds it (0x7E3570).
constexpr double RandomScale = 4.656612877414201e-10;

// `base` moved by up to 25 leptons either way: a draw of 0 .. 0x7FFFFFFE
// as a fraction, less one half, times 50 (0x7E1738, 0x7E4F50), the int
// added on the FPU, then truncated (0x7C5F00).
int Jitter(Randomizer & random, int base)
{
	double const unit = FPU::Chop_Multiply(random.RandomRanged(0, 0x7FFFFFFE), RandomScale); // 0x65C7E0
	return FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Subtract(unit, 0.5), 50.0), base));
}

// An explosion over `cell`: its centre at its level (0xABDE88 a level),
// jittered in X, then Y; one of the rules' BridgeExplosions (+0x158),
// after 1 to 5 frames, once.
void ExplodeOver(CellClass const * cell)
{
	Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230, +0x218
	CoordStruct at{cell->MapCoords.X * 256 + 0x80, cell->MapCoords.Y * 256 + 0x80,
		cell->Level * MapClass::LevelHeight}; // +0x24; +0x11B
	at.X = Jitter(random, at.X);
	at.Y = Jitter(random, at.Y);
	RulesClass const & rules = *RulesClass::Instance; // 0x8871E0
	if constexpr (Fixes::Enabled) {
		// FIX MapBridgeNoExplosions (noted at DemolishWoodBridgeX): the executable draws an index
		// into an empty BridgeExplosions (RandomRanged(0, -1): 0 or -1) and reads the list there
		// (through its null storage, or a stale or foreign word, handed to AnimClass as the type);
		// this makes no explosion, as when the animation cannot be allocated.
		if (rules.BridgeExplosions.Count <= 0) { // +0x168
			return;
		}
	}
	if (GameNewWorks<AnimClass>) {
		// (operator new(0x1C8) comes first in the original; the two draws
		// follow it, only when it succeeded.)
		int const delay = random.RandomRanged(1, 5);
		int const pick = random.RandomRanged(0, rules.BridgeExplosions.Count - 1);
		GameNew<AnimClass>(rules.BridgeExplosions.Items[pick], at, delay, 1, 0x600u, 0, false); // +0x15C; 0x421EA0
	}
}

// The body of 0x575220, 0x575540, 0x575870 and 0x575BA0 (their
// disassembly compared: the same instructions with the overlay numbers
// and the direction changed). From the middle of the bridge through
// `cell`, four sections toward its longer side (higher coordinates when
// both are as long) are blown up: unless a section is gone already, an
// explosion over each of its three cells across; then it takes hits
// (Damage...Bridge) until one destroys it, three at most. The walk stops
// at the bridge's end. The zones are made afresh and the view's
// field_D7C set.
void DemolishBridge(MapClass * map, BridgeKind const & kind, CellStruct const * cell)
{
	auto const onBridge = [&kind](CellStruct const & at) {
		return kind.Has(MapClass::Instance.GetCellAt(at)->OverlayTypeIndex); // 0x5657A0; +0x44
	};
	CellStruct const along = kind.Along();
	// How many steps each way to the first cell off the bridge, toward
	// lower coordinates first.
	int behind = 0;
	CellStruct at = *cell;
	do {
		at = Moved(at, along, -1);
		++behind;
	} while (onBridge(at));
	int ahead = 0;
	at = *cell;
	do {
		at = Moved(at, along, 1);
		++ahead;
	} while (onBridge(at));
	int const step = ahead < behind ? -1 : 1;
	// The middle (the difference halved toward zero), in 16 bits.
	CellStruct cursor = Moved(*cell, along, -((behind - ahead) / 2));

	int sections = 4;
	while (sections > 0) {
		if (MapClass::Instance.GetCellAt(cursor)->OverlayTypeIndex != kind.Gone()) {
			for (int across = -1; across <= 1; ++across) {
				ExplodeOver(MapClass::Instance.GetCellAt(Moved(cursor, kind.Across(), across)));
			}
		}
		for (int tries = 0; tries < 3; ++tries) {
			bool const destroyed = kind.Base == 0xCD ? map->DamageConcreteBridge(&cursor) // 0x57CCF0
													 : map->DamageWoodBridge(&cursor);   // 0x57BAA0
			if (destroyed) {
				break;
			}
		}
		cursor = Moved(cursor, along, step);
		--sections;
		if (!onBridge(cursor)) {
			break;
		}
	}
	map->Update_Pathfinding_1(); // 0x56C510
	if constexpr (Fixes::Enabled) {
		// FIX MapBridgeNoView (noted at DemolishWoodBridgeX): the executable sets the view's flag
		// through TacticalClass::Instance unchecked (a fault without a view); this leaves it unset
		// then.
		if (TacticalClass::Instance != nullptr) { // 0x887324
			TacticalClass::Instance->field_D7C = true; // +0xD7C
		}
	} else {
		TacticalClass::Instance->field_D7C = true; // 0x887324, +0xD7C, unchecked
	}
}

// The search shared by 0x574780 and 0x5749C0 (DemolishBridgeAt) and by
// 0x57F200 and 0x57F440 (RestoreBridgeAt), the same instructions in the
// four but for the overlay numbers (0x83 apart) and the function called at
// the end. The overlay at `cell` says which way the bridge of the kind
// runs (`alongY`); the middle cell of the section across it is the cell
// after `cell` across when the one before has no bridge, else `cell` when
// the one two before has none, else the one before. False for a cell
// without an overlay of the kind.
bool SectionMiddle(int base, CellStruct const * cell, bool * alongY, CellStruct * middle)
{
	int const overlay = MapClass::Instance.GetCellAt(*cell)->OverlayTypeIndex; // +0x44
	auto const onBridge = [base](CellStruct const & at) {
		int const there = MapClass::Instance.GetCellAt(at)->OverlayTypeIndex;
		return there >= base && there <= base + 27;
	};
	if ((overlay >= base && overlay <= base + 8) || (overlay >= base + 18 && overlay <= base + 21) || overlay == base + 26) {
		// Along X: across is Y.
		*alongY = false;
		CellStruct const before{cell->X, static_cast<short>(cell->Y - 1)};
		if (!onBridge(before)) {
			*middle = CellStruct{cell->X, static_cast<short>(cell->Y + 1)};
		} else if (!onBridge(CellStruct{cell->X, static_cast<short>(cell->Y - 2)})) {
			*middle = *cell;
		} else {
			*middle = before;
		}
		return true;
	}
	if ((overlay >= base + 9 && overlay <= base + 17) || (overlay >= base + 22 && overlay <= base + 25)
		|| overlay == base + 27) {
		// Along Y: across is X.
		*alongY = true;
		if (!onBridge(CellStruct{static_cast<short>(cell->X - 1), cell->Y})) {
			*middle = CellStruct{static_cast<short>(cell->X + 1), cell->Y};
		} else if (!onBridge(CellStruct{static_cast<short>(cell->X - 2), cell->Y})) {
			*middle = *cell;
		} else {
			*middle = *cell - CellStruct{1, 0}; // 0x588C60
		}
		return true;
	}
	return false;
}

// The body of 0x574780 and 0x5749C0: the bridge whose overlay is at `cell`
// is demolished (DemolishBridge) from the middle cell of the section
// across it (SectionMiddle).
void DemolishBridgeAt(MapClass * map, int base, CellStruct const * cell)
{
	bool alongY = false;
	CellStruct middle{0, 0};
	if (!SectionMiddle(base, cell, &alongY, &middle)) {
		return;
	}
	if (base == 0xCD) {
		if (alongY) {
			map->DemolishConcreteBridgeY(&middle); // 0x575BA0
		} else {
			map->DemolishConcreteBridgeX(&middle); // 0x575870
		}
	} else if (alongY) {
		map->DemolishWoodBridgeY(&middle); // 0x575540
	} else {
		map->DemolishWoodBridgeX(&middle); // 0x575220
	}
}

// The body of 0x57F6A0, 0x57FBC0, 0x5800D0 and 0x580600 (their disassembly
// compared: the concrete ones are the wood ones with the overlay numbers
// 0x83 higher and IsOverlay205To232 for IsOverlay74To101; the X and Y ones
// differ in the direction, the switch and the registers only). The bridge
// through `cell` is made whole: from its first cell toward lower
// coordinates, each section's middle cell in turn while it has an overlay
// of the kind:
//   - a broken section (pictures 4 to 8) or a destroyed one takes one of
//     the four whole pictures, drawn from the map generator's random
//     numbers (0x598030, MapSeedRandomizer), and its three cells are added
//     to the cells to work out again (the rectangle union in line, with
//     its overshoot);
//   - a damaged end takes the whole end;
//   - anything else is left alone.
// A section that changed has its three cells take the picture, is redrawn,
// a destroyed one is queued on the radar (the cell, the one after across,
// the one before), and its cells are worked out afresh (RecalcAttributes)
// and cleared (KillStranded, false). At the end the zones are numbered anew
// when a section was mended and the cells worked out again.
void RestoreBridge(MapClass * map, BridgeKind const & kind, CellStruct const * cell)
{
	CellStruct const along = kind.Along();
	CellStruct const across = kind.Across();
	bool mended = false;               // [esp+0x13] / [esp+0x17]
	RectangleStruct cells{0, 0, 0, 0}; // [esp+0x1C] / [esp+0x18]

	// Back to the bridge's first cell. (Hazard kept in spirit: the walk
	// ends where the overlay is not the kind's, at the map's edge at the
	// latest, where the lookup answers the empty cell; here it also stops
	// after one turn of the 16-bit coordinate, as BridgeExtent.)
	CellStruct cursor = *cell;
	for (int steps = 0; steps < 0x10000; ++steps) {
		cursor = Moved(cursor, along, -1);
		if (!kind.Has(MapClass::Instance.GetCellAt(cursor)->OverlayTypeIndex)) { // 0x5657A0; +0x44
			break;
		}
	}
	cursor = Moved(cursor, along, 1);

	int const section = kind.Section();
	do {
		// The lookups in line, with the empty cell (0xABDC50) for a cell
		// off the map, as GetCellAt.
		CellClass * const centre = MapClass::Instance.GetCellAt(cursor);
		CellClass * const first = MapClass::Instance.GetCellAt(Moved(cursor, across, -1));
		CellClass * const second = MapClass::Instance.GetCellAt(Moved(cursor, across, 1));
		RectangleStruct const before = OverlayRect(centre, true);
		int const overlay = centre->OverlayTypeIndex; // +0x44

		int picture = overlay;
		if ((overlay >= section + 4 && overlay <= section + 8) || overlay == kind.Gone()) {
			picture = section + MapSeed_RandomRanged(0, 3); // 0x598030
			RectangleStruct const three = kind.AlongY
				? RectangleStruct{cursor.X - 1, cursor.Y, 3, 1}
				: RectangleStruct{cursor.X, cursor.Y - 1, 1, 3};
			RectangleStruct joined;
			Drawing::Union(&joined, cells, three); // in line
			cells = joined;
			mended = true;
		} else if (overlay == kind.End() || overlay == kind.End() + 1) {
			picture = kind.End();
		} else if (overlay == kind.End() + 2 || overlay == kind.End() + 3) {
			picture = kind.End() + 2;
		}

		if (picture != overlay) {
			centre->OverlayTypeIndex = picture;
			first->OverlayTypeIndex = picture;
			second->OverlayTypeIndex = picture;
			RedrawOverlay(before, OverlayRect(centre, true));
			if (overlay == kind.Gone()) {
				RadarClass::Instance.QueueCell(&cursor); // 0x6551C0
				CellStruct const after = cursor + across; // 0x42D510
				RadarClass::Instance.QueueCell(&after);
				CellStruct const previous = cursor - across; // 0x588C60
				RadarClass::Instance.QueueCell(&previous);
			}
			centre->RecalcAttributes(-1); // 0x47D2B0
			first->RecalcAttributes(-1);
			second->RecalcAttributes(-1);
			centre->KillStranded(false); // 0x487A10
			first->KillStranded(false);
			second->KillStranded(false);
		}
		cursor = Moved(cursor, along, 1);
	} while (kind.Base == 0xCD ? MapClass::IsOverlay205To232(cursor) : MapClass::IsOverlay74To101(cursor)); // 0x580B70, 0x580B20

	if (mended) {
		map->Update_Pathfinding_1(); // 0x56C510
	}
	if (cells.Width > 0 && cells.Height > 0) {
		map->Update_Pathfinding_In(cells); // 0x5868A0
	}
}

// The body of 0x57F200 and 0x57F440: the bridge whose overlay is at `cell`
// is made whole (RestoreBridge) from the middle cell of the section across
// it (SectionMiddle).
void RestoreBridgeAt(MapClass * map, int base, CellStruct const * cell)
{
	bool alongY = false;
	CellStruct middle{0, 0};
	if (!SectionMiddle(base, cell, &alongY, &middle)) {
		return;
	}
	if (base == 0xCD) {
		if (alongY) {
			map->RestoreConcreteBridgeY(&middle); // 0x580600
		} else {
			map->RestoreConcreteBridgeX(&middle); // 0x5800D0
		}
	} else if (alongY) {
		map->RestoreWoodBridgeY(&middle); // 0x57FBC0
	} else {
		map->RestoreWoodBridgeX(&middle); // 0x57F6A0
	}
}

// The body of 0x574000 and 0x574C20 (the same instructions but for the
// overlay numbers, the tile set and the low bridge function called).
void DestroyBridgeAt(MapClass * map, bool concrete, CellStruct const & cell)
{
	// A low bridge of the kind within two cells (by columns of X from the
	// west, each from the north): demolished.
	int const base = concrete ? 0xCD : 0x4A;
	for (int dx = -2; dx < 3; ++dx) {
		for (int dy = -2; dy < 3; ++dy) {
			CellStruct const at{static_cast<short>(cell.X + dx), static_cast<short>(cell.Y + dy)};
			int const overlay = MapClass::Instance.GetCellAt(at)->OverlayTypeIndex; // +0x44
			if (overlay >= base && overlay <= base + 27) {
				if (concrete) {
					map->DemolishConcreteBridge(&at); // 0x5749C0
				} else {
					map->DemolishWoodBridge(&at); // 0x574780
				}
				return;
			}
		}
	}

	// A high bridge: the cell when it is a bridge head or body (+0x140
	// 0x100, 0x400), else the first such cell up to three steps away in
	// the eight directions from the north round. None: nothing.
	unsigned const standing = static_cast<unsigned>(CellFlag::BridgeHead) | static_cast<unsigned>(CellFlag::BridgeBody);
	CellClass const * found = MapClass::Instance.GetCellAt(cell);
	if ((found->Flags & standing) == 0) {
		int direction = 0;
		for (int turn = 0; turn < 8; ++turn) {
			CellStruct at = cell;
			bool hit = false;
			for (int steps = 0; steps < 3 && !hit; ++steps) {
				at = Moved(at, Unsorted::AdjacentCell[direction], 1); // 0x89F688
				found = MapClass::Instance.GetCellAt(at);
				hit = (found->Flags & standing) != 0;
			}
			if (hit) {
				break;
			}
			direction = (direction + 1) & 7;
		}
	}
	unsigned const flags = found->Flags;
	if ((flags & standing) == 0) {
		return;
	}
	// Where the walk starts: a head's own cell when it is the owner cell
	// (0x80), else its owner cell's; on the body, up to four cells along
	// the bridge (direction 2, with 0x800 direction 4) to the first that is
	// not body, then two back.
	CellStruct start;
	if ((flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) {
		if ((flags & static_cast<unsigned>(CellFlag::BridgeOwner)) != 0) {
			start = found->MapCoords; // +0x24
		} else {
			if constexpr (Fixes::Enabled) {
				// FIX MapBridgeHeadNoOwner (noted at DestroyWoodBridgeAt): the executable reads the
				// owner cell's coordinates through a null BridgeOwnerCell (a fault); this leaves
				// such a head alone.
				if (found->BridgeOwnerCell == nullptr) { // +0x2C
					return;
				}
			}
			start = found->BridgeOwnerCell->MapCoords; // +0x2C, +0x24, unchecked
		}
	} else {
		int const ahead = (flags & static_cast<unsigned>(CellFlag::BridgeDir)) != 0 ? 4 : 2;
		CellStruct at = found->MapCoords;
		for (int tries = 0;;) {
			at = Moved(at, Unsorted::AdjacentCell[ahead], 1);
			if ((MapClass::Instance.GetCellAt(at)->Flags & static_cast<unsigned>(CellFlag::BridgeBody)) == 0) {
				break;
			}
			if (++tries >= 4) {
				return;
			}
		}
		start = Moved(at, Unsorted::AdjacentCell[(ahead - 4) & 7], 2);
	}

	// (A DynamicVectorClass is made here, empty, and given back at the
	// end; nothing uses it.)
	// From there toward the north (0x800: the west) while on the map
	// (MapCoordBounds) to the cell that starts the bridge (tile numbers
	// from the set: 0xAA0E28 concrete, 0xABAD1C wood). Not found: only the
	// zones are made afresh.
	int const walk = (flags & static_cast<unsigned>(CellFlag::BridgeDir)) != 0 ? 6 : 0;
	int set = concrete ? IsometricTileTypeClass::BridgeSet : IsometricTileTypeClass::WoodBridgeSet;
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 TrainBridgeSet (1.05): a rail bridge in hand
		// takes its own set.
		set = Library::Alpha2::Work_Set(concrete, set);
	}
	LTRBStruct const & bounds = map->MapCoordBounds; // +0x124
	auto const inside = [&bounds](CellStruct const & at) {
		return at.X >= bounds.Left && at.X <= bounds.Left + bounds.Right && at.Y >= bounds.Top
			&& at.Y <= bounds.Top + bounds.Bottom;
	};
	CellStruct cursor = start;
	bool started = false;
	while (inside(cursor)) {
		int const index = cursor.Y * 512 + cursor.X;
		// (The map's own cell list, +0x13C, read without a range check in
		// the original; the bounds keep it in range.)
		if (index >= 0 && index < 0x40000 && map->Cells.Items[index] != nullptr) {
			CellClass const * const there = MapClass::Instance.GetCellAt(cursor);
			if (MapClass::IsBridgeStartCell(there->IsoTileTypeIndex - set + 1, there)) { // +0x38; 0x5746C0
				started = true;
				break;
			}
		}
		cursor = Moved(cursor, Unsorted::AdjacentCell[walk], 1);
	}
	if (started) {
		// The start takes hits (DamageBridgeAt) until one counts, three at
		// most; then back along the bridge to the cell that ends it, while
		// on the map, and the cell before that takes hits the same way
		// (not for a tile number of -1).
		for (int tries = 0; tries < 3; ++tries) {
			if (map->DamageBridgeAt(&cursor)) { // 0x587180
				break;
			}
		}
		int const back = (walk - 4) & 7;
		CellStruct at = cursor;
		for (;;) {
			at = Moved(at, Unsorted::AdjacentCell[back], 1);
			CellClass const * const there = MapClass::Instance.GetCellAt(at);
			if (!inside(at)) {
				break;
			}
			int const tile = there->IsoTileTypeIndex - set + 1;
			if (MapClass::IsBridgeEndCell(tile, back, there)) { // 0x574600
				if (tile != -1) {
					CellStruct const end = Moved(at, Unsorted::AdjacentCell[(back - 4) & 7], 1);
					for (int tries = 0; tries < 3; ++tries) {
						if (map->DamageBridgeAt(&end)) {
							break;
						}
					}
				}
				break;
			}
		}
		// Quirk kept: the wood function too checks the bridges beside with
		// the concrete one's CollapseBridgeNear.
		map->CollapseBridgeNear(&cursor); // 0x576770
		if constexpr (Fixes::Enabled) {
			// FIX MapBridgeNoView (the flag through a null view).
			if (TacticalClass::Instance != nullptr) { // 0x887324
				TacticalClass::Instance->field_D7C = true; // +0xD7C
			}
		} else {
			TacticalClass::Instance->field_D7C = true; // 0x887324, +0xD7C, unchecked
		}
	}
	map->Update_Pathfinding_1(); // 0x56C510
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
	// The walk ends when both coordinates are the far end's. Quirk kept:
	// down a column whose two ends are not in one column it never arrives
	// (Y goes on, wrapping its 16 bits, and the walk never ends).
	auto const arrived = [&from, &to, alongX]() {
		if constexpr (Fixes::Enabled) {
			// FIX MapBridgeEventsColumnEnd: the executable compares both
			// coordinates, so a column walk between ends in different
			// columns never ends (a hang); this ends it at the far end's Y.
			if (!alongX) {
				return from.Y == to.Y;
			}
		}
		return from.X == to.X && from.Y == to.Y;
	};
	while (!arrived()) {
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

// gamemd 0x575220 MapClass::DemolishWoodBridgeX(CellStruct const *) (?)
void MapClass::DemolishWoodBridgeX(CellStruct const * cell)
{
	// FIX MapBridgeNoView: in DemolishBridge, the executable sets the view's
	// flag through TacticalClass::Instance unchecked (a fault without a view);
	// this leaves it unset then.
	// FIX MapBridgeNoExplosions: in ExplodeOver, the executable draws an index
	// into an empty BridgeExplosions (RandomRanged(0, -1): 0 or -1) and reads
	// the list there (through its null storage, or a stale or foreign word,
	// handed to AnimClass as the type); this makes no explosion, as when the
	// animation cannot be allocated.
	DemolishBridge(this, WoodX, cell);
}

// gamemd 0x575540 MapClass::DemolishWoodBridgeY(CellStruct const *) (?)
void MapClass::DemolishWoodBridgeY(CellStruct const * cell)
{
	DemolishBridge(this, WoodY, cell);
}

// gamemd 0x575870 MapClass::DemolishConcreteBridgeX(CellStruct const *) (?)
void MapClass::DemolishConcreteBridgeX(CellStruct const * cell)
{
	DemolishBridge(this, ConcreteX, cell);
}

// gamemd 0x575BA0 MapClass::DemolishConcreteBridgeY(CellStruct const *) (?)
void MapClass::DemolishConcreteBridgeY(CellStruct const * cell)
{
	DemolishBridge(this, ConcreteY, cell);
}

// gamemd 0x574780 MapClass::DemolishWoodBridge(CellStruct const *) (?)
void MapClass::DemolishWoodBridge(CellStruct const * cell)
{
	DemolishBridgeAt(this, 0x4A, cell);
}

// gamemd 0x5749C0 MapClass::DemolishConcreteBridge(CellStruct const *) (?)
void MapClass::DemolishConcreteBridge(CellStruct const * cell)
{
	DemolishBridgeAt(this, 0xCD, cell);
}

// gamemd 0x57F6A0 MapClass::RestoreWoodBridgeX(CellStruct const *) (?)
void MapClass::RestoreWoodBridgeX(CellStruct const * cell)
{
	RestoreBridge(this, WoodX, cell);
}

// gamemd 0x57FBC0 MapClass::RestoreWoodBridgeY(CellStruct const *) (?)
void MapClass::RestoreWoodBridgeY(CellStruct const * cell)
{
	RestoreBridge(this, WoodY, cell);
}

// gamemd 0x5800D0 MapClass::RestoreConcreteBridgeX(CellStruct const *) (?)
void MapClass::RestoreConcreteBridgeX(CellStruct const * cell)
{
	RestoreBridge(this, ConcreteX, cell);
}

// gamemd 0x580600 MapClass::RestoreConcreteBridgeY(CellStruct const *) (?)
void MapClass::RestoreConcreteBridgeY(CellStruct const * cell)
{
	RestoreBridge(this, ConcreteY, cell);
}

// gamemd 0x57F200 MapClass::RestoreWoodBridge(CellStruct const *) (?)
void MapClass::RestoreWoodBridge(CellStruct const * cell)
{
	RestoreBridgeAt(this, 0x4A, cell);
}

// gamemd 0x57F440 MapClass::RestoreConcreteBridge(CellStruct const *) (?)
void MapClass::RestoreConcreteBridge(CellStruct const * cell)
{
	RestoreBridgeAt(this, 0xCD, cell);
}

// gamemd 0x574C20 MapClass::DestroyWoodBridgeAt(CellStruct const &)
void MapClass::DestroyWoodBridgeAt(CellStruct const & cell)
{
	// FIX MapBridgeHeadNoOwner: in DestroyBridgeAt, the executable reads the
	// owner cell's coordinates through a null BridgeOwnerCell (a fault); this
	// leaves such a head alone.
	DestroyBridgeAt(this, false, cell);
}

// gamemd 0x574000 MapClass::DestroyConcreteBridgeAt(CellStruct const &)
void MapClass::DestroyConcreteBridgeAt(CellStruct const & cell)
{
	DestroyBridgeAt(this, true, cell);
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
		// LIBRARY Delta2 (Phobos 0.2): a tile index of 255 is a tile.
		if (Library::Points ? Library::Delta2::No_Bridge_Tile(tile) : (tile == 0xFFFF || tile == 0xFF)) {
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

namespace {

// The animation type with the ID `id`. The original reads
// AnimTypeClass::Array's entry at FindIndex's answer unchecked: a name no
// type has (-1) reads the word before the array (memory-unsafe); null here.
AnimTypeClass * Debris(char const * id)
{
	int const index = AnimTypeClass::FindIndex(id); // 0x427CB0
	return index >= 0 && index < AnimTypeClass::ArrayCount ? AnimTypeClass::ArrayItems[index] : nullptr; // 0x8B4154
}

// Where a cell's centre shows in the tactical view, at its ground height.
Point2D ClientOf(CellStruct const & cell)
{
	CellClass const * const under = MapClass::Instance.GetCellAt(cell); // the global map's cells (0x87F924)
	CoordStruct const centre{cell.X * 256 + 128, cell.Y * 256 + 128, under->Level * MapClass::LevelHeight}; // +0x11B; 0xABDE88
	Point2D client;
	TacticalClass::Instance->CoordsToClient(&centre, &client); // 0x887324; 0x6D2140
	return client;
}

} // namespace

// gamemd 0x581140 MapClass::DestroyCliff(CellClass *)
void MapClass::DestroyCliff(CellClass * cell)
{
	// The two destroyable cliffs: the first tile is 6 cells across, the
	// second 4; the cell's number in its tile (+0x11A, unsigned) finds the
	// tile's first cell. Any other tile is left alone.
	int const tile = cell->IsoTileTypeIndex; // +0x38
	int const cliffs = IsometricTileTypeClass::DestroyableCliffs; // 0xABC2C8
	bool across;
	if (tile == cliffs) {
		across = true;
	} else if (tile == cliffs + 1) {
		across = false;
	} else {
		return;
	}
	int const subTile = static_cast<unsigned char>(cell->SubTileIndex);
	int const width = across ? 6 : 4;
	CellStruct const origin{static_cast<short>(cell->MapCoords.X - subTile % width),
		static_cast<short>(cell->MapCoords.Y - subTile / width)}; // +0x24, +0x26
	CoordStruct const originCentre{origin.X * 256 + 128, origin.Y * 256 + 128, 0};
	IsometricTileTypeClass * const cliff = IsometricTileTypeClass::Array.Items[tile]; // 0xA8ED2C

	// The cliff's cells are lifted: an object of the cliff tile, set at
	// the tile's first cell and called on the map, is taken off it (Mark
	// Up) and deleted. The object is used unchecked (only the delete is
	// guarded): through null when its allocation fails (a fault).
	ObjectClass * const lifted = cliff->CreateObject(nullptr); // slot 35
	bool made = true;
	if constexpr (Fixes::Enabled) {
		// FIX CliffLiftNoObject: the executable uses the cliff tile's new
		// object unchecked, through null when its allocation fails (a
		// fault); this lifts nothing then.
		made = lifted != nullptr;
	}
	if (made) {
		lifted->SetLocation(originCentre); // slot 109
		lifted->InLimbo = false;           // +0x81
		lifted->IsOnMap = true;            // +0x74
		lifted->Mark(MarkType::Up);        // slot 73
		if (lifted != nullptr) {
			delete lifted; // slot 8 with 1
		}
	}

	// The slope that takes its place, two pieces of the SlopeSetPieces set:
	// for the wide cliff pieces 0 and 1 (the second three cells east), for
	// the other pieces 3 and 2 (the second three cells south). The pieces
	// are put down unchecked: through null when an allocation fails (a
	// fault).
	int const pieces = IsometricTileTypeClass::SlopeSetPieces; // 0xABC1F8
	CellStruct const second = across ? CellStruct{static_cast<short>(origin.X + 3), origin.Y}
		: CellStruct{origin.X, static_cast<short>(origin.Y + 3)};
	ObjectClass * const firstPiece = IsometricTileTypeClass::Array.Items[pieces + (across ? 0 : 3)]->CreateObject(nullptr);
	bool firstMade = true;
	if constexpr (Fixes::Enabled) {
		// FIX CliffSlopeNoObject: the executable puts the slope's two new
		// pieces down unchecked, through null when an allocation fails (a
		// fault); this puts down only the pieces made.
		firstMade = firstPiece != nullptr;
	}
	if (firstMade) {
		firstPiece->Unlimbo(originCentre, static_cast<DirType>(0)); // slot 54
	}
	ObjectClass * const secondPiece = IsometricTileTypeClass::Array.Items[pieces + (across ? 1 : 2)]->CreateObject(nullptr);
	if (!Fixes::Enabled || secondPiece != nullptr) {
		secondPiece->Unlimbo(CoordStruct{second.X * 256 + 128, second.Y * 256 + 128, 0}, static_cast<DirType>(0));
	}
	Update_Pathfinding_1(); // 0x56C510

	// Over the cliff tile's cells (those its file has a picture for, inside
	// the usable area): three passes, as the original. The tile file is
	// read unchecked there; a type without one has no cells here.
	IsoTileFile const * const file = cliff->GetTileFile(); // slot 39
	auto const each = [&](auto && visit) {
		if (file == nullptr) {
			return;
		}
		for (int row = 0; row < cliff->CellsDown; ++row) { // +0x2E8, read each time
			for (int column = 0; column < cliff->CellsAcross; ++column) { // +0x2E4, read each time
				CellStruct const at{static_cast<short>(origin.X + column), static_cast<short>(origin.Y + row)};
				if (file->Cell(cliff->CellsAcross * row + column) != nullptr && IsWithinUsableArea(at, true)) { // 0x578460
					visit(at);
				}
			}
		}
	};
	// The index into the level/passability entries: the wide cliff asks
	// the clamping lookup (0x56D3F0), the other the unchecked one
	// (0x56D430) and clamps it inline, to the same answer.
	auto const entry = [&](CellStruct const & at) -> LevelAndPassabilityStruct2 & {
		int index;
		if (across) {
			index = GetLevelAndPassabilityIndex(at);
		} else {
			index = GetLevelAndPassabilityIndexUnchecked(at);
			if (index < 0) {
				index = 0;
			} else if (index >= ValidMapCellCount) { // +0x6C
				index = ValidMapCellCount - 1;
			}
		}
		return LevelAndPassabilityStruct2pointer_70[index]; // +0x70, 10 bytes each
	};
	// 1. Each cell's entry loses its subzone at level 0 and the cell's
	// attributes are worked out anew.
	each([&](CellStruct const & at) {
		entry(at).word_0[0] = 0;
		Instance.GetCellAt(at)->RecalcAttributes(-1); // 0x47D2B0
	});
	// 2. The subzones around each cell still without one are worked out.
	each([&](CellStruct const & at) {
		if (entry(at).word_0[0] == 0) {
			RecalculateSubZones(at); // 0x584550
		}
	});
	// 3. Nothing aims at the cell any more, and the radar redraws it.
	each([&](CellStruct const & at) {
		TechnoClass::BecomeUntargetable(Instance.GetCellAt(at)); // 0x70D4A0
		RadarClass::Instance.QueueCell(&at); // 0x87F7E8; 0x6551C0
	});

	// The screen around the tile is redrawn: from its first cell to the
	// cell five along and three across (wide: 5 east, 3 south; the other:
	// 3 east, 5 south), with 120 pixels to the side and 60 above.
	CellStruct const corner = across ? CellStruct{static_cast<short>(origin.X + 5), static_cast<short>(origin.Y + 3)}
		: CellStruct{static_cast<short>(origin.X + 3), static_cast<short>(origin.Y + 5)};
	Point2D const first = ClientOf(origin);
	Point2D const last = ClientOf(corner);
	// The wide cliff runs right and down from its first cell on the
	// screen; the other runs left and down.
	Point2D const & left = across ? first : last;
	Point2D const & right = across ? last : first;
	TacticalClass::Instance->RegisterDirtyArea(RectangleStruct{left.X - 120, first.Y - 60, right.X - left.X + 240,
		last.Y - first.Y + 120}, false); // 0x6D2790

	// Dust over the slope: two animations a cell, each one of XGRYMED1,
	// XGRYMED2 and XGRYSML1 at random, up to 12 leptons off the cell's
	// centre across and 8 down, at the cell's height, after 0 to 2 frames.
	// The original makes the three draws after the type's only for a block
	// operator new gave (an AnimClass of 0x1C8 bytes).
	AnimTypeClass * const kinds[3] = {Debris("XGRYMED1"), Debris("XGRYMED2"), Debris("XGRYSML1")}; // 0x82ADC0, 0x82ADB4, 0x82ADA8
	Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230; +0x218
	int const columns = across ? 5 : 3;
	int const rows = across ? 3 : 5;
	for (int y = origin.Y; y < origin.Y + rows; ++y) {
		for (int x = origin.X; x < origin.X + columns; ++x) {
			for (int k = 0; k < 2; ++k) {
				AnimTypeClass * const kind = kinds[random.RandomRanged(0, 2)]; // 0x65C7E0
				if (GameNewWorks<AnimClass>) {
					int const down8 = random.RandomRanged(-8, 8);
					int const across12 = random.RandomRanged(-12, 12);
					CellClass const * const under = Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
					CoordStruct const at{x * 256 + 128 + across12, y * 256 + 128 + down8, under->Level * LevelHeight};
					int const delay = random.RandomRanged(0, 2);
					GameNew<AnimClass>(kind, at, delay, 1, 0x600u, 0, false); // 0x421EA0
				}
			}
		}
	}
}
