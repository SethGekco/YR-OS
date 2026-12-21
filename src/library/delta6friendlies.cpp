// Library Delta 6 (Phobos 0.5): "Weapons now support AttackFriendlies and
// AttackCursorOnFriendlies"; delta6.h.
//
// [Weapon] AttackFriendlies= and AttackCursorOnFriendlies= (unset: the
// firer's TechnoType values, as gamemd's): when set they take the place of
// the firer's for that weapon. The weapon is the one the firer picks
// against the target (SelectWeapon) where gamemd asks the type's value:
// the auto-target tests (TechnoClass::CanAutoTargetObject and
// TryAutoTargetObject), the cursor's (TechnoClass's mouse test, which has
// the weapon) and Delta 4's AttackFriendlies= hold on a target (Update).

#include "library/delta6.h"

#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

struct Friendly_Keys
{
	int Friendlies = -1; // -1 unset
	int Cursor = -1;
};

std::unordered_map<WeaponTypeClass const *, Friendly_Keys> weapons;

Friendly_Keys const * Keys_Of(WeaponTypeClass const * weapon)
{
	if (weapons.empty() || weapon == nullptr || !In_Series()) {
		return nullptr;
	}
	auto const found = weapons.find(weapon);
	return found != weapons.end() ? &found->second : nullptr;
}

WeaponTypeClass const * Weapon_Against(TechnoClass const * techno, AbstractClass * target)
{
	TechnoClass * const firer = const_cast<TechnoClass *>(techno);
	WeaponStruct const * const slot = firer->GetWeapon(firer->SelectWeapon(target));
	return slot != nullptr ? slot->WeaponType : nullptr;
}

} // namespace

void Read_Friendlies_Weapon(WeaponTypeClass * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = weapon->ID;
	bool const friendlies = ini->Exists(section, "AttackFriendlies");
	bool const cursor = ini->Exists(section, "AttackCursorOnFriendlies");
	if (!friendlies && !cursor) {
		return;
	}
	Friendly_Keys & keys = weapons[weapon];
	if (friendlies) {
		keys.Friendlies = ini->ReadBool(section, "AttackFriendlies", keys.Friendlies == 1) ? 1 : 0;
	}
	if (cursor) {
		keys.Cursor = ini->ReadBool(section, "AttackCursorOnFriendlies", keys.Cursor == 1) ? 1 : 0;
	}
}

bool Weapon_Friendlies(WeaponTypeClass const * weapon, bool stock)
{
	Friendly_Keys const * const keys = Keys_Of(weapon);
	return keys != nullptr && keys->Friendlies != -1 ? keys->Friendlies != 0 : stock;
}

bool Weapon_Cursor_Friendlies(WeaponTypeClass const * weapon, bool stock)
{
	Friendly_Keys const * const keys = Keys_Of(weapon);
	return keys != nullptr && keys->Cursor != -1 ? keys->Cursor != 0 : stock;
}

bool Attack_Friendlies(TechnoClass const * techno, AbstractClass * target, bool stock)
{
	if (weapons.empty() || !In_Series() || techno == nullptr) {
		return stock;
	}
	return Weapon_Friendlies(Weapon_Against(techno, target), stock);
}

void Reset_Friendlies()
{
	weapons.clear();
}

} // namespace Delta6
} // namespace Library
