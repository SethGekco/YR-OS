#include "library/alpha7.h"

#include "abstract/abstractclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "object/objectclass.h"
#include "platform/stricmp.h"
#include "runtime/vectorclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <cstring>

// Not game functions: library Alpha 7's weapon cursors
// (Add_Custom_Cursor_for_Weapon.htm; alpha7.h).

namespace Library {
namespace Alpha7 {

namespace {

// A weapon's Cursor=, by the weapon's ID.
struct WeaponKeys
{
	char ID[0x20];
	char Cursor[0x20];

	bool operator==(WeaponKeys const & other) const
	{
		return std::strcmp(ID, other.ID) == 0;
	}
	bool operator!=(WeaponKeys const & other) const
	{
		return !(*this == other);
	}
};
DynamicVectorClass<WeaponKeys> Weapons;

WeaponKeys const * Weapon_Keys_Of(char const * id)
{
	for (int index = 0; index < Weapons.Count; ++index) {
		if (std::strcmp(Weapons.Items[index].ID, id) == 0) {
			return &Weapons.Items[index];
		}
	}
	return nullptr;
}

// The cursor a Cursor= name gives: a [MouseCursors] entry's own; an
// executable's action name its number read as a cursor's ("engine remap
// actions from in name list number to in cursor list number": "you will
// see another image"); -1 for another name.
int Cursor_Named(char const * name)
{
	int const custom = Alpha2::Custom_Action(name);
	if (custom != -1) {
		return Alpha2::Custom_Cursor(custom);
	}
	for (int index = 0; index < 73; ++index) {
		if (Platform_Stricmp(name, SWActionNames[index]) == 0) {
			return index;
		}
	}
	return -1;
}

} // namespace

void Read_Weapon_Type(WeaponTypeClass const * weapon, INIClass * ini)
{
	char value[0x20];
	if (weapon == nullptr || ini->ReadString(weapon->ID, "Cursor", "", value, sizeof(value)) == 0) {
		return;
	}
	for (int index = 0; index < Weapons.Count; ++index) {
		if (std::strcmp(Weapons.Items[index].ID, weapon->ID) == 0) {
			std::strcpy(Weapons.Items[index].Cursor, value);
			return;
		}
	}
	WeaponKeys keys;
	std::memset(&keys, 0, sizeof(keys));
	std::strncpy(keys.ID, weapon->ID, sizeof(keys.ID) - 1);
	std::strcpy(keys.Cursor, value);
	Weapons.AddItem(keys);
}

int Weapon_Cursor(int action)
{
	// The attacks' (5, the target in range or not; 6): "unit will always
	// set this attack cursor". The primary weapon's only ("Currently only
	// Primary weapon cursor is working"); of the selected objects the first
	// with one (the help: "the most important cursor", modelled).
	if (!Renamed() || (action != 5 && action != 6) || Weapons.Count == 0) {
		return -1;
	}
	for (int index = 0; index < ObjectClass::CurrentObjects.Count; ++index) {
		ObjectClass * const object = ObjectClass::CurrentObjects.Items[index];
		if (object == nullptr || (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
			continue;
		}
		WeaponStruct * const primary = static_cast<TechnoClass *>(object)->GetWeapon(0);
		if (primary == nullptr || primary->WeaponType == nullptr) {
			continue;
		}
		WeaponKeys const * const keys = Weapon_Keys_Of(primary->WeaponType->ID);
		if (keys != nullptr) {
			int const cursor = Cursor_Named(keys->Cursor);
			if (cursor != -1) {
				return cursor;
			}
		}
	}
	return -1;
}

void Reset_Cursors()
{
	Weapons.Clear();
}

} // namespace Alpha7
} // namespace Library
