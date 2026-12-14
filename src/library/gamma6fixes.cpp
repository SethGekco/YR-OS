#include "library/gamma6.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "session/sessionclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

// Not game functions: library Gamma 6, Ares 0.6's fixes (bugfixes/type1
// and bugfixes/type2 of the 0.6 documentation; gamma6.h).

namespace Library {
namespace Gamma6 {

bool Red_Refuses(BuildingClass const * building)
{
	if (!building->IsRedHP()) {
		return false;
	}
	// The buildings that throw their occupants out at red health
	// (BuildingClass::UpdateGarrisonOwner: TechLevel=-1) still take no one.
	return !In_Series() || building->Type->TechLevel == -1; // +0x634
}

int Ivan_Grinder_Action(InfantryClass const * infantry, ObjectClass const * object, int action, bool forceFire)
{
	// IvanBomb (53) over a Grinding building of a friend, without force
	// fire: Select (7), the action gamemd's Grinder test answers for.
	if (!In_Series() || action != 53 || forceFire || object == nullptr
		|| object->WhatAmI() != AbstractType::Building) {
		return action;
	}
	BuildingClass const * const building = static_cast<BuildingClass const *>(object);
	if (!building->Type->Grinding || !infantry->Owner->IsAlliedWith(object)) { // +0x16AD
		return action;
	}
	return 7;
}

bool Factory_Shelters(BuildingClass const * link)
{
	return !In_Series() || !link->Type->UnitRepair || link->GetCurrentMission() != Mission::Repair; // +0x16A9
}

bool Engineer_Anim_Down(BuildingClass const * building, int slot)
{
	// DisableStuff's rule (a Powered animation stops) for the animations
	// that replace them; a Powered=yes type stops them already.
	BuildingTypeClass const * const type = building->Type;
	return In_Series() && type->NeedsEngineer && !building->HasEngineer && !type->Powered
		&& type->BuildingAnim[slot].Powered;
}

int Counted_Twice(FactoryClass const * factory, TechnoTypeClass const * type)
{
	// HouseClass::AddTracking counted the object when it was made, unless
	// its type is Insignificant or DontScore.
	if (!In_Series() || type->BuildLimit <= 0 || type->Insignificant || type->DontScore) {
		return 0;
	}
	AbstractType const kind = type->WhatAmI();
	if (kind != AbstractType::UnitType && kind != AbstractType::InfantryType) {
		return 0;
	}
	TechnoClass * const object = factory->Object; // +0x58
	if (object == nullptr || !object->CountedAsOwned || object->GetTechnoType() != type) {
		return 0;
	}
	return 1;
}

bool Only_Cloaking(AbstractClass const * object, bool removed)
{
	return In_Series() && !removed && object != nullptr && Gamma5::Is_Disappearing(object);
}

ObjectClass * Retaliation_Target(ObjectClass * attacker)
{
	if (!In_Series() || attacker == nullptr
		|| (attacker->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return attacker;
	}
	TechnoClass * const transport = static_cast<TechnoClass *>(attacker)->Transporter; // +0x11C
	if (!attacker->InOpenToppedTransport || transport == nullptr) { // +0x82
		return attacker;
	}
	return transport;
}

bool Super_Weapons_Allowed()
{
	return Unsorted::SWAllowed || (In_Series() && SessionClass::Instance.GameMode == 0); // 0xA8B263; 0xA8B238
}

namespace {

int LaunchCount = 0; // SuperClass::Launch's calls, wrapping

} // namespace

void Note_Launch()
{
	++LaunchCount;
}

int Launches()
{
	return LaunchCount;
}

bool Defend_After(int launches)
{
	return !In_Series() || LaunchCount != launches;
}

bool Uncloak_To_Fire(TechnoClass const * techno, int weapon)
{
	if (!In_Series() || techno == nullptr) {
		return true;
	}
	return techno->IsCloseEnough(techno->Target, weapon); // slot 234 (no soldier's own)
}

bool Wrench_Hidden(BuildingClass const * building)
{
	if (!In_Series() || building == nullptr) {
		return false;
	}
	if (building->IsBeingWarpedOut()) { // slot 117
		return true;
	}
	bool const observer = HouseClass::Observer != nullptr && HouseClass::CurrentPlayer == HouseClass::Observer; // 0xAC1198, 0xA83D4C
	// EnemyWrench= (0.8; gamma6voices.cpp).
	return (building->CloakState == 2 && !observer) || Enemy_Wrench_Hidden(building); // +0x220, cloaked
}

} // namespace Gamma6
} // namespace Library
