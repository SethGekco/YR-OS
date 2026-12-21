// Library Delta 6 (Phobos 0.5): "Allow miners do area guard"; delta6.h.
//
// gamemd turns a harvester's area guard straight into Harvest
// (FootClass::Mission_AreaGuard). From Delta 6 a [VehicleType] with
// Harvester.CanGuardArea=yes of a human player's house guards the area as
// any other unit does (Miner_Guards); with
// Harvester.CanGuardArea.RequireTarget=yes it goes back to Harvest when a
// look for a target in its guard range finds none (Miner_Lacks_Target).
// A computer player's miners harvest as before (theirs would never go to
// work).
//
// Modelled: "no valid target" is the area guard's own scan
// (TargetAndEstimateDamage about the guarded place) finding nothing; a
// miner that cannot look for targets on its own (CanPassiveAcquireTargets
// no: CanPassiveAquire=no and the like) with RequireTarget=yes harvests at
// once; while its targeting timer runs (no look yet) it keeps guarding.

#include "library/delta6.h"

#include "foot/footclass.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

struct Keys
{
	bool CanGuard = false;      // Harvester.CanGuardArea=
	bool RequireTarget = false; // Harvester.CanGuardArea.RequireTarget=
};

std::unordered_map<UnitTypeClass const *, Keys> types;

// The keys of a human player's miner with CanGuardArea=yes, else null.
Keys const * Guarding_Miner(FootClass const * foot)
{
	if (types.empty() || !In_Series() || foot == nullptr || foot->WhatAmI() != AbstractType::Unit) {
		return nullptr;
	}
	UnitClass const * const unit = static_cast<UnitClass const *>(foot);
	if (!unit->Type->Harvester || unit->Owner == nullptr || !unit->Owner->IsControlledByHuman()) {
		return nullptr;
	}
	auto const found = types.find(unit->Type);
	return found != types.end() && found->second.CanGuard ? &found->second : nullptr;
}

} // namespace

void Read_Miner_Guard_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::UnitType) {
		return;
	}
	char const * const section = type->ID;
	if (!ini->Exists(section, "Harvester.CanGuardArea") && !ini->Exists(section, "Harvester.CanGuardArea.RequireTarget")) {
		return;
	}
	Keys & keys = types[static_cast<UnitTypeClass const *>(type)];
	keys.CanGuard = ini->ReadBool(section, "Harvester.CanGuardArea", keys.CanGuard);
	keys.RequireTarget = ini->ReadBool(section, "Harvester.CanGuardArea.RequireTarget", keys.RequireTarget);
}

bool Miner_Guards(FootClass const * foot)
{
	Keys const * const keys = Guarding_Miner(foot);
	return keys != nullptr && !(keys->RequireTarget && !foot->CanPassiveAcquireTargets());
}

bool Miner_Lacks_Target(FootClass const * foot)
{
	Keys const * const keys = Guarding_Miner(foot);
	return keys != nullptr && keys->RequireTarget && foot->Target == nullptr;
}

void Reset_Miner_Guard()
{
	types.clear();
}

} // namespace Delta6
} // namespace Library
