// MapClass: the shroud and the whole-map passes the map actions run.

#include "map/mapclass.h"

#include "anim/animclass.h"
#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "map/cellspread.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "smudge/smudgetypeclass.h"
#include "tactical/tacticalclass.h"
#include "trigger/tagclass.h"

namespace {

// A lepton position's cell part, divided by 256 toward zero.
short CellPart(int leptons)
{
	return static_cast<short>(leptons / 256);
}

} // namespace

// gamemd 0x567F70 MapClass::ReshroudArea(CoordStruct *, int) (?)
void MapClass::ReshroudArea(CoordStruct const * coords, int radius)
{
	// The position is moved back by its height as the screen shows it:
	// AdjustForZ(Z) / -30 cells (toward zero, the 0x77777777 multiply) in
	// both X and Y.
	int x = coords->X;
	int y = coords->Y;
	x += TacticalClass::AdjustForZ(coords->Z) / -30 * 0x100; // 0x6D20E0
	y += TacticalClass::AdjustForZ(coords->Z) / -30 * 0x100;
	short const cellX = CellPart(x);
	short const cellY = CellPart(y);
	int const reach = (radius + 1) * (radius + 1);
	for (int dx = -2 - radius; dx < radius + 2; ++dx) {
		for (int dy = -2 - radius; dy < radius + 2; ++dy) {
			if (dy * dy + dx * dx >= reach) {
				continue;
			}
			CellStruct const at{static_cast<short>(cellX + dx), static_cast<short>(cellY + dy)};
			// The global map's cells (0x87F924), not `this`.
			CellClass * cell = Instance.GetCellAt(at);
			if (cell->ShroudCounter != 0) { // +0x130
				continue;
			}
			// A cell no gap generator covers is covered once more and is
			// neither mapped nor free of fog any more.
			cell->ShroudCounter = 1;
			cell->AltFlags &= ~static_cast<unsigned>(AltCellFlag::Mapped); // +0x12C
			cell->AltFlags &= ~static_cast<unsigned>(AltCellFlag::NoFog);
		}
	}
}

// gamemd 0x568140 MapClass::UnshroudArea(CoordStruct *, int) (?)
void MapClass::UnshroudArea(CoordStruct const * coords, int radius)
{
	// The same circle as ReshroudArea's (moved back by the screen height,
	// AdjustForZ(Z) / -30 cells, asked twice).
	int x = coords->X;
	int y = coords->Y;
	x += TacticalClass::AdjustForZ(coords->Z) / -30 * 0x100; // 0x6D20E0
	y += TacticalClass::AdjustForZ(coords->Z) / -30 * 0x100;
	short const cellX = CellPart(x);
	short const cellY = CellPart(y);
	int const reach = (radius + 1) * (radius + 1);
	for (int dx = -2 - radius; dx < radius + 2; ++dx) {
		for (int dy = -2 - radius; dy < radius + 2; ++dy) {
			if (dy * dy + dx * dx >= reach) {
				continue;
			}
			CellStruct const at{static_cast<short>(cellX + dx), static_cast<short>(cellY + dy)};
			// The global map's cells (0x87F924), looked up anew for each of
			// the four writes (InvalidCell takes them off the map).
			Instance.GetCellAt(at)->ShroudCounter = 0;         // +0x130
			Instance.GetCellAt(at)->GapsCoveringThisCell = 0;  // +0x134
			Instance.GetCellAt(at)->AltFlags |= static_cast<unsigned>(AltCellFlag::NoFog);  // +0x12C
			Instance.GetCellAt(at)->AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
		}
	}
}

// gamemd 0x577C90 MapClass::ReshroudMap(HouseClass *) (?)
void MapClass::ReshroudMap(HouseClass * house)
{
	if (house != nullptr) {
		HouseClass::ArrayItems[house->ArrayIndex]->MapIsClear = false; // 0xA8022C; +0x241
	}
	// Only the player's map (or, with no house, the map anyway: the
	// executable prints a compiled-out complaint, 0x4068E0, and goes on).
	if (house != nullptr && house != HouseClass::CurrentPlayer) {
		return;
	}
	DisplayClass::Instance.RemoveAllSight(false, false); // 0x4ADEE0 on 0x87F7E8
	CellIteratorReset(); // in line
	for (CellClass * cell = CellIteratorNext(); cell != nullptr; cell = CellIteratorNext()) {
		cell->IncreaseShroudCounter(); // 0x487690
		if (cell->ShroudCounter >= 0) { // +0x130
			cell->AltFlags &= ~(static_cast<unsigned>(AltCellFlag::Mapped) | static_cast<unsigned>(AltCellFlag::NoFog)); // +0x12C, & ~0x18
			cell->Flags &= ~(static_cast<unsigned>(CellFlag::CenterRevealed) | static_cast<unsigned>(CellFlag::EdgeRevealed)); // +0x140, low byte & 0xFC
		}
	}
	DisplayClass::Instance.UpdateAllSight(false, false); // 0x4ADCD0
	// The player is read unchecked, as in the executable.
	HouseClass::CurrentPlayer->Visionary = 0; // 0xA83D4C; +0x240
	RadarClass::Instance.sub_657CE0();
	RedrawSidebar(2); // slot 14
}

// gamemd 0x577AB0 MapClass::Reshroud(HouseClass*)
void MapClass::Reshroud(HouseClass * house)
{
	if (house != nullptr) {
		HouseClass::ArrayItems[house->ArrayIndex]->MapIsClear = false; // 0xA8022C; +0x241
	}
	// Only the player's map (or, with no house, the map anyway: the
	// executable prints a compiled-out complaint, 0x4068E0, and goes on).
	if (house != nullptr && house != HouseClass::CurrentPlayer) {
		return;
	}
	DisplayClass::Instance.RemoveAllSight(false, false); // 0x4ADEE0
	CellIteratorReset(); // in line, on this map
	for (CellClass * cell = CellIteratorNext(); cell != nullptr; cell = CellIteratorNext()) { // 0x578290
		cell->AltFlags &= ~(static_cast<unsigned>(AltCellFlag::Mapped) | static_cast<unsigned>(AltCellFlag::NoFog)); // +0x12C, & ~0x18
		cell->ShroudCounter = 1;         // +0x130
		cell->GapsCoveringThisCell = 0;  // +0x134
		cell->Flags &= ~(static_cast<unsigned>(CellFlag::CenterRevealed) | static_cast<unsigned>(CellFlag::EdgeRevealed)); // +0x140, & ~3
	}
	DisplayClass::Instance.UpdateAllSight(false, false); // 0x4ADCD0
	// The player is read unchecked, as in the executable.
	HouseClass::CurrentPlayer->Visionary = 0; // 0xA83D4C; +0x240
	RadarClass::Instance.sub_657CE0();
	RedrawSidebar(2); // slot 14
}

// gamemd 0x577D90 MapClass::Reveal(HouseClass*)
void MapClass::Reveal(HouseClass * house)
{
	if (house != nullptr) {
		HouseClass::ArrayItems[house->ArrayIndex]->MapIsClear = true; // 0xA8022C; +0x241
	}
	// As in Reshroud: only for the player, or anyway without a house.
	if (house != nullptr && house != HouseClass::CurrentPlayer) {
		return;
	}
	// A network game (3 or 4) whose mode does not answer its slot 1 (only
	// the cooperative mode does; RevealArea2's test) keeps three cells
	// covered.
	int const mode = SessionClass::Instance.GameMode; // 0xA8B238
	bool const keep = (mode == 3 || mode == 4) && SessionClass::Instance.MPGameMode != nullptr // 0xA8B23C
		&& !SessionClass::Instance.MPGameMode->vt_entry_04();
	// The player is read unchecked, as in the executable.
	if (HouseClass::CurrentPlayer->Visionary != 0) { // +0x240
		return;
	}
	DisplayClass::Instance.RemoveAllSight(false, false); // 0x4ADEE0
	HouseClass::CurrentPlayer->Visionary = 1;
	int const width = MapRect.Width;   // +0xF4
	int const height = MapRect.Height; // +0xF8
	// The walk runs over the global map (its fields at 0x87F8DC on),
	// the kept cells are this map's.
	Instance.CellIteratorReset(); // in line
	for (CellClass * cell = Instance.CellIteratorNext(); cell != nullptr; cell = Instance.CellIteratorNext()) { // 0x578290
		int const x = cell->MapCoords.X; // +0x24
		int const y = cell->MapCoords.Y; // +0x26
		if (keep && ((x == 7 && y == width + 5) || (x == 13 && y == width + 11)
			|| (x == height + 13 && y == width - 15 + height))) {
			continue;
		}
		cell->ShroudCounter = 0;         // +0x130
		cell->GapsCoveringThisCell = 0;  // +0x134
		cell->AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped) | static_cast<unsigned>(AltCellFlag::NoFog); // +0x12C, | 0x18
		cell->Flags |= static_cast<unsigned>(CellFlag::CenterRevealed) | static_cast<unsigned>(CellFlag::EdgeRevealed); // +0x140, | 3
	}
	DisplayClass::Instance.UpdateAllSight(false, false); // 0x4ADCD0
	RadarClass::Instance.sub_657CE0();
	RedrawSidebar(2); // 0x4F42F0, called directly
}

// gamemd 0x577BB0 MapClass::ResetShroud(HouseClass *) (?)
void MapClass::ResetShroud(HouseClass * house)
{
	if (house != nullptr) {
		HouseClass::ArrayItems[house->ArrayIndex]->MapIsClear = false; // 0xA8022C; +0x241
	}
	// As in Reshroud: only for the player, or anyway without a house (the
	// compiled-out complaint 0x4068E0, "We tried to reset the shroud
	// without an owner", is dropped).
	if (house != nullptr && house != HouseClass::CurrentPlayer) {
		return;
	}
	// Unlike Reshroud, sight is neither taken back nor given again and the
	// counters stay: only the flags go.
	CellIteratorReset(); // in line, on this map
	for (CellClass * cell = CellIteratorNext(); cell != nullptr; cell = CellIteratorNext()) { // 0x578290
		cell->AltFlags &= ~(static_cast<unsigned>(AltCellFlag::Mapped) | static_cast<unsigned>(AltCellFlag::NoFog)); // +0x12C, & ~0x18
		cell->Flags &= ~(static_cast<unsigned>(CellFlag::CenterRevealed) | static_cast<unsigned>(CellFlag::EdgeRevealed)); // +0x140, & ~3
	}
	DisplayClass::Instance.SeeGroundObjects(false, 0); // 0x4ADFF0
	// The player is read unchecked, as in the executable.
	HouseClass::CurrentPlayer->Visionary = 0; // 0xA83D4C; +0x240
	RadarClass::Instance.sub_657CE0();
	RedrawSidebar(2); // slot 14
}

// gamemd 0x577F30 MapClass::ClearShroud(HouseClass *) (?)
void MapClass::ClearShroud(HouseClass * house)
{
	if (house != nullptr) {
		HouseClass::ArrayItems[house->ArrayIndex]->MapIsClear = true; // 0xA8022C; +0x241
	}
	// As in Reveal: only for the player, or anyway without a house (the
	// compiled-out complaint 0x4068E0, "We tried to clear the shroud
	// without an owner", is dropped).
	if (house != nullptr && house != HouseClass::CurrentPlayer) {
		return;
	}
	// A network game (3 or 4) whose mode does not answer its slot 1 keeps
	// three cells covered, as in Reveal.
	int const mode = SessionClass::Instance.GameMode; // 0xA8B238
	bool const keep = (mode == 3 || mode == 4) && SessionClass::Instance.MPGameMode != nullptr // 0xA8B23C
		&& !SessionClass::Instance.MPGameMode->vt_entry_04();
	// The player is read unchecked; once Visionary nothing more happens.
	if (HouseClass::CurrentPlayer->Visionary != 0) { // +0x240
		return;
	}
	HouseClass::CurrentPlayer->Visionary = 1;
	// The walk runs over the global map (its fields at 0x87F8DC on), the
	// kept cells are this map's (+0xF4 and +0xF8 read for each cell).
	Instance.CellIteratorReset(); // in line
	for (CellClass * cell = Instance.CellIteratorNext(); cell != nullptr; cell = Instance.CellIteratorNext()) { // 0x578290
		int const x = cell->MapCoords.X; // +0x24
		int const y = cell->MapCoords.Y; // +0x26
		if (keep && ((x == 7 && y == MapRect.Width + 5) || (x == 13 && y == MapRect.Width + 11)
			|| (x == MapRect.Height + 13 && y == MapRect.Width - 15 + MapRect.Height))) {
			continue;
		}
		// Each cell is mapped for the player through the display's slot 39.
		DisplayClass::Instance.MapCellVisibility(&cell->MapCoords, HouseClass::CurrentPlayer); // 0x4AA050
	}
	RadarClass::Instance.sub_657CE0();
	Instance.RedrawSidebar(1); // 0x4F42F0 on the global map
}

// gamemd 0x567370 MapClass::RevealArea1_Through_Radar(int, int, CoordStruct const *, int, HouseClass *, bool, bool, bool, bool) (?)
void MapClass::RevealArea1_Through_Radar(int unused1, int unused2, CoordStruct const * coords, int radius,
	HouseClass * house, bool outerRingsOnly, bool noUnshroud, bool fogOnly, bool heightCheck)
{
	static_cast<void>(unused1);
	static_cast<void>(unused2);
	RevealArea1(coords, radius, house, outerRingsOnly, noUnshroud, fogOnly, heightCheck, true); // 0x5673A0
}

// gamemd 0x5673A0 MapClass::RevealArea1(CoordStruct *, int, HouseClass *, CellStruct, BYTE, BYTE, BYTE, BYTE)
void MapClass::RevealArea1(CoordStruct const * coords, int radius, HouseClass * house, bool outerRingsOnly,
	bool noUnshroud, bool fogOnly, bool heightCheck, bool throughRadar)
{
	// RevealArea2's walk (0x5678E0) instruction for instruction up to what
	// is done to each cell; then the shroud pictures around the centre are
	// worked out again (RevealArea3).
	int const level = coords->Z / LevelHeight; // 0xABDE88

	// The centre: one cell down the screen for every 30 pixels the height
	// lifts the point (toward zero; AdjustForZ asked once per axis). The
	// moved position is what RevealArea3 gets at the end.
	CoordStruct moved = *coords;
	moved.X += (TacticalClass::AdjustForZ(coords->Z) / -30) * 256; // 0x6D20E0
	moved.Y += (TacticalClass::AdjustForZ(coords->Z) / -30) * 256;
	CellStruct const centre{static_cast<short>(moved.X / 256), static_cast<short>(moved.Y / 256)};
	CellStruct const real{static_cast<short>(coords->X / 256), static_cast<short>(coords->Y / 256)};
	CellStruct const shift{static_cast<short>(centre.X - real.X - 2), static_cast<short>(centre.Y - real.Y - 2)};

	// CoordinatesLegal in line, on this map's rectangle.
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

	int count = Library::Points ? Library::Gamma6::Spread_Count(radius, 10) : CellSpread::NumCells[radius]; // 0x7ED3D0
	CellStruct const * offsets = Library::Points ? Library::Gamma6::Spread_Table(radius, 10) : Unsorted::CellSpreadTable;      // 0xABD490
	CellStruct const * steps = Library::Points ? Library::Gamma6::Spread_Steps(radius, 10) : Unsorted::CellSpreadInwardStep;   // 0xABCF60
	if (!RulesClass::Instance->RevealByHeight && outerRingsOnly && radius > 2) { // +0x17EE
		int const skip = Library::Points ? Library::Gamma6::Spread_Count(radius - 3, 10) : CellSpread::NumCells[radius - 3];
		count -= skip;
		offsets += skip;
		steps += skip;
	}

	HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	if (house != nullptr && player != nullptr && house != player) {
		if ((house->RadarVisibleTo & (1u << (player->Type->ArrayIndex & 0x1F))) != 0) { // +0x54E4; +0x34, +0xB8
			house = player;
		}
		if (house != player && house->IsAlliedWith(player) && RulesClass::Instance->AllyReveal) { // 0x4F9A50; +0x17E7
			house = player;
		}
	}
	if (house != player) {
		return;
	}

	// A LAN or internet game whose mode does not answer slot 1 (the flag
	// is kept in the outerRingsOnly argument's slot).
	bool online = false;
	if ((SessionClass::Instance.GameMode == 3 || SessionClass::Instance.GameMode == 4)
		&& SessionClass::Instance.MPGameMode != nullptr) {
		online = !SessionClass::Instance.MPGameMode->vt_entry_04();
	}

	for (; count != 0; --count, ++offsets, ++steps) {
		CellStruct cell{static_cast<short>(centre.X + offsets->X), static_cast<short>(centre.Y + offsets->Y)};
		if (!CoordinatesLegal(cell)) {
			continue;
		}
		int const across = cell.X - centre.X;
		if ((across < 0 ? -across : across) > radius) {
			continue;
		}
		// The distance in whole cells, cut to 16 bits (sqrt, then _ftol).
		short const dx = static_cast<short>(cell.X - centre.X);
		short const dy = static_cast<short>(cell.Y - centre.Y);
		short const distance = static_cast<short>(FPU::Ftol(Math::sqrt(
			static_cast<double>(dy) * static_cast<double>(dy) + static_cast<double>(dx) * static_cast<double>(dx))));
		if (distance > (Library::Points ? Library::Gamma6::Sight_Circle(radius) : radius)) { // LIBRARY Gamma6 (Ares 0.6)
			continue;
		}

		CellClass * const target = GetCellAt(cell); // in line, this map's cells (+0x13C)

		if (heightCheck && RulesClass::Instance->RevealByHeight) {
			// The cell one step toward the centre, taken back by `shift`,
			// on the global map (0x87F924).
			CellStruct const inward{static_cast<short>(steps->X + (cell.X - shift.X)),
				static_cast<short>(steps->Y + (cell.Y - shift.Y))};
			if (Instance.GetCellAt(inward)->Level > level + 3) { // +0x11B
				continue;
			}
		}

		int const mapX = target->MapCoords.X; // +0x24
		int const mapY = target->MapCoords.Y; // +0x26
		target->Flags &= ~static_cast<unsigned>(CellFlag::IsPlot); // +0x140, & ~0x40

		if (online) {
			// Quirk, as in RevealArea2: three fixed cells are never
			// uncovered in such a game.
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

		unsigned const flags = target->Flags;
		unsigned const alt = target->AltFlags; // +0x12C
		bool const centreAndEdge = (flags & static_cast<unsigned>(CellFlag::CenterRevealed)) != 0
			&& (flags & static_cast<unsigned>(CellFlag::EdgeRevealed)) != 0;
		if (fogOnly) {
			// Only a mapped cell not yet revealed all over loses its fog.
			if (!centreAndEdge && (alt & static_cast<unsigned>(AltCellFlag::Mapped)) != 0) {
				DisplayClass::Instance.MapCellFoggedness(&cell, house); // 0x4A9DD0 on 0x87F7E8
			}
			continue;
		}
		// A cell mapped, free of fog and revealed all over is left; so is
		// every cell with noUnshroud.
		if ((alt & static_cast<unsigned>(AltCellFlag::Mapped)) != 0 && (alt & static_cast<unsigned>(AltCellFlag::NoFog)) != 0
			&& centreAndEdge) {
			continue;
		}
		if (noUnshroud) {
			continue;
		}
		if (throughRadar) {
			RadarClass::Instance.RevealFogShroud(&cell, house, false); // 0x653830 on 0x87F7E8
		} else {
			target->Unshroud(); // 0x4876F0
		}
	}
	RevealArea3(&moved, 0, radius + 3, false); // 0x567DA0
}

// gamemd 0x568BB0 MapClass::Overpass()
int MapClass::Overpass(bool adjustTiberium)
{
	// The animations of the map's tiles go; each one's destructor takes it
	// off the list, so the index stays (the original tests the pointer for
	// null only after reading its flag, and steps back for a null one too).
	for (int i = 0; i < AnimClass::Array.Count; ++i) { // 0xA8E9B8
		AnimClass * const anim = AnimClass::Array.Items[i]; // 0xA8E9AC
		if (anim->DeleteOnMapCleanup) { // +0x197
			if (anim != nullptr) {
				delete anim; // slot 8, flag 1: AnimClass's destructor takes it off the list
			}
			--i;
		}
	}
	// Flags 0x100000 and 0x200000: a crosses-horizontal-line and a
	// crosses-vertical-line tag watches the cell.
	constexpr unsigned CrossedHorizontally = 0x100000u;
	constexpr unsigned CrossedVertically = 0x200000u;
	CellIteratorReset(); // in line, on this map
	for (CellClass * cell = CellIteratorNext(); cell != nullptr; cell = CellIteratorNext()) { // 0x578290
		cell->Flags &= ~(CrossedHorizontally | CrossedVertically); // +0x140, & 0xFFCFFFFF
	}
	int worth = 0;
	CellIteratorReset();
	for (CellClass * cell = CellIteratorNext(); cell != nullptr; cell = CellIteratorNext()) {
		cell->unknown_30 = nullptr; // +0x30
		cell->InitLightConvert(nullptr, 0x10000, 0, 1000, 1000, 1000); // 0x483E30
		cell->Flags &= ~static_cast<unsigned>(CellFlag::AnimAttached); // & ~0x20000
		if (TagClass * const tag = cell->AttachedTag) { // +0x3C
			// The cells are the global map's (0x87F924); the start is this
			// map's bounds, the count the global map's. GetCellAt in line:
			// a cell off the map is the stand-in cell (0xABDC50).
			if (tag->HasCrossesHorizontalLineEvent()) { // 0x6E5320
				for (int i = 0; i < Instance.MapCoordBounds.Right; ++i) { // 0x87F914
					CellStruct const at{static_cast<short>(MapCoordBounds.Left + i), cell->MapCoords.Y}; // +0x124
					Instance.GetCellAt(at)->Flags |= CrossedHorizontally;
				}
			} else if (tag->HasCrossesVerticalLineEvent()) { // 0x6E5300
				for (int i = 0; i < Instance.MapCoordBounds.Bottom; ++i) { // 0x87F918
					CellStruct const at{cell->MapCoords.X, static_cast<short>(MapCoordBounds.Top + i)}; // +0x128
					Instance.GetCellAt(at)->Flags |= CrossedVertically;
				}
			}
		}
		worth += adjustTiberium ? cell->AdjustTiberium(false) : cell->GetContainedTiberiumValue(); // 0x4818E0; 0x485020
		cell->RecalcAttributes(-1); // 0x47D2B0
		if (cell->OverlayTypeIndex != -1 && OverlayTypeClass::ArrayItems[cell->OverlayTypeIndex]->Wall) { // +0x44; 0xA83D84; +0x2A8
			cell->SetWallOwner(); // 0x47D210
		}
	}
	return worth;
}

// gamemd 0x578100 MapClass::ApplyReshroud() (?)
void MapClass::ApplyReshroud()
{
	// First every cell flagged to be shrouded is covered again; then every
	// cell whose shroud picture changed gets the new one. Both walks
	// register the changed cells with the tactical view and, for a cell
	// now completely covered, run the player's reveal check.
	CellIteratorReset(); // in line
	for (CellClass * cell = CellIteratorNext(); cell != nullptr; cell = CellIteratorNext()) {
		if ((cell->Flags & static_cast<unsigned>(CellFlag::FlagToShroud)) == 0) { // +0x140 bit 0x20
			continue;
		}
		cell->AltFlags &= ~(static_cast<unsigned>(AltCellFlag::Mapped) | static_cast<unsigned>(AltCellFlag::NoFog)); // & ~0x18
		cell->Flags &= ~(static_cast<unsigned>(CellFlag::FlagToShroud) | static_cast<unsigned>(CellFlag::CenterRevealed)
			| static_cast<unsigned>(CellFlag::EdgeRevealed)); // & ~0x23
		cell->VisibilityChanged = true; // +0x138
		TacticalClass::Instance->RegisterCellAsVisible(cell); // 0x6DA7D0 on 0x887324
		if (cell->Visibility == -2) { // +0x120
			Instance.RevealCheck(cell, HouseClass::CurrentPlayer, true); // 0x5865F0 on 0x87F7E8
		}
	}
	CellIteratorReset();
	for (CellClass * cell = CellIteratorNext(); cell != nullptr; cell = CellIteratorNext()) {
		CoordStruct centre;
		cell->GetCoords(&centre); // slot 18
		CellStruct const at{CellPart(centre.X), CellPart(centre.Y)};
		char const occlusion = TacticalClass::Instance->GetOcclusion(at, false); // 0x6D8700
		if (occlusion == cell->Visibility) {
			continue;
		}
		cell->Visibility = occlusion;
		cell->VisibilityChanged = true;
		TacticalClass::Instance->RegisterCellAsVisible(cell);
		if (cell->Visibility == -2) {
			Instance.RevealCheck(cell, HouseClass::CurrentPlayer, true);
		}
	}
}

// gamemd 0x578710 MapClass::ZoneIteratorNext() (?)
CellClass * MapClass::ZoneIteratorNext()
{
	// The visible area's cells diagonal by diagonal (ZoneIteratorReset
	// starts it); positions outside the usable area are passed over.
	int width = MapRect.Width; // +0xF4
	int y = ZoneIterator_Y;    // +0x120
	int x = ZoneIterator_X;    // +0x11C
	while (x + y <= width + 0xC + (VisibleRect.Y + VisibleRect.Height) * 2) { // +0x100, +0x108
		CellStruct const current{static_cast<short>(x), static_cast<short>(y)};
		if (x - y < (VisibleRect.X + VisibleRect.Width) * 2 - width - 2) { // +0xFC, +0x104
			// Along the diagonal.
			ZoneIterator_X = x + 1;
			ZoneIterator_Y = y - 1;
		} else {
			// Back to the start of the next diagonal, one step right or
			// down by the parity of the position.
			bool const odd = ((x - width - 1 + y) & 1) == 1;
			int const back = VisibleRect.Width - (odd ? 2 : 1);
			ZoneIterator_X -= back;
			ZoneIterator_Y += back;
			if (odd) {
				++ZoneIterator_Y;
			} else {
				++ZoneIterator_X;
			}
		}
		if (IsWithinUsableArea(current, true)) { // 0x578460
			return GetCellAt(current); // in line
		}
		width = MapRect.Width;
		y = ZoneIterator_Y;
		x = ZoneIterator_X;
	}
	return nullptr;
}

// gamemd 0x57B790 MapClass::ReduceTiberiumAround(CellStruct *) (?)
void MapClass::ReduceTiberiumAround(CellStruct const * cell)
{
	// Quirk kept: every offset within five cells (the game's square root,
	// truncated) is measured, but each time the cell given is reduced, not
	// the cell at the offset: it loses one step of ore per offset in
	// reach.
	for (int i = -5; i <= 5; ++i) {
		for (int j = -5; j <= 5; ++j) {
			CellStruct const at{static_cast<short>(cell->X + i), static_cast<short>(cell->Y + j)};
			int const dx = static_cast<short>(cell->X - at.X);
			int const dy = static_cast<short>(cell->Y - at.Y);
			short const distance = static_cast<short>(FPU::Ftol(Math::sqrt(
				static_cast<double>(dx) * static_cast<double>(dx) + static_cast<double>(dy) * static_cast<double>(dy)))); // 0x4CAC40
			if (distance > 5) {
				continue;
			}
			Instance.GetCellAt(*cell)->ReduceTiberium(1); // 0x480A80; the global map's cells
		}
	}
}

// gamemd 0x581F50 MapClass::RebuildAllSubzones() (?)
void MapClass::RebuildAllSubzones()
{
	for (int level = 2; level >= 0; --level) {
		SubzoneTracking[level].Clear(); // +0x8C + 0x18 * level, vector slot 3
		RebuildSubzones(level); // 0x581F90
	}
	AStarClass::Instance.AllocateLevelTables(); // 0x42C1C0 on 0x87E8B8
}

// gamemd 0x586AC0 MapClass::PickEdgeCell(CellStruct *, CellStruct *, bool) (?)
CellStruct * MapClass::PickEdgeCell(CellStruct * result, CellStruct const * cell, bool inside) const
{
	int const width = MapRect.Width; // +0xF4
	// The cell in the visible area's own columns (u) and rows (v).
	int const diagonal = (width & 1) == 0 ? cell->X - cell->Y : cell->X - cell->Y + 1;
	int u = (diagonal >> 1) + width / 2 - VisibleRect.X; // arithmetic shift; +0xFC
	int v = cell->Y - width + cell->X - VisibleRect.Y;    // +0x100
	int const halfWidth = VisibleRect.Width / 2;   // +0x104
	int const halfHeight = VisibleRect.Height / 2; // +0x108
	int const du = u - halfWidth;
	int const dv = v - halfHeight;
	// Quirk kept: the coordinate moved to the edge is the one nearer the
	// middle (u when it is nearer than v), to its side of the middle; with
	// `inside` one step in from the edge.
	if ((du < 0 ? -du : du) < (dv < 0 ? -dv : dv)) {
		if (u < halfWidth) {
			u = inside ? 1 : 0;
		} else {
			u = inside ? VisibleRect.Width - 1 : VisibleRect.Width;
		}
	} else if (v < halfHeight) {
		v = inside ? 1 : 0;
	} else {
		v = inside ? VisibleRect.Height - 1 : VisibleRect.Height;
	}
	int const row = v + VisibleRect.Y;
	int const column = VisibleRect.X + u;
	result->X = static_cast<short>(((row + 1) >> 1) + column);
	result->Y = static_cast<short>((row >> 1) - column + width);
	return result;
}

// gamemd 0x588AC0 MapClass::ClearAllSmudges() (?)
void MapClass::ClearAllSmudges()
{
	// Every cell of every smudge on the map loses it: from a cell holding
	// a piece, the smudge's origin is found by the piece's number
	// (SmudgeData = row * Width + column) and all Width x Height cells
	// from there are cleared. SmudgeData is left as it was.
	CellIteratorReset(); // in line
	for (CellClass * cell = CellIteratorNext(); cell != nullptr; cell = CellIteratorNext()) {
		if (cell->SmudgeTypeIndex == -1) { // +0x48
			continue;
		}
		SmudgeTypeClass const * const type = SmudgeTypeClass::Array.Items[cell->SmudgeTypeIndex]; // 0xA8EC1C
		CellStruct const at = cell->MapCoords; // +0x24
		int const piece = cell->SmudgeData;    // +0x11F
		for (int row = 0; row < type->Height; ++row) { // +0x29C
			if (type->Width <= 0) {
				continue;
			}
			short const y = static_cast<short>(at.Y - static_cast<short>(piece / type->Width) + row);
			for (int column = 0; column < type->Width; ++column) { // +0x298
				CellStruct const target{static_cast<short>(column + static_cast<short>(at.X - static_cast<short>(piece % type->Width))), y};
				Instance.GetCellAt(target)->SmudgeTypeIndex = -1; // the global map's cells
			}
		}
	}
}

// gamemd 0x580BC0 MapClass::ShroudedCellNear(AbstractClass *) (?)
CellClass * MapClass::ShroudedCellNear(AbstractClass * object)
{
	CoordStruct where;
	CoordStruct const * const at = object->GetCoords(&where); // slot 18
	// Leptons to cells, rounding toward zero.
	short const centreX = static_cast<short>(at->X / 256);
	short const centreY = static_cast<short>(at->Y / 256);
	int limit = 32;
	int const span = MapRect.Width + MapRect.Height; // +0xF4, +0xF8
	if (span <= 32) {
		limit = span;
	}

	CellStruct found[24];
	int count = 0;
	// A spot is listed when it is in the usable area and its centre, at
	// the floor's height, is shrouded.
	auto const consider = [&](short x, short y) {
		CellStruct const spot{x, y};
		if (!IsWithinUsableArea(spot, true)) { // 0x578460
			return;
		}
		CoordStruct coords{spot.X * 256 + 128, spot.Y * 256 + 128, 0};
		Point2D const point{coords.X, coords.Y};
		// The cell on the global map (0x87F7E8; the fourth test has
		// GetTargetCell in line).
		coords.Z = Instance.GetTargetCell(point)->GetFloorHeight(point); // 0x565730; 0x47B3A0
		if (IsLocationShrouded(coords)) { // 0x586360
			found[count] = spot;
			++count;
		}
	};
	for (int ring = 0, low = 0; ring < limit; ++ring, --low) {
		for (int i = low; i <= ring; ++i) {
			short const x = static_cast<short>(centreX + i);
			consider(x, static_cast<short>(centreY - ring));
			if (count == 24) {
				goto chosen;
			}
			consider(x, static_cast<short>(centreY + ring));
			if (count == 24) {
				goto chosen;
			}
		}
		for (int j = low + 1; j <= ring - 1; ++j) {
			short const y = static_cast<short>(centreY + j);
			consider(static_cast<short>(centreX - ring), y);
			if (count == 24) {
				goto chosen;
			}
			consider(static_cast<short>(centreX + ring), y);
			if (count == 24) {
				goto chosen;
			}
		}
	}
chosen:
	if (count > 0) {
		int const pick = ScenarioClass::Instance->Random.RandomRanged(0, count - 1); // 0xA8B230, +0x218; 0x65C7E0
		return GetCellAt(found[pick]); // 0x5657A0 in line
	}
	return GetCellAt(CellStruct{centreX, centreY});
}
