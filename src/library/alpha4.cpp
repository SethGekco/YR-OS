#include "library/alpha4.h"

#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "runtime/vectorclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"

#include <cstring>

// Not game functions: library Alpha 4 (alpha4.h).

namespace Library {
namespace Alpha4 {

namespace {

bool In_Series()
{
	return Alpha_Series() >= 4;
}

// A type's name (an ID's length).
using Name = char[0x18 + 1];

enum class Clone
{
	None,
	Money,
	SpySat,
};

// A superweapon type's 1.07 keys, by its ID.
struct SuperKeys
{
	Name ID = "";
	Clone Kind = Clone::None;
	int Money = 0;         // Money=
	bool AutoFire = false; // AutoFire=
};
DynamicVectorClass<SuperKeys *> Supers;

SuperKeys * Keys_Of(char const * id)
{
	for (int index = 0; index < Supers.Count; ++index) {
		if (std::strcmp(Supers.Items[index]->ID, id) == 0) {
			return Supers.Items[index];
		}
	}
	return nullptr;
}

SuperKeys const * Series_Keys_Of(SuperWeaponTypeClass const * type)
{
	return type != nullptr && In_Series() ? Keys_Of(type->ID) : nullptr;
}

SuperKeys const * Clone_Of(SuperWeaponTypeClass const * type, Clone kind)
{
	SuperKeys const * const keys = Series_Keys_Of(type);
	return keys != nullptr && keys->Kind != Clone::None && (kind == Clone::None || keys->Kind == kind) ? keys : nullptr;
}

} // namespace

void Read_Super_Weapon_Type(SuperWeaponTypeClass const * type, INIClass * ini)
{
	char const * const section = type->ID;
	char value[0x80];
	SuperKeys * keys = Keys_Of(section);
	auto const made = [&]() {
		if (keys == nullptr) {
			keys = new SuperKeys;
			std::strncpy(keys->ID, section, sizeof(keys->ID) - 1);
			keys->ID[sizeof(keys->ID) - 1] = '\0';
			Supers.AddItem(keys);
		}
		return keys;
	};
	if (ini->ReadString(section, "Type", "", value, sizeof(value)) != 0) {
		Clone kind = Clone::None;
		if (Platform_Stricmp(value, "Money") == 0) {
			kind = Clone::Money;
		} else if (Platform_Stricmp(value, "SpySat") == 0) {
			kind = Clone::SpySat;
		}
		if (kind != Clone::None || keys != nullptr) {
			made()->Kind = kind;
		}
	}
	if (ini->ReadString(section, "Money", "", value, sizeof(value)) != 0) {
		made()->Money = ini->ReadInteger(section, "Money", 0);
	}
	if (ini->ReadString(section, "AutoFire", "", value, sizeof(value)) != 0) {
		made()->AutoFire = ini->ReadBool(section, "AutoFire", false);
	}
}

bool Is_Clone(SuperWeaponTypeClass const * type)
{
	return Clone_Of(type, Clone::None) != nullptr;
}

bool Is_Money_Clone(SuperWeaponTypeClass const * type)
{
	return Clone_Of(type, Clone::Money) != nullptr;
}

bool Is_Spy_Sat_Clone(SuperWeaponTypeClass const * type)
{
	return Clone_Of(type, Clone::SpySat) != nullptr;
}

int Money(SuperWeaponTypeClass const * type)
{
	SuperKeys const * const keys = Clone_Of(type, Clone::Money);
	return keys != nullptr ? keys->Money : 0;
}

bool Auto_Fires(SuperWeaponTypeClass const * type)
{
	SuperKeys const * const keys = Series_Keys_Of(type);
	return keys != nullptr && keys->AutoFire;
}

bool Auto_Fire(HouseClass * house, SuperClass * super)
{
	if (house == nullptr || super == nullptr || !Auto_Fires(super->Type)) {
		return false;
	}
	if (!super->IsPresent || !super->IsReady || super->IsSuspended) {
		return false;
	}
	int const index = house->Supers.FindItemIndex(super);
	if (index == -1) {
		return false;
	}
	CellStruct center;
	house->GetBaseCenter(&center);
	house->Fire_SW(index, center);
	return true;
}

void Reset()
{
	for (int index = 0; index < Supers.Count; ++index) {
		delete Supers.Items[index];
	}
	Supers.Clear();
}

} // namespace Alpha4
} // namespace Library
