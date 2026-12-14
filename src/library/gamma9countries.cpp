// Library Gamma 9 (Ares 0.D): countries' multiplayer start (sidescountries/
// startinmultiplayer: StartInMultiplayer.Types=, .WithConst=,
// [General] StartInMultiplayerUnitCost=), the computer's random country
// (sidescountries/uicountry: AIRandomSelectionWeight=) and the vehicles
// CanDrive= soldiers may take (killingdrivers: CanBeDriven=, KillDriver=
// honouring AffectsAllies= and AffectsEnemies=); gamma9.h.

#include "library/gamma9.h"

#include "library/alpha1.h"
#include "library/gamma1.h"
#include "library/gamma11.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "rules/rulesclass.h"
#include "runtime/debuglog.h"
#include "runtime/gamenew.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"
#include "text/stricmp.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Gamma9 {

namespace {

struct CountryKeys
{
	bool TypesGiven = false;
	std::vector<std::string> Types; // empty when given: <none>
	bool WithConst = false;
	int Weight = 1;        // RandomSelectionWeight=
	bool AiWeightGiven = false;
	int AiWeight = 1;      // AIRandomSelectionWeight=
	int CanBeDriven = -1;  // -1: MultiplayPassive
};

std::unordered_map<std::string, CountryKeys> Countries; // by upper-case ID
int UnitCost = -1; // [General] StartInMultiplayerUnitCost=

std::string Upper(char const * text)
{
	std::string upper = text != nullptr ? text : "";
	for (char & c : upper) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return upper;
}

CountryKeys const * Keys_Of(HouseTypeClass const * country)
{
	if (!In_Series() || country == nullptr) {
		return nullptr;
	}
	auto const found = Countries.find(Upper(country->ID));
	return found != Countries.end() ? &found->second : nullptr;
}

std::string Trimmed(char const * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	std::string value = text;
	while (!value.empty() && (value.back() == ' ' || value.back() == '\t')) {
		value.pop_back();
	}
	return value;
}

} // namespace

void Read_Country_Keys(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	char value[0x400];
	if (ini->ReadString("General", "StartInMultiplayerUnitCost", "", value, sizeof(value)) != 0) {
		UnitCost = ini->ReadInteger("General", "StartInMultiplayerUnitCost", UnitCost);
	}
	for (int i = 0; i < HouseTypeClass::Array.Count && i < Gamma1::MaxCountries; ++i) {
		HouseTypeClass const * const country = HouseTypeClass::Array.Items[i];
		char const * const section = country->ID;
		if (ini->GetSection(section) == nullptr) {
			continue;
		}
		CountryKeys & keys = Countries[Upper(section)];
		if (ini->ReadString(section, "StartInMultiplayer.Types", "", value, sizeof(value)) != 0) {
			keys.TypesGiven = true;
			keys.Types.clear();
			for (char * token = std::strtok(value, ","); token != nullptr; token = std::strtok(nullptr, ",")) {
				std::string const name = Trimmed(token);
				if (!name.empty() && Game_stricmp(name.c_str(), "<none>") != 0) {
					keys.Types.push_back(name);
				}
			}
		}
		keys.WithConst = ini->ReadBool(section, "StartInMultiplayer.WithConst", keys.WithConst);
		keys.Weight = ini->ReadInteger(section, "RandomSelectionWeight", keys.Weight);
		if (ini->ReadString(section, "AIRandomSelectionWeight", "", value, sizeof(value)) != 0) {
			keys.AiWeightGiven = true;
			keys.AiWeight = ini->ReadInteger(section, "AIRandomSelectionWeight", keys.AiWeight);
		}
		if (ini->ReadString(section, "CanBeDriven", "", value, sizeof(value)) != 0) {
			keys.CanBeDriven = ini->ReadBool(section, "CanBeDriven", false) ? 1 : 0;
		}
	}
}

bool Start_Types(HouseClass const * house, DynamicVectorClass<UnitTypeClass *> & units,
	DynamicVectorClass<InfantryTypeClass *> & infantry)
{
	CountryKeys const * const keys = house != nullptr ? Keys_Of(house->Type) : nullptr;
	if (keys == nullptr || !keys->TypesGiven) {
		return false;
	}
	units.Clear();
	infantry.Clear();
	for (std::string const & name : keys->Types) {
		bool found = false;
		for (int i = 0; i < UnitTypeClass::Array.Count && !found; ++i) {
			UnitTypeClass * const type = UnitTypeClass::Array.Items[i];
			if (Game_stricmp(type->ID, name.c_str()) == 0) {
				units.AddItem(type);
				found = true;
			}
		}
		for (int i = 0; i < InfantryTypeClass::Array.Count && !found; ++i) {
			InfantryTypeClass * const type = InfantryTypeClass::Array.Items[i];
			if (Game_stricmp(type->ID, name.c_str()) == 0) {
				infantry.AddItem(type);
				found = true;
			}
		}
	}
	return true;
}

int Start_Budget(int average, int count, int stock)
{
	if (!In_Series()) {
		return stock;
	}
	if (UnitCost >= 0) {
		return UnitCost * count;
	}
	Debug::Log("StartInMultiplayerUnitCost: the inferred average unit cost is %d\n", average);
	return stock;
}

bool Starts_With_Yard(HouseTypeClass const * country)
{
	CountryKeys const * const keys = Keys_Of(country);
	return keys != nullptr && keys->WithConst;
}

bool Start_With_Yard(HouseClass * house)
{
	if (house == nullptr || !Starts_With_Yard(house->Type) || RulesClass::Instance == nullptr) {
		return false;
	}
	BuildingTypeClass * const yard = house->FirstBuildableFromArray(RulesClass::Instance->BuildConst);
	if (yard == nullptr) {
		return false; // gamemd's base unit then
	}
	BuildingClass * const building = GameNew<BuildingClass>(yard, house);
	if (building == nullptr) {
		return false;
	}
	CoordStruct centre;
	if (!building->Unlimbo(*house->GetBaseCenterCoords(&centre), static_cast<DirType>(0))) {
		delete building;
		return false;
	}
	return true;
}

int Random_AI_Country(MPGameModeClass * mode)
{
	if (!In_Series() || dynamic_cast<MPCooperativeClass *>(mode) != nullptr || Alpha1::More_Countries()) {
		return -1;
	}
	bool given = false;
	for (auto const & entry : Countries) {
		given = given || entry.second.AiWeightGiven;
	}
	if (!given) {
		return -1; // RandomSelectionWeight= (Gamma 1) alone
	}
	auto weight_of = [](HouseTypeClass const * country) {
		CountryKeys const * const keys = Keys_Of(country);
		int const weight = keys == nullptr ? 1 : (keys->AiWeightGiven ? keys->AiWeight : keys->Weight);
		return weight > 0 ? weight : 0;
	};
	int total = 0;
	for (int i = 0; i < HouseTypeClass::Array.Count && i < Gamma1::MaxCountries; ++i) {
		HouseTypeClass const * const country = HouseTypeClass::Array.Items[i];
		if (country != nullptr && country->Multiplay) {
			total += weight_of(country);
		}
	}
	if (total <= 0) {
		return -1;
	}
	int left = ScenarioClass::Instance->Random.RandomRanged(0, total - 1);
	for (int i = 0; i < HouseTypeClass::Array.Count && i < Gamma1::MaxCountries; ++i) {
		HouseTypeClass const * const country = HouseTypeClass::Array.Items[i];
		if (country == nullptr || !country->Multiplay) {
			continue;
		}
		int const weight = weight_of(country);
		if (left < weight) {
			return i;
		}
		left -= weight;
	}
	return -1;
}

bool Drivable(TechnoClass const * vehicle)
{
	if (!In_Series() || vehicle == nullptr || vehicle->Owner == nullptr || vehicle->Owner->Type == nullptr) {
		return false;
	}
	CountryKeys const * const keys = Keys_Of(vehicle->Owner->Type);
	if (keys != nullptr && keys->CanBeDriven != -1) {
		return keys->CanBeDriven == 1;
	}
	return vehicle->Owner->Type->MultiplayPassive;
}

bool Driver_Spared(WarheadTypeClass const * warhead, HouseClass const * firer, HouseClass const * victim)
{
	if (!In_Series() || warhead == nullptr || firer == nullptr || victim == nullptr) {
		return false;
	}
	// Gamma 11 (Ares 2.0): AffectsOwner= for the firer's own.
	if (!Gamma11::Affects_House(warhead, firer, victim) && firer->IsAlliedWith(victim)) {
		return true;
	}
	return Gamma1::Spares_Enemy(warhead, firer, victim);
}

void Reset_Countries()
{
	Countries.clear();
	UnitCost = -1;
}

} // namespace Gamma9
} // namespace Library
