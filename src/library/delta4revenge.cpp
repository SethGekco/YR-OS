// Library Delta 4 (Phobos 0.4): the revenge weapon (docs/LIBRARIES.md
// "Delta 4"); delta4.h.
//
// [TechnoType] RevengeWeapon= goes off on whoever dealt the blow that
// killed it (TechnoClass::ReceiveDamage, the techno now dead): only from
// another techno still alive, of a house RevengeWeapon.AffectsHouses=
// (all) lists. Its warhead goes off on the killer with the weapon's
// Damage, the dead techno the source (Delta 3's Detonate_On; modelled:
// the page says "fired on"). [Warhead] SuppressRevengeWeapons= (no): a
// killing blow by this warhead fires none, of the weapons
// SuppressRevengeWeapons.Types= lists when it lists any. Revenge weapons
// granted by attached effects wait for AttachEffect.

#include "library/delta4.h"

#include "ini/iniclass.h"
#include "library/delta3.h"
#include "library/delta6.h"
#include "platform/stricmp.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstring>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta4 {

namespace {

struct Revenge_Keys {
	WeaponTypeClass * Weapon = nullptr;     // RevengeWeapon=
	int Houses = Delta3::HousesAll;         // RevengeWeapon.AffectsHouses=
};

struct Suppression {
	bool Suppress = false;                   // SuppressRevengeWeapons=
	std::vector<WeaponTypeClass const *> Types; // SuppressRevengeWeapons.Types=
};

std::unordered_map<TechnoTypeClass const *, Revenge_Keys> revenges;
std::unordered_map<WarheadTypeClass const *, Suppression> suppressions;

bool Suppressed(WarheadTypeClass const * warhead, WeaponTypeClass const * weapon)
{
	auto const found = suppressions.find(warhead);
	if (found == suppressions.end() || !found->second.Suppress) {
		return false;
	}
	std::vector<WeaponTypeClass const *> const & types = found->second.Types;
	if (types.empty()) {
		return true;
	}
	for (WeaponTypeClass const * type : types) {
		if (type == weapon) {
			return true;
		}
	}
	return false;
}

} // namespace

WeaponTypeClass * Revenge_Weapon(TechnoClass const * victim, ObjectClass * attacker, WarheadTypeClass const * warhead)
{
	if (!In_Series() || revenges.empty() || victim == nullptr || attacker == nullptr) {
		return nullptr;
	}
	auto const found = revenges.find(victim->GetTechnoType());
	if (found == revenges.end() || found->second.Weapon == nullptr || found->second.Weapon->Warhead == nullptr) {
		return nullptr;
	}
	TechnoClass const * const killer = AbstractClass::AsTechno(attacker);
	if (killer == nullptr || killer == victim || !killer->IsAlive) {
		return nullptr;
	}
	if (!Delta3::House_Affected(found->second.Houses, victim->Owner, killer->Owner)) {
		return nullptr;
	}
	if (warhead != nullptr && Suppressed(warhead, found->second.Weapon)) {
		return nullptr;
	}
	return found->second.Weapon;
}

void Revenge(TechnoClass * victim, ObjectClass * attacker, WarheadTypeClass const * warhead)
{
	WeaponTypeClass * const weapon = Revenge_Weapon(victim, attacker, warhead);
	if (weapon != nullptr) {
		Delta3::Detonate_On(weapon->Warhead, weapon->Damage, AbstractClass::AsTechno(attacker), victim);
	}
	// The attached effects' RevengeWeapon= (delta4effects.cpp), gathered
	// first, by the same rules.
	TechnoClass * const killer = AbstractClass::AsTechno(attacker);
	if (!In_Series() || victim == nullptr || killer == nullptr || killer == victim) {
		return;
	}
	std::vector<WeaponTypeClass *> granted;
	int houses = Delta3::HousesAll;
	for (int i = 0; WeaponTypeClass * const each = Attached_Revenge(victim, i, &houses); ++i) {
		if (each->Warhead != nullptr && Delta3::House_Affected(houses, victim->Owner, killer->Owner)
			&& (warhead == nullptr || !Suppressed(warhead, each))) {
			granted.push_back(each);
		}
	}
	for (WeaponTypeClass * const each : granted) {
		if (!killer->IsAlive) {
			break;
		}
		Delta3::Detonate_On(each->Warhead, each->Damage, killer, victim);
	}
}

void Read_Revenge_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (revenges.count(type) == 0 && !ini->Exists(section, "RevengeWeapon")
		&& !ini->Exists(section, "RevengeWeapon.AffectsHouses") && !Delta6::Given(ini, section, "RevengeWeapon.AffectsHouse")) {
		return;
	}
	Revenge_Keys & keys = revenges[type];
	char value[256];
	if (ini->ReadString(section, "RevengeWeapon", "", value, sizeof(value)) > 0) {
		keys.Weapon = Platform_Stricmp(value, "none") == 0 ? nullptr : WeaponTypeClass::FindOrAllocate(value);
	}
	// LIBRARY Delta6 (Phobos 0.5): renamed RevengeWeapon.AffectsHouse=.
	if (ini->ReadString(section, Delta6::Key(ini, section, "RevengeWeapon.AffectsHouse", "RevengeWeapon.AffectsHouses"), "",
			value, sizeof(value)) > 0) {
		int const mask = Delta3::House_Mask(value);
		if (mask != -1) {
			keys.Houses = mask;
		}
	}
}

void Read_Revenge_Warhead(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	if (suppressions.count(warhead) == 0 && !ini->Exists(section, "SuppressRevengeWeapons")
		&& !ini->Exists(section, "SuppressRevengeWeapons.Types")) {
		return;
	}
	Suppression & keys = suppressions[warhead];
	keys.Suppress = ini->ReadBool(section, "SuppressRevengeWeapons", keys.Suppress);
	char value[512];
	if (ini->ReadString(section, "SuppressRevengeWeapons.Types", "", value, sizeof(value)) > 0) {
		keys.Types.clear();
		for (char * name = std::strtok(value, ","); name != nullptr; name = std::strtok(nullptr, ",")) {
			while (*name == ' ' || *name == '\t') {
				++name;
			}
			std::size_t length = std::strlen(name);
			while (length > 0 && (name[length - 1] == ' ' || name[length - 1] == '\t')) {
				name[--length] = '\0';
			}
			if (*name != '\0' && Platform_Stricmp(name, "none") != 0) {
				keys.Types.push_back(WeaponTypeClass::FindOrAllocate(name));
			}
		}
	}
}

void Reset_Revenge()
{
	revenges.clear();
	suppressions.clear();
}

} // namespace Delta4
} // namespace Library
