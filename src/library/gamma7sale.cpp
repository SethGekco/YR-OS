// Library Gamma 7 (Ares 0.A): fixes (bugfixes/type1/sellingbuildingsexploits,
// visualeffectsdisabled; type2/unitinstancesnotcountingtowardsbuildlimit):
// a sale kept a sale, a sale's crew put out once, the pack-up's vehicle
// on the map or gone; the detail reduction against the game speed's own
// frame rate; AirportBound aircraft under BuildLimit=; gamma7.h.

#include "library/gamma7.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/fpscounter.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "session/sessionclass.h"
#include "unit/unitclass.h"

namespace Library {
namespace Gamma7 {

namespace {

// Frames a second at a frame timer of one tick (the fastest).
int const FullRate = 60;

// The frame rate the main loop asks for: the frame timer's ticks of the
// game speed (a campaign without SpeedControl: 2), an Internet game's
// RequestedFPS (none: 2 ticks), a recording's playback none (the fastest).
int Asked_Rate()
{
	SessionClass const & session = SessionClass::Instance;
	if (session.GameMode != 0 && session.GameMode != 5 && session.CommProtocol == 2) {
		if ((Unsorted::RecordingFlag & 2) != 0) {
			return FullRate;
		}
		int const fps = Game::Network::RequestedFPS;
		return fps <= 0 ? FullRate / 2 : fps;
	}
	int const ticks = GameOptionsClass::Instance.GameSpeed;
	return ticks > 0 ? FullRate / ticks : FullRate;
}

// Whether `building` is being sold, not packed up.
bool On_Sale(BuildingClass const * building)
{
	return building->Type != nullptr && (building->ArchiveTarget == nullptr || building->Type->UndeploysInto == nullptr);
}

} // namespace

bool Sale_Kept(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || techno->WhatAmI() != AbstractType::Building) {
		return false;
	}
	BuildingClass const * const building = static_cast<BuildingClass const *>(techno);
	if (building->Type == nullptr || building->Type->UndeploysInto == nullptr || !On_Sale(building)) {
		return false;
	}
	return building->GetCurrentMission() == Mission::Selling || building->QueuedMission == Mission::Selling;
}

bool Crew_Out(BuildingClass const * building)
{
	return In_Series() && building != nullptr && building->GetCurrentMission() == Mission::Selling
		&& building->MissionStatus >= 2 && On_Sale(building);
}

void Drop_Unplaced(UnitClass * unit)
{
	if (In_Series() && unit != nullptr) {
		delete unit;
	}
}

bool Speed_Min_Frame_Rate(unsigned & answer)
{
	if (!In_Series()) {
		return false;
	}
	int const rate = Asked_Rate();
	if (rate <= 0 || rate >= FullRate) {
		return false;
	}
	// gamemd's minimum and buffer zone in proportion to the rate asked
	// for, the same flip of ReducedEffects.
	unsigned const minimum = Detail::MinFrameRate * static_cast<unsigned>(rate) / FullRate;
	unsigned const buffer = Detail::BufferZoneWidth * static_cast<unsigned>(rate) / FullRate;
	if (!FPSCounter::ReducedEffects) {
		if (FPSCounter::CurrentFrameRate < minimum) {
			FPSCounter::ReducedEffects = true;
			answer = minimum + buffer;
			return true;
		}
		answer = minimum;
		return true;
	}
	if (minimum + buffer <= FPSCounter::CurrentFrameRate) {
		FPSCounter::ReducedEffects = false;
		answer = minimum;
		return true;
	}
	answer = minimum + buffer;
	return true;
}

bool Airport_Build_Limit()
{
	return In_Series();
}

} // namespace Gamma7
} // namespace Library
