#include "library/gamma1.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "audio/voxclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/gamma10.h"
#include "library/gamma11.h"
#include "library/gamma12.h"
#include "library/gamma4.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "super/superclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "ui/cctooltip.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

// Not game functions: library Gamma 1's spy effects ([BuildingType]
// SpyEffect.*=) and its per-building Secret Labs ([BuildingType]
// SecretLab.PossibleBoons=, SecretLab.GenerateOnCapture=; [TechnoType]
// Secret.RequiredHouses=, Secret.ForbiddenHouses=); gamma1.h.

namespace Library {
namespace Gamma1 {

namespace {

int const List_Length = 2048;

std::string Upper_Name(char const * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	std::string out = text;
	while (!out.empty() && (out.back() == ' ' || out.back() == '\t')) {
		out.pop_back();
	}
	for (char & c : out) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return out;
}

std::vector<std::string> Name_List(char const * value)
{
	std::vector<std::string> out;
	std::string copy = value;
	for (char * piece = std::strtok(copy.data(), ","); piece != nullptr; piece = std::strtok(nullptr, ",")) {
		std::string const name = Upper_Name(piece);
		if (!name.empty()) {
			out.push_back(name);
		}
	}
	return out;
}

struct SpyKeys
{
	bool Custom = false;
	bool ResetRadar = false;
	bool RevealRadar = false;
	int PowerOutage = 0;
	int MoneyAmount = 0;
	double MoneyPercentage = 0.0;
	bool ResetSupers = false;
	int StolenTechIndex = -1;
	bool UnitVeterancy = false;
	bool RevealProduction = false;
};
std::unordered_map<BuildingTypeClass const *, SpyKeys> Spies;

struct LabKeys
{
	bool HasBoons = false;
	std::vector<std::string> Boons;
	bool GenerateOnCapture = false;
};
std::unordered_map<BuildingTypeClass const *, LabKeys> Labs;

struct BoonKeys
{
	std::vector<std::string> Required; // empty: all
	std::vector<std::string> Forbidden;
};
std::unordered_map<TechnoTypeClass const *, BoonKeys> Boons;

void Say(char const * name)
{
	VoxClass::Play(name, -1, -1);
}

bool Read_List(INIClass * ini, char const * section, char const * key, std::vector<std::string> & out)
{
	std::vector<char> value(List_Length);
	if (ini->ReadString(section, key, "", value.data(), List_Length) <= 0) {
		return false;
	}
	out = Name_List(value.data());
	return true;
}

// A TechnoType by its ID: infantry, vehicle, aircraft or building.
TechnoTypeClass * Techno_Type(std::string const & name)
{
	int index = InfantryTypeClass::FindIndex(name.c_str());
	if (index != -1) {
		return InfantryTypeClass::Array.Items[index];
	}
	index = UnitTypeClass::FindIndex(name.c_str());
	if (index != -1) {
		return UnitTypeClass::Array.Items[index];
	}
	index = AircraftTypeClass::FindIndex(name.c_str());
	if (index != -1) {
		return AircraftTypeClass::Array.Items[index];
	}
	index = BuildingTypeClass::FindIndex(name.c_str());
	if (index != -1) {
		return BuildingTypeClass::Array.Items[index];
	}
	return nullptr;
}

bool Country_Listed(std::vector<std::string> const & list, HouseClass const * house)
{
	if (house == nullptr || house->Type == nullptr) {
		return false;
	}
	int const own = house->Type->ArrayIndex;
	for (std::string const & name : list) {
		if (HouseTypeClass::FindIndexOfName(name.c_str()) == own) {
			return true;
		}
	}
	return false;
}

void Reset_Super(HouseClass * owner, int index)
{
	if (index >= 0 && index < owner->Supers.Count && owner->Supers.Items[index] != nullptr) {
		owner->Supers.Items[index]->Reset();
	}
}

} // namespace

void Read_Spy_And_Lab(TechnoTypeClass const * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (ini == CCINIClass::INI_Rules) {
		// Read afresh with the rules; a map's keys go on top.
		Boons.erase(type);
		if (type->WhatAmI() == AbstractType::BuildingType) {
			Spies.erase(static_cast<BuildingTypeClass const *>(type));
			Labs.erase(static_cast<BuildingTypeClass const *>(type));
		}
	}
	std::vector<std::string> list;
	// Gamma 2 (0.2): named SecretLab.RequiredHouses and .ForbiddenHouses.
	bool const renamed = Gamma_Series() >= 2;
	if (Read_List(ini, section, renamed ? "SecretLab.RequiredHouses" : "Secret.RequiredHouses", list)) {
		Boons[type].Required = list;
	}
	if (Read_List(ini, section, renamed ? "SecretLab.ForbiddenHouses" : "Secret.ForbiddenHouses", list)) {
		Boons[type].Forbidden = list;
	}
	if (type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	BuildingTypeClass const * const building = static_cast<BuildingTypeClass const *>(type);
	bool const known = Spies.count(building) != 0;
	SpyKeys keys = known ? Spies[building] : SpyKeys{};
	keys.Custom = ini->ReadBool(section, "SpyEffect.Custom", keys.Custom);
	keys.ResetRadar = ini->ReadBool(section, "SpyEffect.ResetRadar", keys.ResetRadar);
	keys.RevealRadar = ini->ReadBool(section, "SpyEffect.RevealRadar", keys.RevealRadar);
	keys.PowerOutage = ini->ReadInteger(section, "SpyEffect.PowerOutageDuration", keys.PowerOutage);
	keys.MoneyAmount = ini->ReadInteger(section, "SpyEffect.StolenMoneyAmount", keys.MoneyAmount);
	keys.MoneyPercentage = ini->ReadDouble(section, "SpyEffect.StolenMoneyPercentage", keys.MoneyPercentage);
	keys.ResetSupers = ini->ReadBool(section, "SpyEffect.ResetSuperweapons", keys.ResetSupers);
	keys.StolenTechIndex = ini->ReadInteger(section, "SpyEffect.StolenTechIndex", keys.StolenTechIndex);
	// Gamma 11 (Ares 2.0) replaced it by one key per kind.
	if (!Gamma11::In_Series()) {
		keys.UnitVeterancy = ini->ReadBool(section, "SpyEffect.UnitVeterancy", keys.UnitVeterancy);
	}
	keys.RevealProduction = ini->ReadBool(section, "SpyEffect.RevealProduction", keys.RevealProduction);
	if (known || keys.Custom) {
		Spies[building] = keys;
	}
	LabKeys lab = Labs.count(building) != 0 ? Labs[building] : LabKeys{};
	bool labbed = Labs.count(building) != 0;
	if (Read_List(ini, section, "SecretLab.PossibleBoons", lab.Boons)) {
		lab.HasBoons = true;
		labbed = true;
	}
	bool const capture = ini->ReadBool(section, "SecretLab.GenerateOnCapture", lab.GenerateOnCapture);
	if (capture != lab.GenerateOnCapture) {
		lab.GenerateOnCapture = capture;
		labbed = true;
	}
	if (labbed) {
		Labs[building] = lab;
	}
}

int Lab_Boon_Count(BuildingClass const * lab)
{
	if (lab == nullptr || lab->Type == nullptr) {
		return -1;
	}
	auto const found = Labs.find(lab->Type);
	if (found == Labs.end() || !found->second.HasBoons) {
		return -1;
	}
	return static_cast<int>(found->second.Boons.size());
}

TechnoTypeClass * Lab_Boon(BuildingClass const * lab, int index)
{
	int const count = Lab_Boon_Count(lab);
	if (index < 0 || index >= count) {
		return nullptr;
	}
	return Techno_Type(Labs.find(lab->Type)->second.Boons[static_cast<std::size_t>(index)]);
}

bool Boon_Allowed(TechnoTypeClass const * boon, HouseClass const * owner)
{
	auto const found = Boons.find(boon);
	if (found == Boons.end() || owner == nullptr) {
		return true; // a lab without an owner: any boon, as before
	}
	if (!found->second.Required.empty() && !Country_Listed(found->second.Required, owner)) {
		return false;
	}
	if (!found->second.Forbidden.empty() && Country_Listed(found->second.Forbidden, owner)) {
		return false;
	}
	return true;
}

void Captured_Secret_Lab(BuildingClass * lab)
{
	if (!In_Series() || lab == nullptr || lab->Type == nullptr) {
		return;
	}
	auto const found = Labs.find(lab->Type);
	// Gamma 7 (Ares 0.9): a MultiplayPassive=no owner's only, the first
	// such once.
	if (Gamma7::Lab_Redraws(lab, found != Labs.end() && found->second.GenerateOnCapture)) {
		Draw_Boon(lab);
	}
}

bool Spy_Effects(BuildingClass * building, HouseClass * spyHouse, bool evented)
{
	if (!In_Series() || building == nullptr || spyHouse == nullptr || Spies.empty()) {
		return false;
	}
	auto const found = Spies.find(building->Type);
	if (found == Spies.end() || !found->second.Custom) {
		return false;
	}
	SpyKeys const & keys = found->second;
	BuildingTypeClass * const type = building->Type;
	HouseClass * const owner = building->Owner;
	bool const ownerHere = evented && owner->IsControlledByCurrentPlayer();
	bool const spyHere = evented && spyHouse->IsControlledByCurrentPlayer();
	unsigned const spyBit = 1u << (static_cast<unsigned>(spyHouse->Type->ArrayIndex) & 31u);
	if (spyHere) {
		Say("EVA_BuildingInfiltrated");
	}

	if (keys.ResetRadar) {
		owner->ReshroudMap();
		if (ownerHere && !owner->SpySatActive) {
			Say("EVA_RadarSabotaged");
		}
		if (spyHere && !owner->SpySatActive) {
			Say("EVA_BuildingInfRadarSabotaged");
		}
	}

	if (keys.RevealRadar && type->Radar) {
		// What the owner's buildings and units see now is revealed to the
		// spy; through the engine's spied mask (as a captured or lost radar
		// recounts it) the owner's later reveals reach the spy while the
		// building stands.
		building->DisplayProductionTo |= spyBit;
		owner->RadarVisibleTo |= spyBit;
		// Gamma 4 (0.4): SpyEffect.KeepRadar= keeps it past the building.
		Gamma4::Radar_Spied(type, owner, spyBit);
		for (int i = 0; i < TechnoClass::Array.Count; ++i) {
			TechnoClass * const techno = TechnoClass::Array.Items[i];
			if (techno == nullptr || techno->Owner != owner || techno->InLimbo || !techno->IsOnMap) {
				continue;
			}
			int const sight = techno->GetTechnoType()->Sight;
			if (sight <= 0) {
				continue;
			}
			CoordStruct const where = techno->Location;
			MapClass::Instance.RevealArea2(&where, sight, spyHouse, false, false, false, true, false);
		}
	}

	if (keys.PowerOutage > 0) {
		owner->CreatePowerOutage(keys.PowerOutage);
		if (ownerHere) {
			Say("EVA_PowerSabotaged");
		}
		if (spyHere) {
			Say("EVA_EnemyBasePoweredDown");
		}
	}

	if (keys.MoneyAmount != 0 || keys.MoneyPercentage > 0.0) {
		long const available = owner->Available_Money();
		long amount = keys.MoneyAmount > 0
			? keys.MoneyAmount
			: static_cast<long>(static_cast<double>(available) * keys.MoneyPercentage);
		// Gamma 12 (Ares 3.0): the percentage first, the amount its cap.
		if (Gamma12::In_Series() && keys.MoneyPercentage > 0.0) {
			amount = static_cast<long>(static_cast<double>(available) * keys.MoneyPercentage);
			if (keys.MoneyAmount > 0 && amount > keys.MoneyAmount) {
				amount = keys.MoneyAmount;
			}
		}
		if (amount > available) {
			amount = available;
		}
		if (amount > 0) {
			owner->TakeMoney(static_cast<int>(amount));
			spyHouse->GiveMoney(static_cast<int>(amount));
			if (ownerHere) {
				Say("EVA_CashStolen");
			}
			if (spyHere) {
				Say("EVA_BuildingInfCashStolen");
			}
		}
	}

	if (keys.ResetSupers) {
		Reset_Super(owner, type->SuperWeapon);
		Reset_Super(owner, type->SuperWeapon2);
		for (BuildingTypeClass const * const upgrade : building->Upgrades) {
			if (upgrade != nullptr) {
				Reset_Super(owner, upgrade->SuperWeapon);
				Reset_Super(owner, upgrade->SuperWeapon2);
			}
		}
	}

	// Gamma 7 (0.B): a list of them.
	std::vector<int> techs;
	if (!Gamma7::Stolen_Techs(type, techs) && keys.StolenTechIndex >= 0) {
		techs.push_back(keys.StolenTechIndex);
	}
	bool stolen = false;
	for (int const index : techs) {
		if (index >= 0 && (Gamma_Series() < 2 || index <= 31)) {
			Steal_Tech_Index(spyHouse, index);
			stolen = true;
		}
	}
	if (stolen) {
		spyHouse->RecheckTechTree = true;
		if (ownerHere) {
			Say("EVA_TechnologyStolen");
		}
		if (spyHere) {
			Say("EVA_NewTechnologyAcquired");
		}
	}

	if (keys.UnitVeterancy
		&& (type->Factory == AbstractType::UnitType || type->Factory == AbstractType::InfantryType)) {
		if (type->Factory == AbstractType::UnitType) {
			spyHouse->WarFactoryInfiltrated = true;
		} else {
			spyHouse->BarracksInfiltrated = true;
		}
		spyHouse->RecheckTechTree = true;
		if (spyHouse->IsControlledByCurrentPlayer()) {
			CCToolTip::SidebarDirty = true;
		}
		if (ownerHere) {
			Say("EVA_TechnologyStolen");
		}
	}

	// Gamma 7 (0.B): SpyEffect.SuperWeapon=.
	Gamma7::Spy_Super(building, spyHouse);
	// Gamma 10 (0.E): SpyEffect.SabotageDelay=.
	Gamma10::Sabotage(building);
	// Gamma 11 (2.0): SpyEffect.InfantryVeterancy= to .BuildingVeterancy=.
	if (Gamma11::Spy_Veterancy(building, spyHouse)) {
		spyHouse->RecheckTechTree = true;
		if (spyHouse->IsControlledByCurrentPlayer()) {
			CCToolTip::SidebarDirty = true;
		}
		if (ownerHere) {
			Say("EVA_TechnologyStolen");
		}
	}

	if (keys.RevealProduction) {
		// The engine's own spied mask: the cameo of what the factory makes
		// is drawn over it while selected (DrawInfoTipAndSpiedSelection).
		building->DisplayProductionTo |= spyBit;
	}
	return true;
}

void Reset_Spies()
{
	Spies.clear();
	Labs.clear();
	Boons.clear();
}

} // namespace Gamma1
} // namespace Library
