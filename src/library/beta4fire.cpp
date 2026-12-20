// Library Beta 4 to Beta 6: NPatch Extended's firing fixes (13 a crashed
// helicopter fires its DeathWeapon, 44 Suicide=yes on any weapon, 59 the
// veteran ROF bonus for wave and particle weapons, 91 an elite carrier's
// missiles elite); beta4.h.

#include "library/beta4.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "runtime/fpu.h"
#include "rules/rulesclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

namespace Library {
namespace Beta4 {

namespace {

// The firer that killed itself with a Suicide=yes weapon other than its
// current one, while TechnoClass::Fire's self-damage runs.
TechnoClass const * Suicider = nullptr;

} // namespace

bool Crash_Death_Weapon(UnitTypeClass const * type)
{
	// NPSE 2.0 keeps it too (its "as NPExt" list).
	return (Fix(13) || NPSE2()) && type != nullptr && !type->BalloonHover;
}

void Suicide_Begins(TechnoClass const * techno)
{
	Suicider = Fix(44) ? techno : nullptr;
}

void Suicide_Ends()
{
	Suicider = nullptr;
}

bool Suicided(TechnoClass const * techno)
{
	return techno != nullptr && Suicider == techno;
}

int Particle_Rof(TechnoClass const * techno, WeaponTypeClass const * weapon)
{
	int const rof = weapon->ROF;
	if (!Fix(59) || techno == nullptr || !techno->HasAbility(4)) { // 4: ROF
		return rof;
	}
	return FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(rof), RulesClass::Instance->VeteranROF));
}

void Missile_Rank(TechnoClass const * carrier, AircraftClass * missile)
{
	if (!Fix(91) || carrier == nullptr || missile == nullptr || !missile->Type->MissileSpawn) {
		return;
	}
	if (missile->Veterancy.Veterancy < carrier->Veterancy.Veterancy) {
		missile->Veterancy.Veterancy = carrier->Veterancy.Veterancy;
	}
}

void Reset_Fire()
{
	Suicider = nullptr;
}

bool Crashing_Target(AbstractClass const * target)
{
	return Fix(96) && target != nullptr && target->WhatAmI() == AbstractType::Infantry
		&& static_cast<InfantryClass const *>(target)->IsCrashing;
}

bool Friendly_Target_Dropped(TechnoClass const * techno)
{
	if (!Fix(30) || techno == nullptr || techno->Target == nullptr
		|| techno->Target->WhatAmI() != AbstractType::Building || techno->Owner == nullptr
		|| !techno->Owner->IsAlliedWith(static_cast<ObjectClass const *>(techno->Target))) {
		return false;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (type == nullptr) {
		return false;
	}
	bool const bomber = techno->WhatAmI() == AbstractType::Infantry
		&& static_cast<InfantryClass const *>(techno)->Type->C4;
	return bomber || type->AirstrikeTeam > 0 || type->EliteAirstrikeTeam > 0;
}

} // namespace Beta4
} // namespace Library
