// Library Gamma 11 (Ares 2.0): spy veterancy per kind
// (SpyEffect.InfantryVeterancy=, .VehicleVeterancy=, .NavalVeterancy=,
// .AircraftVeterancy=, .BuildingVeterancy=; new/spyeffects), engineers'
// repair (EngineerRepairable=; new/engineers) and the country's
// GivesBounty= (new/bounty) (gamma11.h).

#include "library/gamma11.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"

#include <unordered_map>

namespace Library {
namespace Gamma11 {

namespace {

unsigned const Naval = 1;
unsigned const Aircraft = 2;
unsigned const Buildings = 4;

struct SpyKeys
{
	bool Infantry = false;
	bool Vehicle = false;
	bool Naval = false;
	bool Aircraft = false;
	bool Building = false;
};

std::unordered_map<TechnoTypeClass const *, SpyKeys> Spies;
std::unordered_map<TechnoTypeClass const *, bool> EngineerRepair; // EngineerRepairable= when given
std::unordered_map<HouseTypeClass const *, bool> Bounty;          // [Country] GivesBounty= when given
std::unordered_map<HouseClass const *, unsigned> Spied;           // the kinds a house builds veteran

// The kind of `type` Spied records (0 for infantry and land vehicles,
// which gamemd's own flags cover).
unsigned Kind_Of(TechnoTypeClass const * type)
{
	switch (type->WhatAmI()) {
	case AbstractType::UnitType:
		return type->Naval ? Naval : 0;
	case AbstractType::AircraftType:
		return Aircraft;
	case AbstractType::BuildingType:
		return Buildings;
	default:
		return 0;
	}
}

} // namespace

void Read_Spy_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (ini->Exists(section, "EngineerRepairable")) {
		auto const found = EngineerRepair.find(type);
		EngineerRepair[type] = ini->ReadBool(section, "EngineerRepairable",
			found != EngineerRepair.end() ? found->second : type->Repairable);
	}
	if (type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	if (!ini->Exists(section, "SpyEffect.InfantryVeterancy") && !ini->Exists(section, "SpyEffect.VehicleVeterancy")
		&& !ini->Exists(section, "SpyEffect.NavalVeterancy") && !ini->Exists(section, "SpyEffect.AircraftVeterancy")
		&& !ini->Exists(section, "SpyEffect.BuildingVeterancy")) {
		return;
	}
	SpyKeys & keys = Spies[type];
	keys.Infantry = ini->ReadBool(section, "SpyEffect.InfantryVeterancy", keys.Infantry);
	keys.Vehicle = ini->ReadBool(section, "SpyEffect.VehicleVeterancy", keys.Vehicle);
	keys.Naval = ini->ReadBool(section, "SpyEffect.NavalVeterancy", keys.Naval);
	keys.Aircraft = ini->ReadBool(section, "SpyEffect.AircraftVeterancy", keys.Aircraft);
	keys.Building = ini->ReadBool(section, "SpyEffect.BuildingVeterancy", keys.Building);
}

void Read_Country_Keys(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	for (int i = 0; i < HouseTypeClass::Array.Count; ++i) {
		HouseTypeClass const * const country = HouseTypeClass::Array.Items[i];
		if (country == nullptr || !ini->Exists(country->ID, "GivesBounty")) {
			continue;
		}
		auto const found = Bounty.find(country);
		Bounty[country] = ini->ReadBool(country->ID, "GivesBounty", found == Bounty.end() || found->second);
	}
}

bool Spy_Veterancy(BuildingClass const * building, HouseClass * spyHouse)
{
	if (!In_Series() || building == nullptr || spyHouse == nullptr || Spies.empty()) {
		return false;
	}
	auto const found = Spies.find(building->Type);
	if (found == Spies.end()) {
		return false;
	}
	SpyKeys const & keys = found->second;
	if (keys.Infantry) {
		spyHouse->BarracksInfiltrated = true;
	}
	if (keys.Vehicle) {
		spyHouse->WarFactoryInfiltrated = true;
	}
	unsigned const kinds = (keys.Naval ? Naval : 0) | (keys.Aircraft ? Aircraft : 0) | (keys.Building ? Buildings : 0);
	if (kinds != 0) {
		Spied[spyHouse] |= kinds;
	}
	return keys.Infantry || keys.Vehicle || kinds != 0;
}

bool Spied_Builds_Veteran(HouseClass const * player, TechnoTypeClass const * type)
{
	if (!In_Series() || player == nullptr || type == nullptr || !type->Trainable || Spied.empty()) {
		return false;
	}
	auto const found = Spied.find(player);
	unsigned const kind = Kind_Of(type);
	return found != Spied.end() && kind != 0 && (found->second & kind) != 0;
}

void Spied_Veteran(TechnoClass * techno)
{
	if (techno != nullptr && Spied_Builds_Veteran(techno->Owner, techno->GetTechnoType()) && techno->Veterancy.Veterancy < 1.0f) {
		techno->Veterancy.SetVeteran(true);
	}
}

bool Engineer_Repairable(TechnoTypeClass const * type)
{
	if (type == nullptr) {
		return false;
	}
	// Outside the series gamemd's (no such test).
	if (!In_Series()) {
		return true;
	}
	if (EngineerRepair.empty()) {
		return type->Repairable;
	}
	auto const found = EngineerRepair.find(type);
	return found != EngineerRepair.end() ? found->second : type->Repairable;
}

bool Gives_Bounty(TechnoClass const * victim)
{
	if (!In_Series() || victim == nullptr || victim->Owner == nullptr || Bounty.empty()) {
		return true;
	}
	auto const found = Bounty.find(victim->Owner->Type);
	return found == Bounty.end() || found->second;
}

void Spies_Cleared()
{
	Spied.clear();
}

void Reset_Spies()
{
	Spies.clear();
	EngineerRepair.clear();
	Bounty.clear();
	Spied.clear();
}

} // namespace Gamma11
} // namespace Library
