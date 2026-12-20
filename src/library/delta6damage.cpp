// Library Delta 6 (Phobos 0.5): damage multipliers by the firer's relation
// to the target and by health; delta6.h.
//
// - [CombatDamage] DamageOwnerMultiplier=, DamageAlliesMultiplier=,
//   DamageEnemiesMultiplier= (1.0 each); DamageOwnerMultiplier.NotAffectsEnemies=
//   and DamageAlliesMultiplier.NotAffectsEnemies= (the base key's); and
//   each base key's .Berzerk= (the base key's).
// - [Warhead] DamageOwnerMultiplier=, DamageAlliesMultiplier= (the
//   [CombatDamage] key, or its .NotAffectsEnemies= when the warhead's
//   AffectsEnemies= is no), DamageEnemiesMultiplier= ([CombatDamage]'s),
//   the three .Berzerk= ([CombatDamage]'s .Berzerk=),
//   DamageSourceHealthMultiplier= and DamageTargetHealthMultiplier= (0.0).
// - The damage a techno takes (TechnoClass::ReceiveDamage, before the
//   armour; not damage that ignores defences, nor a heal: modelled) is
//   multiplied by the warhead's value for the target's owner seen from the
//   firing house (the attacker's owner, else the attacking house): the
//   owner's, an ally's (not the firer's own house) or an enemy's; the
//   .Berzerk= set when the firing techno is berserk (modelled: the page
//   does not say whose berserk); plus the firer's health share times
//   DamageSourceHealthMultiplier=, plus the target's times
//   DamageTargetHealthMultiplier=. No firing house: the relation's part is
//   1.0 (modelled). Cut to a whole number (modelled); 0 or less does no
//   damage (modelled: the armour's 1 at least is not given).

#include "library/delta6.h"

#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "runtime/fpu.h"
#include "techno/technoclass.h"
#include "types/warheadtypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

enum Relation { Own = 0, Allied = 1, Enemy = 2 };

struct Given
{
	bool Set = false;
	double Value = 1.0;
};

struct General
{
	double Base[3] = {1.0, 1.0, 1.0};          // DamageOwner/Allies/EnemiesMultiplier=
	Given NotAffectsEnemies[2];                // .NotAffectsEnemies= (owner, allies)
	Given Berzerk[3];                          // .Berzerk=
};

struct WarheadDamage
{
	bool AffectsEnemies = true;                // AffectsEnemies=
	Given Base[3];
	Given Berzerk[3];
	double SourceHealth = 0.0;                 // DamageSourceHealthMultiplier=
	double TargetHealth = 0.0;                 // DamageTargetHealthMultiplier=
};

General general;
bool generalGiven = false;
std::unordered_map<WarheadTypeClass const *, WarheadDamage> warheads;

char const * const BaseKeys[3] = {"DamageOwnerMultiplier", "DamageAlliesMultiplier", "DamageEnemiesMultiplier"};
char const * const BerzerkKeys[3] = {"DamageOwnerMultiplier.Berzerk", "DamageAlliesMultiplier.Berzerk",
	"DamageEnemiesMultiplier.Berzerk"};
char const * const NotAffectsKeys[2] = {"DamageOwnerMultiplier.NotAffectsEnemies",
	"DamageAlliesMultiplier.NotAffectsEnemies"};

void Read_Given(INIClass * ini, char const * section, char const * key, Given & given)
{
	if (ini->Exists(section, key)) {
		given.Set = true;
		given.Value = ini->ReadDouble(section, key, given.Value);
	}
}

double General_Base(int relation, bool affectsEnemies)
{
	if (!affectsEnemies && relation != Enemy && general.NotAffectsEnemies[relation].Set) {
		return general.NotAffectsEnemies[relation].Value;
	}
	return general.Base[relation];
}

double General_Berzerk(int relation)
{
	return general.Berzerk[relation].Set ? general.Berzerk[relation].Value : general.Base[relation];
}

} // namespace

void Read_Damage_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	char const * const section = "CombatDamage";
	for (int relation = 0; relation < 3; ++relation) {
		general.Base[relation] = ini->ReadDouble(section, BaseKeys[relation], general.Base[relation]);
		Read_Given(ini, section, BerzerkKeys[relation], general.Berzerk[relation]);
		generalGiven = generalGiven || ini->Exists(section, BaseKeys[relation])
			|| ini->Exists(section, BerzerkKeys[relation]);
	}
	for (int relation = 0; relation < 2; ++relation) {
		Read_Given(ini, section, NotAffectsKeys[relation], general.NotAffectsEnemies[relation]);
		generalGiven = generalGiven || ini->Exists(section, NotAffectsKeys[relation]);
	}
}

void Read_Damage_Warhead(WarheadTypeClass * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	bool any = warheads.count(warhead) != 0 || ini->Exists(section, "DamageSourceHealthMultiplier")
		|| ini->Exists(section, "DamageTargetHealthMultiplier") || ini->Exists(section, "AffectsEnemies");
	for (int relation = 0; relation < 3; ++relation) {
		any = any || ini->Exists(section, BaseKeys[relation]) || ini->Exists(section, BerzerkKeys[relation]);
	}
	if (!any) {
		return;
	}
	WarheadDamage & keys = warheads[warhead];
	keys.AffectsEnemies = ini->ReadBool(section, "AffectsEnemies", keys.AffectsEnemies);
	for (int relation = 0; relation < 3; ++relation) {
		Read_Given(ini, section, BaseKeys[relation], keys.Base[relation]);
		Read_Given(ini, section, BerzerkKeys[relation], keys.Berzerk[relation]);
	}
	keys.SourceHealth = ini->ReadDouble(section, "DamageSourceHealthMultiplier", keys.SourceHealth);
	keys.TargetHealth = ini->ReadDouble(section, "DamageTargetHealthMultiplier", keys.TargetHealth);
}

int Multiplied_Damage(TechnoClass const * target, int damage, WarheadTypeClass const * warhead,
	ObjectClass const * attacker, HouseClass const * attackingHouse)
{
	if (!In_Series() || target == nullptr || damage <= 0 || (!generalGiven && warheads.empty())) {
		return damage;
	}
	WarheadDamage const * keys = nullptr;
	if (warhead != nullptr && !warheads.empty()) {
		auto const found = warheads.find(warhead);
		keys = found != warheads.end() ? &found->second : nullptr;
	}
	TechnoClass const * firer = nullptr;
	if (attacker != nullptr && (attacker->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) {
		firer = static_cast<TechnoClass const *>(attacker);
	}
	HouseClass const * const house = firer != nullptr && firer->Owner != nullptr ? firer->Owner : attackingHouse;
	double multiplier = 1.0;
	if (house != nullptr && target->Owner != nullptr) {
		int const relation = target->Owner == house ? Own : house->IsAlliedWith(target->Owner) ? Allied : Enemy;
		bool const affectsEnemies = keys == nullptr || keys->AffectsEnemies;
		if (firer != nullptr && firer->Berzerk) {
			multiplier = keys != nullptr && keys->Berzerk[relation].Set ? keys->Berzerk[relation].Value
																	   : General_Berzerk(relation);
		} else {
			multiplier = keys != nullptr && keys->Base[relation].Set ? keys->Base[relation].Value
																	: General_Base(relation, affectsEnemies);
		}
	}
	if (keys != nullptr && keys->SourceHealth != 0.0 && firer != nullptr) {
		multiplier = FPU::Chop_Add(multiplier, FPU::Chop_Multiply(firer->GetHealthPercentage(), keys->SourceHealth));
	}
	if (keys != nullptr && keys->TargetHealth != 0.0) {
		multiplier = FPU::Chop_Add(multiplier, FPU::Chop_Multiply(target->GetHealthPercentage(), keys->TargetHealth));
	}
	if (multiplier == 1.0) {
		return damage;
	}
	int const result = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(damage), multiplier));
	return result > 0 ? result : 0;
}

void Reset_Damage()
{
	general = General{};
	generalGiven = false;
	warheads.clear();
}

} // namespace Delta6
} // namespace Library
