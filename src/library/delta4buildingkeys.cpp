// Library Delta 4 (Phobos 0.4): building type keys (docs/LIBRARIES.md
// "Delta 4"); delta4.h.
//
// [BuildingType] ConsideredVehicle=: whether the building counts as a
// vehicle (BuildingTypeClass::IsVehicle; gamemd: a 1x1 building with
// UndeploysInto=). Every gamemd answer that asks follows it: counted
// with the vehicles, no "base under attack" when hit, selected like a
// unit, no EVA when captured. The tactical drag selection still asks for
// UndeploysInto= as gamemd does.
//
// AllowAirstrike= (CanC4= when not given): whether an Airstrike=
// warhead's weapon is picked against the building (TechnoClass's weapon
// choice) and the MigAttackCursor= cursor shown over it.
//
// SpyEffect.Custom= (no; Ares' key, read here too) with
// SpyEffect.VictimSuperWeapon= and SpyEffect.InfiltratorSuperWeapon=:
// the infiltrated building's owner's and the spy's house's weapon of that
// type goes off at the building's cell (BuildingClass::Infiltrate, before
// the other effects), its readiness lent and its charge left as it is
// (Delta 3's Launch_Unready); a house without the weapon fires nothing.
//
// 0.4's fix: SpySat=yes counts on an upgrade placed on the building too
// (HouseClass::UpdateSpySat; placing an upgrade asks for the recheck).
// 0.4's fixes: no EVA_BuildingCaptured for a building counted as a
// vehicle (Quiet_Capture, BuildingClass's change of owner; the radar
// event stays); a superweapon building the map places starts with its
// SuperAnim=, not SuperAnimThree= (Map_Placing, BuildingClass::Place).

#include "library/delta4.h"

#include "building/buildingclass.h"
#include "game/globals.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/delta3.h"
#include "super/superclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <string>
#include <unordered_map>

namespace Library {
namespace Delta4 {

namespace {

std::unordered_map<TechnoTypeClass const *, bool> consideredVehicles; // ConsideredVehicle=
std::unordered_map<TechnoTypeClass const *, bool> airstrikes;         // AllowAirstrike=

struct Spy_Keys
{
	bool Custom = false;     // SpyEffect.Custom=
	std::string Victim;      // SpyEffect.VictimSuperWeapon=
	std::string Infiltrator; // SpyEffect.InfiltratorSuperWeapon=
};
std::unordered_map<TechnoTypeClass const *, Spy_Keys> spies;

void Fire_At(HouseClass * house, std::string const & name, CellStruct const & cell)
{
	if (house == nullptr || name.empty()) {
		return;
	}
	if (SuperClass * const super = Delta3::Super_Named(house, name.c_str())) {
		Delta3::Launch_Unready(super, cell, house == HouseClass::CurrentPlayer);
	}
}

} // namespace

bool const & Allows_Airstrike(BuildingTypeClass const * type)
{
	if (!airstrikes.empty() && In_Series()) {
		auto const found = airstrikes.find(type);
		if (found != airstrikes.end()) {
			return found->second;
		}
	}
	return type->CanC4;
}

bool Quiet_Capture(BuildingTypeClass const * type)
{
	return In_Series() && type != nullptr && type->IsVehicle();
}

bool Map_Placing()
{
	return In_Series() && Unsorted::ScenarioInit != 0;
}

bool Upgrade_SpySat(BuildingClass const * building)
{
	if (!In_Series() || building == nullptr) {
		return false;
	}
	for (BuildingTypeClass const * upgrade : building->Upgrades) {
		if (upgrade != nullptr && upgrade->SpySat) {
			return true;
		}
	}
	return false;
}

void Spy_Supers(BuildingClass * building, HouseClass * spyHouse)
{
	if (spies.empty() || !In_Series() || building == nullptr) {
		return;
	}
	auto const found = spies.find(building->Type);
	if (found == spies.end() || !found->second.Custom) {
		return;
	}
	CoordStruct at;
	building->GetCoords(&at);
	CellStruct const cell{static_cast<short>(at.X / 256), static_cast<short>(at.Y / 256)};
	Fire_At(building->Owner, found->second.Victim, cell);
	Fire_At(spyHouse, found->second.Infiltrator, cell);
}

int Considered_Vehicle(BuildingTypeClass const * type)
{
	if (consideredVehicles.empty() || !In_Series()) {
		return -1;
	}
	auto const found = consideredVehicles.find(type);
	return found == consideredVehicles.end() ? -1 : found->second ? 1 : 0;
}

bool Target_Vehicle(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || techno->WhatAmI() != AbstractType::Building) {
		return false;
	}
	BuildingTypeClass const * const type = static_cast<BuildingClass const *>(techno)->Type;
	return type != nullptr && type->IsVehicle();
}

bool Fires_At_Air(BuildingClass const * building, ObjectClass const * object)
{
	if (!In_Series() || building == nullptr || object == nullptr || building->Type == nullptr
		|| building->Type->EMPulseCannon || !object->IsInAir()) {
		return false;
	}
	WeaponTypeClass const * const weapon = const_cast<BuildingClass *>(building)->GetWeapon(0)->WeaponType;
	return weapon != nullptr && weapon->Projectile != nullptr && weapon->Projectile->AA;
}

void Read_Building_Type_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	char const * const section = type->ID;
	BuildingTypeClass const * const building = static_cast<BuildingTypeClass const *>(type);
	if (ini->Exists(section, "AllowAirstrike")) {
		auto const given = airstrikes.find(type);
		airstrikes[type] = ini->ReadBool(section, "AllowAirstrike",
			given != airstrikes.end() ? given->second : building->CanC4);
	}
	if (ini->Exists(section, "SpyEffect.Custom") || ini->Exists(section, "SpyEffect.VictimSuperWeapon")
		|| ini->Exists(section, "SpyEffect.InfiltratorSuperWeapon")) {
		Spy_Keys & keys = spies[type];
		keys.Custom = ini->ReadBool(section, "SpyEffect.Custom", keys.Custom);
		char value[0x80];
		if (ini->ReadString(section, "SpyEffect.VictimSuperWeapon", "", value, sizeof(value)) > 0) {
			keys.Victim = value;
		}
		if (ini->ReadString(section, "SpyEffect.InfiltratorSuperWeapon", "", value, sizeof(value)) > 0) {
			keys.Infiltrator = value;
		}
	}
	if (!ini->Exists(section, "ConsideredVehicle")) {
		return;
	}
	auto const found = consideredVehicles.find(type);
	bool const current = found != consideredVehicles.end()
		? found->second
		: building->IsVehicle();
	consideredVehicles[type] = ini->ReadBool(section, "ConsideredVehicle", current);
}

void Reset_Building_Type_Keys()
{
	consideredVehicles.clear();
	airstrikes.clear();
	spies.clear();
}

} // namespace Delta4
} // namespace Library
