// Library Delta 6 (Phobos 0.5): the weapons a warhead's kill sets off;
// delta6.h.
//
// - A warhead's KillWeapon= (none): when it kills a techno, the weapon's
//   warhead goes off at the techno's place, the killer firing it (Delta 3's
//   Detonate_At: no projectile, as RevengeWeapon=); KillWeapon.OnFirer=
//   (none) on the killer's place. KillWeapon.AffectsHouse= and
//   .OnFirer.AffectsHouse= (all; none, owner/self, allies/ally, team,
//   enemies/enemy, all) the victim's house as seen from the killer's;
//   KillWeapon.AffectsTarget= and .OnFirer.AffectsTarget= (all; none,
//   aircraft, buildings, infantry, units, all) the victim's kind. A kill
//   by no techno (an animation's, a house's) fires KillWeapon= whatever
//   the lists say and not .OnFirer=.
// - A TechnoType's SuppressKillWeapons= (no): its death sets off neither;
//   SuppressKillWeapons.Types= (all) only those weapons.
// TechnoClass::ReceiveDamage's death, after RevengeWeapon=.

#include "library/delta6.h"

#include "library/delta3.h"

#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "platform/stricmp.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <algorithm>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta6 {

namespace {

unsigned const KillsAircraft = 1;
unsigned const KillsBuildings = 2;
unsigned const KillsInfantry = 4;
unsigned const KillsUnits = 8;
unsigned const KillsAll = 15;

struct KillKeys
{
	WeaponTypeClass * Weapon = nullptr;  // KillWeapon=
	WeaponTypeClass * OnFirer = nullptr; // KillWeapon.OnFirer=
	int Houses = Delta3::HousesAll;      // KillWeapon.AffectsHouse=
	int FirerHouses = Delta3::HousesAll; // KillWeapon.OnFirer.AffectsHouse=
	unsigned Targets = KillsAll;         // KillWeapon.AffectsTarget=
	unsigned FirerTargets = KillsAll;    // KillWeapon.OnFirer.AffectsTarget=
};

struct SuppressKeys
{
	bool Suppress = false;                 // SuppressKillWeapons=
	std::vector<WeaponTypeClass *> Types;  // SuppressKillWeapons.Types=
};

std::unordered_map<WarheadTypeClass const *, KillKeys> kills;
std::unordered_map<TechnoTypeClass const *, SuppressKeys> suppressed;

char * Trimmed(char * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	char * end = text + std::strlen(text);
	while (end > text && (end[-1] == ' ' || end[-1] == '\t')) {
		*--end = '\0';
	}
	return text;
}

WeaponTypeClass * Read_Weapon(INIClass * ini, char const * section, char const * key, WeaponTypeClass * fallback)
{
	char value[64];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return fallback;
	}
	char * const name = Trimmed(value);
	return *name == '\0' || Platform_Stricmp(name, "none") == 0 ? nullptr : WeaponTypeClass::FindOrAllocate(name);
}

int Read_Houses(INIClass * ini, char const * section, char const * key, int fallback)
{
	char value[128];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return fallback;
	}
	int const mask = Delta3::House_Mask(value);
	return mask >= 0 ? mask : fallback;
}

unsigned Read_Targets(INIClass * ini, char const * section, char const * key, unsigned fallback)
{
	char value[128];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return fallback;
	}
	static struct {
		char const * Name;
		unsigned Bits;
	} const names[] = {{"none", 0}, {"aircraft", KillsAircraft}, {"buildings", KillsBuildings},
		{"infantry", KillsInfantry}, {"units", KillsUnits}, {"all", KillsAll}};
	unsigned mask = 0;
	for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
		char * const name = Trimmed(word);
		bool known = false;
		for (auto const & entry : names) {
			if (Platform_Stricmp(name, entry.Name) == 0) {
				mask |= entry.Bits;
				known = true;
			}
		}
		if (!known) {
			return fallback;
		}
	}
	return mask;
}

unsigned Kind_Of(TechnoClass const * techno)
{
	switch (techno->WhatAmI()) {
	case AbstractType::Aircraft:
		return KillsAircraft;
	case AbstractType::Building:
		return KillsBuildings;
	case AbstractType::Infantry:
		return KillsInfantry;
	case AbstractType::Unit:
		return KillsUnits;
	default:
		return 0;
	}
}

bool Suppressed(TechnoClass const * victim, WeaponTypeClass const * weapon)
{
	auto const found = suppressed.find(victim->GetTechnoType());
	if (found == suppressed.end() || !found->second.Suppress) {
		return false;
	}
	std::vector<WeaponTypeClass *> const & types = found->second.Types;
	return types.empty() || std::find(types.begin(), types.end(), weapon) != types.end();
}

void Detonate_Kill(WeaponTypeClass * weapon, Vector3D<int> const & where, TechnoClass * firer, HouseClass * house)
{
	Delta3::Detonate_At(weapon->Warhead, weapon->Damage, where, firer, house, nullptr);
}

} // namespace

void (*Kill_Detonation)(WeaponTypeClass * weapon, Vector3D<int> const & where, TechnoClass * firer, HouseClass * house)
	= &Detonate_Kill;

void Read_Kill_Warhead(WarheadTypeClass * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	static char const * const names[] = {"KillWeapon", "KillWeapon.OnFirer", "KillWeapon.AffectsHouse",
		"KillWeapon.OnFirer.AffectsHouse", "KillWeapon.AffectsTarget", "KillWeapon.OnFirer.AffectsTarget"};
	bool any = kills.count(warhead) != 0;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	KillKeys & keys = kills[warhead];
	keys.Weapon = Read_Weapon(ini, section, "KillWeapon", keys.Weapon);
	keys.OnFirer = Read_Weapon(ini, section, "KillWeapon.OnFirer", keys.OnFirer);
	keys.Houses = Read_Houses(ini, section, "KillWeapon.AffectsHouse", keys.Houses);
	keys.FirerHouses = Read_Houses(ini, section, "KillWeapon.OnFirer.AffectsHouse", keys.FirerHouses);
	keys.Targets = Read_Targets(ini, section, "KillWeapon.AffectsTarget", keys.Targets);
	keys.FirerTargets = Read_Targets(ini, section, "KillWeapon.OnFirer.AffectsTarget", keys.FirerTargets);
	if (keys.Weapon == nullptr && keys.OnFirer == nullptr) {
		kills.erase(warhead);
	}
}

void Read_Kill_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (!ini->Exists(section, "SuppressKillWeapons") && !ini->Exists(section, "SuppressKillWeapons.Types")) {
		return;
	}
	SuppressKeys & keys = suppressed[type];
	keys.Suppress = ini->ReadBool(section, "SuppressKillWeapons", keys.Suppress);
	char value[512];
	if (ini->ReadString(section, "SuppressKillWeapons.Types", "", value, sizeof(value)) > 0) {
		keys.Types.clear();
		for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
			char * const name = Trimmed(word);
			if (*name != '\0' && Platform_Stricmp(name, "none") != 0) {
				keys.Types.push_back(WeaponTypeClass::FindOrAllocate(name));
			}
		}
	}
}

void Kill_Weapons(TechnoClass * victim, ObjectClass * attacker, WarheadTypeClass const * warhead, HouseClass * house)
{
	if (kills.empty() || !In_Series() || victim == nullptr || warhead == nullptr) {
		return;
	}
	auto const found = kills.find(warhead);
	if (found == kills.end()) {
		return;
	}
	KillKeys const keys = found->second;
	TechnoClass * const killer = AbstractClass::AsTechno(attacker);
	HouseClass * const theirs = killer != nullptr ? killer->Owner : house;
	unsigned const kind = Kind_Of(victim);
	if (keys.Weapon != nullptr && keys.Weapon->Warhead != nullptr && !Suppressed(victim, keys.Weapon)
		&& (killer == nullptr
			|| ((keys.Targets & kind) != 0 && Delta3::House_Affected(keys.Houses, killer->Owner, victim->Owner)))) {
		Vector3D<int> where;
		victim->GetCoords(&where);
		Kill_Detonation(keys.Weapon, where, killer, theirs);
	}
	if (keys.OnFirer != nullptr && keys.OnFirer->Warhead != nullptr && killer != nullptr && killer->IsAlive
		&& !Suppressed(victim, keys.OnFirer) && (keys.FirerTargets & kind) != 0
		&& Delta3::House_Affected(keys.FirerHouses, killer->Owner, victim->Owner)) {
		Vector3D<int> where;
		killer->GetCoords(&where);
		Kill_Detonation(keys.OnFirer, where, killer, killer->Owner);
	}
}

void Reset_Kill()
{
	kills.clear();
	suppressed.clear();
}

} // namespace Delta6
} // namespace Library
