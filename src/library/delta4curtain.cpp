// Library Delta 4 (Phobos 0.4): the Iron Curtain and the Force Shield on
// organic objects, and shrapnel aimed like its weapon (docs/LIBRARIES.md
// "Delta 4"); delta4.h.
//
// [CombatDamage] IronCurtain.EffectOnOrganics= and
// ForceShield.EffectOnOrganics= (kill | invulnerable | ignore; kill),
// IronCurtain.KillOrganicsWarhead= and ForceShield.KillOrganicsWarhead=
// (else C4Warhead=); per TechnoType IronCurtain.Effect=, .KillWarhead=,
// ForceShield.Effect=, .KillWarhead= (else the globals). They hold for
// infantry and Organic=yes units (gamemd: always killed by C4Warhead=).
// invulnerable: shielded like a vehicle; ignore: nothing happens.
//
// [CombatDamage] ForceShield.KeptOnDeploy= (no) and the types' own: a
// force shield goes over to what the techno deploys or undeploys into
// only when yes (Delta 3's carry, which took it with the Iron Curtain's
// key).
//
// [Projectile] Shrapnel.UseWeaponTargeting= (no): the ShrapnelWeapon=
// picks objects by the target's LegalTarget=, the warhead's Verses
// against its armor (not 0) and the weapon's CanTarget= and
// CanTargetHouses= in place of gamemd's "not an ally".

#include "library/delta4.h"

#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/alpha8.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "platform/stricmp.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta4 {

namespace {

struct Curtain {
	int Effect = -1;                    // kill 0, invulnerable 1, ignore 2; -1 unset
	WarheadTypeClass * Warhead = nullptr; // the kill warhead
};

Curtain globalCurtain[2]; // [0] the Iron Curtain, [1] the Force Shield
std::unordered_map<TechnoTypeClass const *, Curtain> curtainTypes[2];
std::unordered_map<BulletTypeClass const *, bool> shrapnelAims; // Shrapnel.UseWeaponTargeting=
bool shieldKept = false; // [CombatDamage] ForceShield.KeptOnDeploy=
std::unordered_map<TechnoTypeClass const *, bool> shieldKeptTypes;

int Effect_Named(char const * value)
{
	if (Platform_Stricmp(value, "kill") == 0) {
		return 0;
	}
	if (Platform_Stricmp(value, "invulnerable") == 0) {
		return 1;
	}
	if (Platform_Stricmp(value, "ignore") == 0) {
		return 2;
	}
	return -1;
}

bool Organic(TechnoClass const * techno)
{
	return techno->WhatAmI() == AbstractType::Infantry || techno->GetTechnoType()->Organic;
}

void Read_Curtain(INIClass * ini, char const * section, char const * effectKey, char const * warheadKey, Curtain & curtain)
{
	char value[128];
	if (ini->ReadString(section, effectKey, "", value, sizeof(value)) > 0) {
		int const effect = Effect_Named(value);
		if (effect != -1) {
			curtain.Effect = effect;
		}
	}
	if (ini->ReadString(section, warheadKey, "", value, sizeof(value)) > 0) {
		curtain.Warhead = Platform_Stricmp(value, "none") == 0 ? nullptr : WarheadTypeClass::FindOrAllocate(value);
	}
}

} // namespace

int Curtain_Effect(TechnoClass const * techno, bool forceShield)
{
	if (!In_Series() || techno == nullptr || !Organic(techno)) {
		return -1;
	}
	int const which = forceShield ? 1 : 0;
	auto const found = curtainTypes[which].find(techno->GetTechnoType());
	if (found != curtainTypes[which].end() && found->second.Effect != -1) {
		return found->second.Effect;
	}
	return globalCurtain[which].Effect;
}

WarheadTypeClass * Curtain_Warhead(TechnoClass const * techno, bool forceShield, WarheadTypeClass * stock)
{
	if (!In_Series() || techno == nullptr) {
		return stock;
	}
	int const which = forceShield ? 1 : 0;
	auto const found = curtainTypes[which].find(techno->GetTechnoType());
	if (found != curtainTypes[which].end() && found->second.Warhead != nullptr) {
		return found->second.Warhead;
	}
	return globalCurtain[which].Warhead != nullptr ? globalCurtain[which].Warhead : stock;
}

bool Force_Shield_Kept(TechnoTypeClass const * type)
{
	auto const found = shieldKeptTypes.find(type);
	return found != shieldKeptTypes.end() ? found->second : shieldKept;
}

bool Shrapnel_Hits(BulletClass const * bullet, WeaponTypeClass const * weapon, ObjectClass * object)
{
	TechnoClass * const firer = bullet->Owner;
	auto const found = shrapnelAims.find(bullet->Type);
	if (!In_Series() || found == shrapnelAims.end() || !found->second) {
		return !firer->Owner->IsAlliedWith(object);
	}
	if (!object->GetType()->LegalTarget) {
		return false;
	}
	WarheadTypeClass const * const warhead = weapon->Warhead;
	if (warhead != nullptr) {
		int armor = object->GetType()->Armor;
		if (TechnoClass const * const techno = AbstractClass::AsTechno(object)) {
			armor = Delta2::Armor_Of(techno, techno->GetTechnoType()->Armor, warhead);
		}
		if (Alpha8::Verse(warhead, armor) == 0.0) {
			return false;
		}
	}
	return Delta3::Can_Target(firer, weapon, object);
}

void Read_Curtain_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	Read_Curtain(ini, "CombatDamage", "IronCurtain.EffectOnOrganics", "IronCurtain.KillOrganicsWarhead", globalCurtain[0]);
	Read_Curtain(ini, "CombatDamage", "ForceShield.EffectOnOrganics", "ForceShield.KillOrganicsWarhead", globalCurtain[1]);
	shieldKept = ini->ReadBool("CombatDamage", "ForceShield.KeptOnDeploy", shieldKept);
}

void Read_Curtain_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[2][2] = {
		{"IronCurtain.Effect", "IronCurtain.KillWarhead"}, {"ForceShield.Effect", "ForceShield.KillWarhead"}};
	for (int which = 0; which < 2; ++which) {
		if (curtainTypes[which].count(type) == 0 && !ini->Exists(section, names[which][0])
			&& !ini->Exists(section, names[which][1])) {
			continue;
		}
		Read_Curtain(ini, section, names[which][0], names[which][1], curtainTypes[which][type]);
	}
	if (ini->Exists(section, "ForceShield.KeptOnDeploy")) {
		shieldKeptTypes[type] = ini->ReadBool(section, "ForceShield.KeptOnDeploy", Force_Shield_Kept(type));
	}
}

void Read_Shrapnel_Keys(BulletTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "Shrapnel.UseWeaponTargeting")) {
		return;
	}
	shrapnelAims[type] = ini->ReadBool(type->ID, "Shrapnel.UseWeaponTargeting", false);
}

void Reset_Curtain()
{
	globalCurtain[0] = Curtain();
	globalCurtain[1] = Curtain();
	curtainTypes[0].clear();
	curtainTypes[1].clear();
	shrapnelAims.clear();
	shieldKept = false;
	shieldKeptTypes.clear();
}

} // namespace Delta4
} // namespace Library
