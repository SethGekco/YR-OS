// Library Delta 3: Phobos 0.3's infantry and shared-ammo keys, batch d-4
// (docs/LIBRARIES.md "Delta 3"): DefaultDisguise= per InfantryType,
// NotHuman.RandomDeathSequence=, Slaved.OwnerWhenMasterKilled= and
// Ammo.Shared=, Ammo.Shared.Group= (the art's prone and deployed firing
// offsets are delta3technos.cpp's). A type without them, or
// Delta_Series() under 3, is gamemd's.

#include "library/delta3.h"

#include "foot/footclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <unordered_map>

namespace Library {
namespace Delta3 {

namespace {

// Slaved.OwnerWhenMasterKilled=.
enum class Fate { Killer, Suicide, Master, Neutral };

struct Keys
{
	InfantryTypeClass * Disguise = nullptr; // DefaultDisguise=
	bool RandomDeath = false;               // NotHuman.RandomDeathSequence=
	Fate SlaveFate = Fate::Killer;          // Slaved.OwnerWhenMasterKilled=
	bool AmmoShared = false;                // Ammo.Shared=
	int AmmoGroup = -1;                     // Ammo.Shared.Group= (-1: any)
};

std::unordered_map<TechnoTypeClass const *, Keys> types;

Keys const * Keys_Of(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr || types.empty()) {
		return nullptr;
	}
	auto const found = types.find(type);
	return found != types.end() ? &found->second : nullptr;
}

char * Trim(char * text)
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

Fate Fate_Of(char const * value, Fate fallback)
{
	if (Platform_Stricmp(value, "killer") == 0) {
		return Fate::Killer;
	}
	if (Platform_Stricmp(value, "suicide") == 0) {
		return Fate::Suicide;
	}
	if (Platform_Stricmp(value, "master") == 0) {
		return Fate::Master;
	}
	if (Platform_Stricmp(value, "neutral") == 0) {
		return Fate::Neutral;
	}
	return fallback;
}

bool Is_Foot(ObjectClass const * object)
{
	return object != nullptr && (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0;
}

} // namespace

void Read_Infantry(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		types.erase(type);
	}
	char const * const section = type->ID;
	static char const * const names[] = {"DefaultDisguise", "NotHuman.RandomDeathSequence",
		"Slaved.OwnerWhenMasterKilled", "Ammo.Shared", "Ammo.Shared.Group"};
	bool const keyed = std::any_of(std::begin(names), std::end(names), [&](char const * name) { return ini->Exists(section, name); });
	if (!keyed) {
		return;
	}
	Keys & keys = types[type];
	char value[128];
	if (type->WhatAmI() == AbstractType::InfantryType) {
		if (ini->ReadString(section, "DefaultDisguise", "", value, sizeof(value)) > 0) {
			char const * const name = Trim(value);
			keys.Disguise = *name == '\0' || Platform_Stricmp(name, "none") == 0 ? nullptr
				: InfantryTypeClass::FindOrAllocate(name);
		}
		keys.RandomDeath = ini->ReadBool(section, "NotHuman.RandomDeathSequence", keys.RandomDeath);
		if (ini->ReadString(section, "Slaved.OwnerWhenMasterKilled", "", value, sizeof(value)) > 0) {
			keys.SlaveFate = Fate_Of(Trim(value), keys.SlaveFate);
		}
	}
	keys.AmmoShared = ini->ReadBool(section, "Ammo.Shared", keys.AmmoShared);
	keys.AmmoGroup = ini->ReadInteger(section, "Ammo.Shared.Group", keys.AmmoGroup);
}

InfantryTypeClass * Default_Disguise(TechnoTypeClass const * type)
{
	Keys const * const keys = Keys_Of(type);
	return keys != nullptr ? keys->Disguise : nullptr;
}

int Infantry_Death(TechnoTypeClass const * type, WarheadTypeClass const * warhead, int stock)
{
	int const chosen = Death_Sequence(warhead, -1);
	if (chosen != -1) {
		return chosen;
	}
	Keys const * const keys = Keys_Of(type);
	if (keys != nullptr && keys->RandomDeath) {
		return stock + ScenarioClass::Instance->Random.RandomRanged(0, 4); // Die1 to Die5
	}
	return stock;
}

bool Slave_Dies(InfantryClass * slave)
{
	Keys const * const keys = slave != nullptr ? Keys_Of(slave->GetTechnoType()) : nullptr;
	if (keys == nullptr || keys->SlaveFate != Fate::Suicide) {
		return false;
	}
	int damage = slave->Health;
	slave->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, false, false, nullptr);
	return true;
}

HouseClass * Slave_House(InfantryClass const * slave, HouseClass * civilian, HouseClass * house)
{
	Keys const * const keys = slave != nullptr ? Keys_Of(slave->GetTechnoType()) : nullptr;
	if (keys == nullptr) {
		return house;
	}
	if (keys->SlaveFate == Fate::Master) {
		return slave->Owner;
	}
	if (keys->SlaveFate == Fate::Neutral && civilian != nullptr) {
		return civilian;
	}
	return house;
}

void Share_Ammo(TechnoClass * transport)
{
	TechnoTypeClass const * const type = transport != nullptr ? transport->GetTechnoType() : nullptr;
	Keys const * const keys = Keys_Of(type);
	if (keys == nullptr || !keys->AmmoShared || !type->OpenTopped) {
		return;
	}
	FootClass * passenger = transport->Passengers.FirstPassenger;
	while (passenger != nullptr && transport->Ammo > 0) {
		TechnoTypeClass const * const own = passenger->GetTechnoType();
		Keys const * const theirs = Keys_Of(own);
		if (theirs != nullptr && theirs->AmmoShared && (keys->AmmoGroup == -1 || theirs->AmmoGroup == keys->AmmoGroup)
			&& own->Ammo > 0 && passenger->Ammo < own->Ammo) {
			--transport->Ammo;
			++passenger->Ammo;
		}
		ObjectClass * const next = passenger->NextObject;
		passenger = Is_Foot(next) ? static_cast<FootClass *>(next) : nullptr;
	}
}

void Reset_Infantry()
{
	types.clear();
}

} // namespace Delta3
} // namespace Library
