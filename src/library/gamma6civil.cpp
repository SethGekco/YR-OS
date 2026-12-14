#include "library/gamma6.h"

#include "abstract/abstractclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "parasite/parasiteclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <unordered_map>

// Not game functions: library Gamma 6, Ares 0.7's civilian enemies
// (new/civilianenemies: [TechnoType] CivilianEnemy=, [CombatDamage]
// AutoRepel= and PlayerAutoRepel=) and team retaliation
// (new/teamretaliate: [General] TeamRetaliate=); gamma6.h.

namespace Library {
namespace Gamma6 {

namespace {

std::unordered_map<ObjectTypeClass const *, bool> Enemies; // [TechnoType] CivilianEnemy=
bool AutoRepel = false;       // [CombatDamage] AutoRepel=
bool PlayerAutoRepel = false; // [CombatDamage] PlayerAutoRepel=
bool TeamRetaliate = false;   // [General] TeamRetaliate=

// An aircraft, a ConsideredAircraft=yes unit or a parasite inside its
// victim: neither retaliates nor is retaliated against.
bool Left_Out(TechnoClass * techno)
{
	if (techno->WhatAmI() == AbstractType::Aircraft) {
		return true;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (type != nullptr && type->ConsideredAircraft) {
		return true;
	}
	if ((techno->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0) {
		ParasiteClass const * const parasite = static_cast<FootClass *>(techno)->ParasiteImUsing;
		return parasite != nullptr && parasite->Victim != nullptr;
	}
	return false;
}

} // namespace

void Read_Civil_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	ObjectTypeClass const * const object = type;
	if (ini == CCINIClass::INI_Rules) {
		Enemies.erase(object);
	}
	if (!ini->Exists(type->ID, "CivilianEnemy")) {
		return;
	}
	auto const found = Enemies.find(object);
	bool const before = found != Enemies.end() && found->second;
	Enemies[object] = ini->ReadBool(type->ID, "CivilianEnemy", before);
}

void Read_Civil_General(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		AutoRepel = false;
		PlayerAutoRepel = false;
		TeamRetaliate = false;
	}
	AutoRepel = ini->ReadBool("CombatDamage", "AutoRepel", AutoRepel);
	PlayerAutoRepel = ini->ReadBool("CombatDamage", "PlayerAutoRepel", PlayerAutoRepel);
	TeamRetaliate = ini->ReadBool("General", "TeamRetaliate", TeamRetaliate);
}

bool Civilian_Enemy(TechnoClass * searcher, TechnoClass * target)
{
	if (!In_Series() || searcher == nullptr || target == nullptr) {
		return false;
	}
	TechnoTypeClass const * const type = target->GetTechnoType();
	if (type != nullptr && !Enemies.empty()) {
		auto const found = Enemies.find(type);
		if (found != Enemies.end() && found->second) {
			return true;
		}
	}
	HouseClass const * const house = searcher->Owner;
	HouseClass const * const theirs = target->Owner;
	if (house == nullptr || theirs == nullptr || theirs->Type == nullptr || !theirs->Type->MultiplayPassive) {
		return false;
	}
	bool const repel = house->IsControlledByHuman() ? PlayerAutoRepel : AutoRepel;
	if (!repel || target->Target == nullptr) {
		return false;
	}
	HouseClass const * const victim = target->Target->GetOwningHouse();
	return victim != nullptr && house->IsAlliedWith(victim);
}

void Team_Retaliate(FootClass * first, HouseClass const * owner, ObjectClass * source)
{
	if (!In_Series() || !TeamRetaliate || first == nullptr || source == nullptr) {
		return;
	}
	TechnoClass * const offender = AbstractClass::AsTechno(source);
	if (offender == nullptr || !offender->IsAlive || offender->InLimbo || Left_Out(offender)) {
		return;
	}
	if (owner != nullptr && offender->Owner != nullptr && owner->IsAlliedWith(offender->Owner)) {
		return;
	}
	for (FootClass * member = first; member != nullptr; member = member->NextTeamMember) {
		// A member's own target stands (Ares: not reset by a second
		// offender).
		if (member == offender || !member->IsAlive || member->InLimbo || member->Target != nullptr
			|| Left_Out(member) || !member->IsArmed()) {
			continue;
		}
		member->SetTarget(offender);
	}
}

void Reset_Civil()
{
	Enemies.clear();
	AutoRepel = false;
	PlayerAutoRepel = false;
	TeamRetaliate = false;
}

} // namespace Gamma6
} // namespace Library
