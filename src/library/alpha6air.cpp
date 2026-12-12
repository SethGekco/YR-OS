#include "library/alpha6.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "runtime/vectorclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <cstring>

// Not game functions: library Alpha 6's air-to-air combat (alpha6.h).

namespace Library {
namespace Alpha6 {

namespace {

bool In_Series()
{
	return Alpha_Series() >= 6;
}

// An aircraft type's AACombat=, by its ID.
struct AirKeys
{
	char ID[0x18 + 1] = "";
	bool AACombat = false;
};

DynamicVectorClass<AirKeys *> Airs;

AirKeys * Air_Keys_Of(char const * id)
{
	for (int index = 0; index < Airs.Count; ++index) {
		if (std::strcmp(Airs.Items[index]->ID, id) == 0) {
			return Airs.Items[index];
		}
	}
	return nullptr;
}

} // namespace

void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini)
{
	Read_Upgrade_Type(type, ini);
	if (type->WhatAmI() != AbstractType::AircraftType) {
		return;
	}
	char value[0x20];
	AirKeys * keys = Air_Keys_Of(type->ID);
	if (ini->ReadString(type->ID, "AACombat", "", value, sizeof(value)) == 0) {
		return;
	}
	if (keys == nullptr) {
		keys = new AirKeys;
		std::strncpy(keys->ID, type->ID, sizeof(keys->ID) - 1);
		Airs.AddItem(keys);
	}
	keys->AACombat = ini->ReadBool(type->ID, "AACombat", keys->AACombat);
}

bool Air_To_Air(AircraftClass * aircraft)
{
	if (!In_Series() || aircraft == nullptr || aircraft->Type == nullptr || !aircraft->Type->Fighter) {
		return false;
	}
	AirKeys const * const keys = Air_Keys_Of(aircraft->Type->ID);
	if (keys == nullptr || !keys->AACombat) {
		return false;
	}
	for (int index = 0; index < 2; ++index) {
		WeaponStruct const * const slot = aircraft->GetWeapon(index);
		WeaponTypeClass const * const weapon = slot != nullptr ? slot->WeaponType : nullptr;
		if (weapon != nullptr && weapon->Projectile != nullptr && weapon->Projectile->AA) {
			return true;
		}
	}
	return false;
}

void Reset_Air()
{
	for (int index = 0; index < Airs.Count; ++index) {
		delete Airs.Items[index];
	}
	Airs.Clear();
}

} // namespace Alpha6
} // namespace Library
