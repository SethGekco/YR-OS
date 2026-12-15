// Library Delta 4 (Phobos 0.4): weapon selection and firing keys
// (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// [CombatDamage] ROF.RandomDelay= and [Weapon] ROF.RandomDelay= (frames,
// one number or a "low,high" range; default 0,2): the random frames
// TechnoClass::GetROF adds to a rearm (gamemd 0 to 2). [Weapon]
// KickOutPassengers= (yes): an aircraft with passengers drops them when it
// fires that weapon (gamemd); no: it fires. [TechnoType]
// ForceWeapon.Cloaked= and ForceWeapon.Disguised= (-1, else the weapon's
// index): that weapon against a cloaked (or cloaking) target, a disguised
// one, ahead of SelectWeapon's own choice (Delta 3's
// ForceWeapon.Naval.Decloaked= is asked first).

#include "library/delta4.h"

#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <unordered_map>

namespace Library {
namespace Delta4 {

namespace {

struct Range
{
	int Low = 0;
	int High = 2;
};

struct WeaponKeys
{
	bool RofSet = false;
	Range Rof;               // ROF.RandomDelay=
	bool KickOut = true;     // KickOutPassengers=
};

struct TechnoKeys
{
	int Cloaked = -1;   // ForceWeapon.Cloaked=
	int Disguised = -1; // ForceWeapon.Disguised=
};

std::unordered_map<WeaponTypeClass const *, WeaponKeys> weapons;
std::unordered_map<TechnoTypeClass const *, TechnoKeys> technos;
Range combat; // [CombatDamage] ROF.RandomDelay=

WeaponKeys const * Keys_Of(WeaponTypeClass const * weapon)
{
	if (weapons.empty() || weapon == nullptr || !In_Series()) {
		return nullptr;
	}
	auto const found = weapons.find(weapon);
	return found != weapons.end() ? &found->second : nullptr;
}

// "2" or "1,4" (the two kept in order).
bool Read_Range(INIClass * ini, char const * section, char const * key, Range & range)
{
	char value[64];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return false;
	}
	int low = 0;
	int high = 0;
	int const count = std::sscanf(value, "%d , %d", &low, &high);
	if (count <= 0) {
		return false;
	}
	if (count == 1) {
		high = low;
	}
	range.Low = low < high ? low : high;
	range.High = low < high ? high : low;
	return true;
}

} // namespace

int ROF_Random_Delay(WeaponTypeClass const * weapon)
{
	Randomizer & random = ScenarioClass::Instance->Random;
	if (!In_Series()) {
		return random.RandomRanged(0, 2);
	}
	WeaponKeys const * const keys = Keys_Of(weapon);
	Range const & range = keys != nullptr && keys->RofSet ? keys->Rof : combat;
	return random.RandomRanged(range.Low, range.High);
}

bool Kicks_Out(TechnoClass * techno, int weaponIndex)
{
	if (!In_Series() || weapons.empty() || techno == nullptr) {
		return true;
	}
	WeaponStruct const * const slot = techno->GetWeapon(weaponIndex);
	WeaponKeys const * const keys = slot != nullptr ? Keys_Of(slot->WeaponType) : nullptr;
	return keys == nullptr || keys->KickOut;
}

int Forced_Weapon(TechnoClass const * techno, TechnoClass const * target)
{
	if (!In_Series() || technos.empty() || techno == nullptr || target == nullptr) {
		return -1;
	}
	auto const found = technos.find(techno->GetTechnoType());
	if (found == technos.end()) {
		return -1;
	}
	TechnoKeys const & keys = found->second;
	if (keys.Cloaked >= 0 && target->CloakState != 0) {
		return keys.Cloaked;
	}
	if (keys.Disguised >= 0 && target->IsDisguised()) {
		return keys.Disguised;
	}
	return -1;
}

void Read_Weapon_Firing(WeaponTypeClass const * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = weapon->ID;
	if (weapons.count(weapon) == 0 && !ini->Exists(section, "ROF.RandomDelay")
		&& !ini->Exists(section, "KickOutPassengers")) {
		return;
	}
	WeaponKeys & keys = weapons[weapon];
	keys.RofSet = Read_Range(ini, section, "ROF.RandomDelay", keys.Rof) || keys.RofSet;
	keys.KickOut = ini->ReadBool(section, "KickOutPassengers", keys.KickOut);
}

void Read_Techno_Weapons(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (technos.count(type) == 0 && !ini->Exists(section, "ForceWeapon.Cloaked")
		&& !ini->Exists(section, "ForceWeapon.Disguised")) {
		return;
	}
	TechnoKeys & keys = technos[type];
	keys.Cloaked = ini->ReadInteger(section, "ForceWeapon.Cloaked", keys.Cloaked);
	keys.Disguised = ini->ReadInteger(section, "ForceWeapon.Disguised", keys.Disguised);
}

void Read_Combat(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	Read_Range(ini, "CombatDamage", "ROF.RandomDelay", combat);
}

void Reset_Weapons()
{
	weapons.clear();
	technos.clear();
	combat = Range();
}

} // namespace Delta4
} // namespace Library
