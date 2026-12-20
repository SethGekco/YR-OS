// Library Delta 6 (Phobos 0.5): small vanilla fixes that need a question
// of their own; delta6.h.
//
// No_Threat (TechnoClass::GetThreatValue): a NeedsEngineer= building
// owned by a MultiplayPassive= house poses no threat, whatever its
// ThreatPosed=. Modelled: asked where gamemd reads the type's
// ThreatPosed=; a garrisoned or bunker building keeps gamemd's value.
//
// Share_Health (UnitClass::TryToDeploy, BuildingClass's undeploy): the
// health a vehicle deploying into its DeploysInto= building, or a
// building undeploying into its UndeploysInto= vehicle, keeps. gamemd
// takes the health's share of Strength through the x87 and truncates it,
// so a damaged one loses a point (333 of 1,000 comes out 332). Modelled:
// Delta 6 works it out in whole numbers, health times the new Strength
// over the old, truncated (the same Strength keeps the same health); at
// least 1, as gamemd.
//
// Charges_Ally (FootClass::Mission_Guard and Mission_AreaGuard): an
// ElectricAssault= foot with nothing to do charges an Overpowerable=
// building of an ally beside it too, not only one of its own house.

#include "library/delta6.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"

namespace Library {
namespace Delta6 {

bool No_Threat(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || techno->WhatAmI() != AbstractType::Building) {
		return false;
	}
	BuildingClass const * const building = static_cast<BuildingClass const *>(techno);
	return building->Type != nullptr && building->Type->NeedsEngineer && techno->Owner != nullptr
		&& techno->Owner->Type != nullptr && techno->Owner->Type->MultiplayPassive;
}

bool Charges_Ally(TechnoClass const * foot, TechnoClass const * building)
{
	return In_Series() && foot != nullptr && building != nullptr && foot->Owner != nullptr
		&& building->Owner != nullptr && foot->Owner->IsAlliedWith(building->Owner);
}

bool Quiet_Hit(HouseClass const * owner, AbstractClass const * attacker, int damage)
{
	if (!In_Series() || attacker == nullptr || owner == nullptr) {
		return false;
	}
	return damage <= 0 || owner->IsAlliedWith(attacker->GetOwningHouse());
}

void Keep_Selected(TechnoClass * techno, bool wasSelected)
{
	if (In_Series() && wasSelected && techno != nullptr && !techno->IsSelected && techno->IsAlive
		&& techno->Owner == HouseClass::CurrentPlayer) {
		techno->Select(); // slot 83
	}
}

int Share_Health(int health, int from, int to, int gamemd)
{
	if (!In_Series() || from <= 0 || health <= 0) {
		return gamemd;
	}
	long long const share = static_cast<long long>(health) * to / from;
	return share < 1 ? 1 : static_cast<int>(share);
}

} // namespace Delta6
} // namespace Library
