// Library Delta 6 (Phobos 0.5): "Turret Response"; delta6.h.
//
// gamemd turns an idle vehicle's turret back to its body (or toward its
// destination) a while after its last shot once it has no target
// (UnitClass's turret update, GuardAreaTargetingDelay= + 5 frames); a
// deployed simple deployer's (and Delta 2's Speed=0 vehicle's) stays. From
// Delta 6 [VehicleType] TurretResponse= says whether it turns back:
// default no for a vehicle that cannot move (Speed=0, or its
// MovementRestrictedTo= ground on none of the cells around it: Delta 6's
// Cannot_Move), yes otherwise.
//
// Modelled: TurretResponse=yes turns a Speed=0 vehicle's turret back too
// (Delta 2 kept it); a deployed simple deployer's stays as in gamemd.
//
// Phobos 0.6, "Fixed the issue where vehicles always finish turret
// resetting first before turn to a new attack target": while the turret
// turns, gamemd's turret update (UnitClass::UpdateRotation) does not aim it
// at the target (the flag at +0x6AF), so one turning back to the body found
// a new target only once it was back. From Delta 6 a turn back
// (Turret_Returning, noted where the update turns the idle turret) gives
// way to a target at once (Turret_Retargets); a turn toward a target is
// still finished first, as gamemd's. Modelled: the note is kept per vehicle
// until it aims (Turret_Aimed) or is gone (Forget_Turret_Return), not in a
// saved game.

#include "library/delta6.h"

#include "ini/iniclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <unordered_map>
#include <unordered_set>

namespace Library {
namespace Delta6 {

namespace {

std::unordered_map<UnitTypeClass const *, bool> types; // TurretResponse=, when given
std::unordered_set<void const *> returning; // vehicles whose turret turns back

} // namespace

void Read_Turret_Response_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::UnitType
		|| !ini->Exists(type->ID, "TurretResponse")) {
		return;
	}
	UnitTypeClass const * const unit = static_cast<UnitTypeClass const *>(type);
	auto const found = types.find(unit);
	types[unit] = ini->ReadBool(type->ID, "TurretResponse", found == types.end() || found->second);
}

bool Turret_Responds(UnitClass const * unit)
{
	if (types.empty() || !In_Series() || unit == nullptr) {
		return false;
	}
	auto const found = types.find(unit->Type);
	return found != types.end() && found->second;
}

bool Turret_Stays(UnitClass const * unit)
{
	if (!In_Series() || unit == nullptr) {
		return false;
	}
	if (!types.empty()) {
		auto const found = types.find(unit->Type);
		if (found != types.end()) {
			return !found->second;
		}
	}
	return Cannot_Move(unit);
}

void Turret_Returning(UnitClass const * unit)
{
	if (In_Series() && unit != nullptr) {
		returning.insert(unit);
	}
}

bool Turret_Retargets(UnitClass const * unit)
{
	return In_Series() && !returning.empty() && returning.count(unit) != 0;
}

void Turret_Aimed(UnitClass const * unit)
{
	if (!returning.empty()) {
		returning.erase(unit);
	}
}

void Forget_Turret_Return(void const * techno)
{
	if (!returning.empty()) {
		returning.erase(techno);
	}
}

void Reset_Turret_Response()
{
	types.clear();
	returning.clear();
}

} // namespace Delta6
} // namespace Library
