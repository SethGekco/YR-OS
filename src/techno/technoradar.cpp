#include "techno/technoclass.h"

#include "foot/footclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "library/beta4.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "radar/radarclass.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "types/technotypeclass.h"

#include <csignal>

namespace {

// A lepton coordinate as a cell number: the signed division by 256 the
// executable writes as cdq / and 0xFF / add / sar 8.
short CellNumber(int leptons)
{
	return static_cast<short>((leptons + ((leptons >> 31) & 0xFF)) >> 8);
}

} // namespace

// gamemd 0x70D1D0 TechnoClass::IsRadarVisible(int*) const
bool TechnoClass::IsRadarVisible(int * detection) const
{
	if (GetTechnoType()->Invisible) { // slot 33; +0xC9A
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Beta6 CanBeDetected=no (NPSE 2.0).
		if (Library::Beta4::Undetectable(this)) {
			return false;
		}
	}
	if (IsSinking || !IsAlive || InLimbo) { // +0x3CD, +0x90, +0x81
		return false;
	}
	// The original reads the owner unchecked; without one the object is
	// nobody's, so not the player's.
	if (Owner != nullptr && Owner->IsControlledByCurrentPlayer()) { // +0x21C
		return DiscoveredByCurrentPlayer; // +0x41B
	}
	CoordStruct where;
	GetCoords(&where); // slot 18
	CellStruct const cell{CellNumber(where.X), CellNumber(where.Y)};
	if (!MapClass::Instance.IsWithinUsableArea(cell, true)) {
		return false;
	}
	int const height = GetHeight(); // slot 114
	// The RADAR_INVISIBLE ability (entry 11 of the lists): a veteran has
	// it from the veteran list, an elite from either list.
	bool radarInvisible = false;
	if (Veterancy.IsVeteran() || Veterancy.IsElite()) { // +0x150
		TechnoTypeClass const * const type = GetTechnoType();
		if (Veterancy.IsVeteran() && type->VeteranAbilities.Flags[11]) { // +0x2A7
			radarInvisible = true;
		} else if (Veterancy.IsElite() && (type->VeteranAbilities.Flags[11] || type->EliteAbilities.Flags[11])) { // +0x2B9
			radarInvisible = true;
		}
	}
	// The shroud only counts with a game window.
	bool const shrouded = MapClass::Instance.IsLocationShrouded(Location) && Game::hWnd != nullptr; // 0xB73550
	bool fogged = false;
	if ((ScenarioClass::Instance->SpecialFlags & 0x1000u) != 0 && MapClass::Instance.IsLocationFogged(Location)) {
		fogged = true;
	} else if (CloakState != 2 && height >= -20 && !radarInvisible && !shrouded) { // +0x220
		return true;
	}
	if (!IsSensorVisibleToPlayer()) { // slot 202
		return false;
	}
	// The original asks the player's house unchecked; without a player
	// nobody is an ally.
	bool const allied = HouseClass::CurrentPlayer != nullptr && HouseClass::CurrentPlayer->IsAlliedWith(Owner);
	if (!allied && !radarInvisible && !fogged && !shrouded) {
		*detection = height < -20 ? 2 : 1;
	}
	return true;
}

// gamemd 0x70D990 TechnoClass::RadarTrackingUpdate(bool) (?)
void TechnoClass::RadarTrackingUpdate(bool recompute)
{
	if (!DiscoveredByCurrentPlayer && SessionClass::Instance.GameMode == 0) { // +0x41B; 0xA8B238
		CoordStruct where;
		GetCoords(&where); // slot 18
		DiscoveredByCurrentPlayer = !MapClass::Instance.IsLocationShrouded(where);
	}

	Point2D pixel;
	if (WhatAmI() == AbstractType::Building && !recompute) {
		pixel = RadarPosition; // +0x208
	} else {
		CoordStruct where = Location; // +0x9C
		RadarClass::Instance.GetCrdOnRadar(&pixel, &where, false);
	}

	int detection = 0;
	bool shows = IsRadarVisible(&detection); // slot 201

	// The radar surface's rectangle (slot 30). The original asks the
	// surface unchecked; without one the rectangle is empty here, so every
	// pixel is outside it.
	RectangleStruct area{0, 0, 0, 0};
	if (RadarClass::Instance.unknown_121C != nullptr) { // 0x880A04
		RadarClass::Instance.unknown_121C->GetRect(&area);
	}

	if (detection != 0 && shows) {
		// A foot inside a tunnel raises no event.
		bool const inTube = (AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
			&& static_cast<FootClass const *>(this)->TubeIndex >= 0; // +0x14 bit 2; +0x684
		if constexpr (Library::Points) {
			// LIBRARY Gamma5 SensorArray.Warn= and the EVA warnings (Ares
			// 0.5): none for a quiet type; a new event speaks.
			if (!inTube && Library::Gamma5::Sensor_Warns(this)
				&& RadarEventClass::Create(5, CellStruct{CellNumber(Location.X), CellNumber(Location.Y)})) {
				Library::Gamma5::Sensor_Eva(detection);
			}
		} else {
			if (!inTube) {
				RadarEventClass::Create(5, CellStruct{CellNumber(Location.X), CellNumber(Location.Y)});
			}
		}
	}

	bool const inside = pixel.X >= area.X && pixel.X < area.X + area.Width
		&& pixel.Y >= area.Y && pixel.Y < area.Y + area.Height;
	if (!inside && shows) {
		shows = MapClass::Instance.IsWithinUsableArea(GetCellAgain(), true); // slot 113
		if (shows) {
			CoordStruct where = Location;
			RadarClass::Instance.GetCrdOnRadar(&pixel, &where, true);
		}
	}
	if (InLimbo && shows) { // +0x81
		shows = false;
	}

	if (IsRadarTracked && (pixel.X != RadarPosition.X || pixel.Y != RadarPosition.Y || !shows)) { // +0x423
		RadarTrackingStop(); // slot 294
	}
	RadarPosition = pixel;
	if (!IsRadarTracked && shows) {
		RadarTrackingStart(); // slot 293
	}

	if (Owner == HouseClass::CurrentPlayer) { // +0x21C; 0xA83D4C
		// The timer's time left, inlined twice in the original.
		int left = RadarFlashTimer.TimeLeft; // +0x17C
		if (RadarFlashTimer.StartTime != -1) { // +0x174
			int const passed = Unsorted::CurrentFrame - RadarFlashTimer.StartTime;
			left = passed < left ? left - passed : 0;
		}
		if (left > 0) {
			// FIX RadarTrackingFlashZeroTime: the executable divides by a
			// FlashFrameTime of 0 (idiv, a crash; raised as SIGFPE by
			// default, since the C++ division would be undefined); this
			// counts it as no flash step.
			int const step = RulesClass::Instance->FlashFrameTime; // +0x88
			if constexpr (!Fixes::Enabled) {
				if (step == 0) {
					std::raise(SIGFPE);
				}
			}
			if (step != 0 && left % step == 0) {
				RadarTrackingFlash(); // slot 295
			}
		}
	}
}
