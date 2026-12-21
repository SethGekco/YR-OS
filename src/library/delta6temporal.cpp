// Library Delta 6 (Phobos 0.5): a Temporal= warhead's ratios and bonuses;
// delta6.h.
//
// [CombatDamage] Temporal.ApplyVersus=, Temporal.ApplyMultiplier= (no) and
// the warhead's own (over them): each step of a temporal weapon's warp
// (TemporalClass::Update's, and each helper's in GetWarpPerStep: gamemd
// takes the weapon's Damage as it is, so erasing takes ten times the
// target's Strength over it) taken as a hit would be, in gamemd's order:
//   ApplyMultiplier: the firer's side as TechnoClass::Fire (the house's
//     and its own FirepowerMultiplier, Ares' attached effects, a veteran's
//     VeteranCombat, firing from a garrison, a bunker or an open-topped
//     transport, Phobos' OpenTopped.DamageMultiplier=);
//   ApplyVersus: a crawling soldier's ProneDamage (at least 1);
//   ApplyMultiplier: divided by the target's armour (the house's and its
//     own ArmorMultiplier, the attached effects', a veteran's VeteranArmor;
//     at least 1), as TechnoClass::ReceiveDamage;
//   ApplyVersus: the warhead's Verses against the target's Armor=
//     (MapClass::GetTotalDamage at distance 0, capped at MaxDamage).
// A step of 0 holds the target without erasing it (no less than 0).

#include "library/delta6.h"

#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma4.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

struct Keys
{
	int Versus = -1;     // Temporal.ApplyVersus= (-1 not given)
	int Multiplier = -1; // Temporal.ApplyMultiplier=
};

std::unordered_map<WarheadTypeClass const *, Keys> warheads;
bool versusGeneral = false;     // [CombatDamage] Temporal.ApplyVersus=
bool multiplierGeneral = false; // [CombatDamage] Temporal.ApplyMultiplier=

int Scaled(int damage, double factor)
{
	return FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(damage), factor));
}

} // namespace

void Read_Temporal_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	versusGeneral = ini->ReadBool("CombatDamage", "Temporal.ApplyVersus", versusGeneral);
	multiplierGeneral = ini->ReadBool("CombatDamage", "Temporal.ApplyMultiplier", multiplierGeneral);
}

void Read_Temporal_Warhead(WarheadTypeClass * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	if (ini->Exists(section, "Temporal.ApplyVersus")) {
		Keys & keys = warheads[warhead];
		keys.Versus = ini->ReadBool(section, "Temporal.ApplyVersus", keys.Versus >= 0 ? keys.Versus == 1 : versusGeneral)
			? 1 : 0;
	}
	if (ini->Exists(section, "Temporal.ApplyMultiplier")) {
		Keys & keys = warheads[warhead];
		keys.Multiplier = ini->ReadBool(section, "Temporal.ApplyMultiplier",
			keys.Multiplier >= 0 ? keys.Multiplier == 1 : multiplierGeneral) ? 1 : 0;
	}
}

int Temporal_Step(TechnoClass * owner, TechnoClass * target, WeaponTypeClass const * weapon, int damage)
{
	if (!In_Series() || owner == nullptr || target == nullptr || weapon == nullptr || weapon->Warhead == nullptr
		|| damage <= 0) {
		return damage;
	}
	WarheadTypeClass const * const warhead = weapon->Warhead;
	auto const found = warheads.find(warhead);
	Keys const keys = found != warheads.end() ? found->second : Keys{};
	bool const versus = keys.Versus >= 0 ? keys.Versus == 1 : versusGeneral;
	bool const multiplier = keys.Multiplier >= 0 ? keys.Multiplier == 1 : multiplierGeneral;
	if (!versus && !multiplier) {
		return damage;
	}
	RulesClass const & rules = *RulesClass::Instance;
	if (multiplier) {
		double const firepower = owner->Owner != nullptr ? owner->Owner->FirepowerMultiplier : 1.0;
		damage = Scaled(damage, FPU::Chop_Multiply(FPU::Chop_Multiply(firepower, owner->FirepowerMultiplier),
			Gamma4::Effect_Firepower(owner)));
		if (owner->HasAbility(2)) { // FIREPOWER
			damage = Scaled(damage, rules.VeteranCombat);
		}
		if (owner->CanOccupyFire()) {
			damage = Scaled(damage, static_cast<double>(rules.OccupyDamageMultiplier));
		}
		if (owner->BunkerLinkedItem != nullptr && owner->WhatAmI() != AbstractType::Building) {
			damage = Scaled(damage, static_cast<double>(rules.BunkerDamageMultiplier));
		}
		if (owner->InOpenToppedTransport) {
			damage = Scaled(damage, Delta3::Open_Damage_Multiplier(owner));
		}
	}
	if (versus && target->WhatAmI() == AbstractType::Infantry && static_cast<InfantryClass *>(target)->Crawling
		&& damage > 0) {
		damage = Scaled(damage, warhead->ProneDamage);
		if (damage < 1) {
			damage = 1;
		}
	}
	TechnoTypeClass const * const type = target->GetTechnoType();
	if (multiplier && damage > 0) {
		double armor = target->ArmorMultiplier;
		if (target->Owner != nullptr && type != nullptr) {
			armor = FPU::Chop_Multiply(target->Owner->GetArmorMultiplier(type), target->ArmorMultiplier);
		}
		armor = FPU::Chop_Multiply(armor, FPU::Chop_Multiply(Gamma4::Effect_Armor(target), Delta4::Attached_Armor(target, warhead)));
		if (armor > 0.0) {
			damage = FPU::Ftol(FPU::Chop_Divide(static_cast<double>(damage), armor));
		}
		if (target->HasAbility(1)) { // STRONGER
			damage = FPU::Ftol(FPU::Chop_Divide(static_cast<double>(damage), rules.VeteranArmor));
		}
		if (damage < 1) {
			damage = 1;
		}
	}
	if (versus && type != nullptr) {
		damage = MapClass::GetTotalDamage(damage, warhead, type->Armor, 0);
	}
	return damage < 0 ? 0 : damage;
}

void Reset_Temporal()
{
	warheads.clear();
	versusGeneral = false;
	multiplierGeneral = false;
}

} // namespace Delta6
} // namespace Library
