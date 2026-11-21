// AircraftClass::Mission_Guard (wave 20b, lower range), read in the
// pseudocode and the disassembly of 0x41A5C0.
#include "aircraft/aircraftclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "pending/seams_lower.h"
#include "runtime/fpu.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "unit/unitclass.h"

// (?) 0x889ECC and 0x889ECD: no code of the executable writes them (zero
// in its image); only Mission_Guard reads them. Named by behavior.
bool AircraftClass::RearmOnlyWhenEmpty = false;
bool AircraftClass::RearmBelowHalf = false;

namespace {

// Rate x 900.0 (0x7E27F8) of the current mission's control, _ftol
// (0x7C5F00).
int Delay(AircraftClass const & aircraft)
{
	return FPU::Ftol(FPU::Chop_Multiply(aircraft.GetMissionControl()->Rate, 900.0)); // 0x5B3A00; +0x10
}

} // namespace

// gamemd 0x41A5C0 AircraftClass::Mission_Guard()
int AircraftClass::Mission_Guard()
{
	// At the type's flight level (slot 47 of the type, slot 114).
	if (GetHeight() == Type->GetFlightLevel()) { // +0x6C4
		// A team aircraft with a destination moves on (Move queued, not
		// started), not landing; the answer is Rate x 900.
		if (Team != nullptr) { // +0x5D4
			if (Destination != nullptr) { // +0x5A4
				IsCarryallNotLanding = true; // +0x6D4
				QueueMission(Mission::Move, false); // slot 122
			}
			return Delay(*this);
		}
		// An armed one idles, not landing. Quirk kept: the team is tested
		// again (always none here).
		if (GetWeapon(0)->WeaponType != nullptr) { // slot 254
			if (Team == nullptr) {
				IsCarryallNotLanding = true;
				EnterIdleMode(false, true); // slot 289
			}
			return 1;
		}
		// An unarmed one heads for the cell under it and moves.
		Point2D const where{Location.X, Location.Y}; // +0x9C
		SetDestination(MapClass::Instance.GetTargetCell(where), true); // 0x565730; slot 288
		QueueMission(Mission::Move, false);
		return 1;
	}

	// Elsewhere an armed aircraft (slot 171) short of ammunition (below
	// the type's Ammo; below half of it with RearmBelowHalf; out of it
	// with RearmOnlyWhenEmpty, which tests the rounds first) and without
	// a radio contact docks: Enter queued for the nearest dock of its
	// type's Dock list (slot 330), heading there, no target.
	bool rearm;
	if (RearmOnlyWhenEmpty) { // 0x889ECC
		rearm = Ammo == 0 && IsArmed(); // +0x2FC
	} else if (RearmBelowHalf) { // 0x889ECD
		rearm = IsArmed() && Ammo < Type->Ammo / 2; // +0x684, divided toward zero
	} else {
		rearm = IsArmed() && Ammo < Type->Ammo;
	}
	if (rearm && !HasAnyLink()) { // 0x65AE30
		BuildingClass * const dock = TryNearestDockBuilding(&Type->Dock, 0, 0); // +0x3E8
		if (dock != nullptr) {
			QueueMission(Mission::Enter, false);
			SetDestination(dock, true);
			SetTarget(nullptr); // slot 242
			return 1;
		}
	}

	// Below half its rounds (and not unlimited, -1) on a pad that
	// reloads aircraft (radio contact 0 a building whose type is
	// UnitReload): it waits.
	if (Ammo != -1 && Ammo < Type->Ammo / 2 && HasAnyLink()) {
		if (GetNthLink(0)->WhatAmI() == AbstractType::Building // 0x65AD30; slot 11
			&& static_cast<BuildingClass *>(GetNthLink(0))->Type->UnitReload) { // +0x520, +0x16AA
			return 1;
		}
	}

	// With a target: Attack (queued), 1.
	if (Target != nullptr) { // +0x2B4
		QueueMission(Mission::Attack, false);
		return 1;
	}
	// Unarmed, or on the ground without a radio contact: 45.
	if (!IsArmed()) {
		return 45;
	}
	if (GetHeight() == 0 && !HasAnyLink()) {
		return 45;
	}
	// A computer player's aircraft takes the nearest enemy vehicle around
	// it as its target and attacks.
	if (!Owner->IsControlledByHuman()) { // +0x21C; 0x50B730
		CoordStruct const where = Location;
		if (UnitClass * const unit = Seam::HouseClass_Nearest_Enemy_Unit(Owner, where)) { // 0x500300
			SetTarget(unit);
			QueueMission(Mission::Attack, false);
		}
	}
	// A human player's aircraft that is not in the air (slot 21) answers
	// Rate x 900 plus 0 to 2 (the scenario's generator); every other one
	// FootClass's guard.
	if (Owner->IsControlledByHuman() && !IsInAir()) {
		int const delay = Delay(*this);
		return ScenarioClass::Instance->Random.RandomRanged(0, 2) + delay; // 0xA8B230, +0x218; 0x65C7E0
	}
	return FootClass::Mission_Guard(); // 0x4D5070
}
