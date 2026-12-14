#include "library/gamma1.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/gamma5.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "side/sideclass.h"
#include "super/superweapontypeclass.h"
#include "team/reinforcements.h"
#include "unittype/unittypeclass.h"

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

// Not game functions: library Gamma 1's side and country sections (the
// manual's "Sides & Countries"); gamma1.h.

namespace Library {
namespace Gamma1 {

namespace {

// A side section's keys, by the side's name.
struct SideKeys
{
	std::string Side;
	std::string Disguise; // DefaultDisguise=
	std::string Crew;     // Crew=
	std::string Engineer;   // Engineer= (Gamma 5)
	std::string Technician; // Technician= (Gamma 5)
	bool HasDivisor = false;
	int Divisor = 0;      // SurvivorDivisor=
	bool HasDefenses = false;
	std::vector<std::string> Defenses; // AI.BaseDefenses=
	bool HasCounts = false;
	std::vector<int> Counts;           // AI.BaseDefenseCounts=
	bool HasDropTypes = false;
	std::vector<std::string> DropTypes; // ParaDrop.Types=
	bool HasDropNum = false;
	std::vector<int> DropNum;           // ParaDrop.Num=
	std::string Aircraft;               // ParaDrop.Aircraft= (Gamma 2)
	std::string Parachute;              // Parachute.Anim= (Gamma 2)
};
std::vector<SideKeys> Sides;

// A country section's keys, by the country's name.
struct CountryKeys
{
	std::string Country;
	int Weight = 1; // RandomSelectionWeight=
	bool HasPlants = false;
	std::vector<std::string> Plants; // AI.PowerPlants=
	// Gamma 2's (Ares 0.2):
	bool HasDropTypes = false;
	std::vector<std::string> DropTypes; // ParaDrop.Types=
	bool HasDropNum = false;
	std::vector<int> DropNum;           // ParaDrop.Num=
	std::string Aircraft;               // ParaDrop.Aircraft=
	std::string Parachute;              // Parachute.Anim=
};
std::vector<CountryKeys> Countries;

// Set while Para_Drop sends a plane of vehicles.
bool DroppingUnits = false;

SideKeys const * Keys_Of(int side)
{
	if (!In_Series() || side < 0 || side >= SideClass::Array.Count) {
		return nullptr;
	}
	char const * const name = SideClass::Array.Items[side]->ID;
	for (SideKeys const & keys : Sides) {
		if (keys.Side == name) {
			return &keys;
		}
	}
	return nullptr;
}

CountryKeys const * Country_Of(char const * country)
{
	if (!In_Series() || country == nullptr) {
		return nullptr;
	}
	for (CountryKeys const & keys : Countries) {
		if (keys.Country == country) {
			return &keys;
		}
	}
	return nullptr;
}

template<class Keys>
Keys & Made(std::vector<Keys> & all, std::string Keys::*name, char const * section)
{
	for (Keys & keys : all) {
		if (keys.*name == section) {
			return keys;
		}
	}
	all.emplace_back();
	all.back().*name = section;
	return all.back();
}

std::string Trimmed(char const * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	std::string name(text);
	while (!name.empty() && (name.back() == ' ' || name.back() == '\t')) {
		name.pop_back();
	}
	return name;
}

// The names of a list, blanks about each trimmed, empty ones left out.
std::vector<std::string> Names(char * value)
{
	std::vector<std::string> names;
	for (char * token = std::strtok(value, ","); token != nullptr; token = std::strtok(nullptr, ",")) {
		std::string name = Trimmed(token);
		if (!name.empty()) {
			names.push_back(name);
		}
	}
	return names;
}

std::vector<int> Numbers(char * value)
{
	std::vector<int> numbers;
	for (char * token = std::strtok(value, ","); token != nullptr; token = std::strtok(nullptr, ",")) {
		numbers.push_back(std::atoi(token));
	}
	return numbers;
}

// Ares 0.1 to 0.4 add a [Side] Crew= or DefaultDisguise= type to the
// infantry types (read with them); Gamma 5 (0.5, migration) only finds it.
void Add_Listed(std::string const & name)
{
	if (Gamma_Series() >= 5 || name.empty() || Platform_Stricmp(name.c_str(), "none") == 0) {
		return;
	}
	InfantryTypeClass::FindOrAllocate(name.c_str());
}

InfantryTypeClass * Infantry(std::string const & name)
{
	if (name.empty()) {
		return nullptr;
	}
	int const index = InfantryTypeClass::FindIndex(name.c_str());
	return index != -1 ? InfantryTypeClass::Array.Items[index] : nullptr;
}

BuildingTypeClass * Building(std::string const & name)
{
	int const index = BuildingTypeClass::FindIndex(name.c_str());
	return index != -1 ? BuildingTypeClass::Array.Items[index] : nullptr;
}

} // namespace

void Read_Sides(CCINIClass * ini)
{
	if (ini == nullptr) {
		return;
	}
	char value[0x400];
	for (int side = 0; side < SideClass::Array.Count; ++side) {
		char const * const section = SideClass::Array.Items[side]->ID;
		if (ini->GetSection(section) == nullptr) {
			continue;
		}
		if (ini->ReadString(section, "DefaultDisguise", "", value, 0x20) != 0) {
			Made(Sides, &SideKeys::Side, section).Disguise = Trimmed(value);
			Add_Listed(Trimmed(value));
		}
		if (ini->ReadString(section, "Crew", "", value, 0x20) != 0) {
			Made(Sides, &SideKeys::Side, section).Crew = Trimmed(value);
			Add_Listed(Trimmed(value));
		}
		if (Gamma_Series() >= 5 && ini->ReadString(section, "Engineer", "", value, 0x20) != 0) {
			Made(Sides, &SideKeys::Side, section).Engineer = Trimmed(value);
		}
		if (Gamma_Series() >= 5 && ini->ReadString(section, "Technician", "", value, 0x20) != 0) {
			Made(Sides, &SideKeys::Side, section).Technician = Trimmed(value);
		}
		if (ini->ReadString(section, "SurvivorDivisor", "", value, sizeof(value)) != 0) {
			SideKeys & keys = Made(Sides, &SideKeys::Side, section);
			keys.HasDivisor = true;
			keys.Divisor = ini->ReadInteger(section, "SurvivorDivisor", 0);
		}
		if (ini->ReadString(section, "AI.BaseDefenses", "", value, sizeof(value)) != 0) {
			SideKeys & keys = Made(Sides, &SideKeys::Side, section);
			keys.HasDefenses = true;
			keys.Defenses = Names(value);
		}
		if (ini->ReadString(section, "AI.BaseDefenseCounts", "", value, sizeof(value)) != 0) {
			SideKeys & keys = Made(Sides, &SideKeys::Side, section);
			keys.HasCounts = true;
			keys.Counts = Numbers(value);
		}
		if (ini->ReadString(section, "ParaDrop.Types", "", value, sizeof(value)) != 0) {
			SideKeys & keys = Made(Sides, &SideKeys::Side, section);
			keys.HasDropTypes = true;
			keys.DropTypes = Names(value);
		}
		if (ini->ReadString(section, "ParaDrop.Num", "", value, sizeof(value)) != 0) {
			SideKeys & keys = Made(Sides, &SideKeys::Side, section);
			keys.HasDropNum = true;
			keys.DropNum = Numbers(value);
		}
		if (Gamma2::In_Series() && ini->ReadString(section, "ParaDrop.Aircraft", "", value, sizeof(value)) != 0) {
			Made(Sides, &SideKeys::Side, section).Aircraft = Trimmed(value);
		}
		if (Gamma2::In_Series() && ini->ReadString(section, "Parachute.Anim", "", value, sizeof(value)) != 0) {
			Made(Sides, &SideKeys::Side, section).Parachute = Trimmed(value);
		}
	}
	for (int country = 0; country < HouseTypeClass::Array.Count && country < MaxCountries; ++country) {
		char const * const section = HouseTypeClass::Array.Items[country]->ID;
		if (ini->GetSection(section) == nullptr) {
			continue;
		}
		if (ini->ReadString(section, "RandomSelectionWeight", "", value, sizeof(value)) != 0) {
			Made(Countries, &CountryKeys::Country, section).Weight = ini->ReadInteger(section, "RandomSelectionWeight", 1);
		}
		if (ini->ReadString(section, "AI.PowerPlants", "", value, sizeof(value)) != 0) {
			CountryKeys & keys = Made(Countries, &CountryKeys::Country, section);
			keys.HasPlants = true;
			keys.Plants = Names(value);
		}
		if (!Gamma2::In_Series()) {
			continue;
		}
		if (ini->ReadString(section, "ParaDrop.Types", "", value, sizeof(value)) != 0) {
			CountryKeys & keys = Made(Countries, &CountryKeys::Country, section);
			keys.HasDropTypes = true;
			keys.DropTypes = Names(value);
		}
		if (ini->ReadString(section, "ParaDrop.Num", "", value, sizeof(value)) != 0) {
			CountryKeys & keys = Made(Countries, &CountryKeys::Country, section);
			keys.HasDropNum = true;
			keys.DropNum = Numbers(value);
		}
		if (ini->ReadString(section, "ParaDrop.Aircraft", "", value, sizeof(value)) != 0) {
			Made(Countries, &CountryKeys::Country, section).Aircraft = Trimmed(value);
		}
		if (ini->ReadString(section, "Parachute.Anim", "", value, sizeof(value)) != 0) {
			Made(Countries, &CountryKeys::Country, section).Parachute = Trimmed(value);
		}
	}
}

InfantryTypeClass * Default_Disguise(int side)
{
	SideKeys const * const keys = Keys_Of(side);
	if (keys != nullptr && !keys->Disguise.empty()) {
		return Infantry(keys->Disguise);
	}
	// Not given: rulesmd.ini's global in series 1 to 4 (Gamma 5), else
	// none (the caller's live global).
	return Gamma5::First_Disguise(side);
}

InfantryTypeClass * Crew(int side)
{
	SideKeys const * const keys = Keys_Of(side);
	if (keys != nullptr && !keys->Crew.empty()) {
		return Infantry(keys->Crew);
	}
	return Gamma5::First_Crew(side); // as Default_Disguise
}

InfantryTypeClass * Side_Engineer(int side)
{
	SideKeys const * const keys = Keys_Of(side);
	return keys != nullptr ? Infantry(keys->Engineer) : nullptr;
}

InfantryTypeClass * Side_Technician(int side)
{
	SideKeys const * const keys = Keys_Of(side);
	return keys != nullptr ? Infantry(keys->Technician) : nullptr;
}

int Survivors(BuildingClass const * building)
{
	if (building == nullptr || building->Owner == nullptr) {
		return -1;
	}
	SideKeys const * const keys = Keys_Of(building->Owner->SideIndex);
	bool const own = keys != nullptr && keys->HasDivisor;
	int divisor = 0;
	if (own) {
		divisor = keys->Divisor;
	} else if (!Gamma5::First_Divisor(building->Owner->SideIndex, &divisor)) {
		return -1;
	}
	// Not given: rulesmd.ini's in series 1 to 4 (Gamma 5), counted as
	// gamemd counts its global (none only for 0).
	if (own ? divisor <= 0 : divisor == 0) {
		return 0;
	}
	if (building->HasBeenCaptured) {
		divisor += divisor;
	}
	int const crew = building->Type->GetRefund(building->Owner, false) / divisor;
	if (crew < 1) {
		return 1;
	}
	return crew > 5 ? 5 : crew;
}

// The base defence keys not given: rulesmd.ini's lists in series 1 to 4
// (Gamma 5), else none (the caller's live lists).
bool Counts_Answer(int side)
{
	SideKeys const * const keys = Keys_Of(side);
	return (keys != nullptr && keys->HasCounts) || Gamma5::First_Counts(side) != nullptr;
}

int Base_Defense_Count(int side, int difficulty)
{
	SideKeys const * const keys = Keys_Of(side);
	std::vector<int> const * const counts = keys != nullptr && keys->HasCounts ? &keys->Counts : Gamma5::First_Counts(side);
	if (counts == nullptr || difficulty < 0 || difficulty >= static_cast<int>(counts->size())) {
		return 0;
	}
	return (*counts)[difficulty];
}

int Base_Defenses(int side)
{
	SideKeys const * const keys = Keys_Of(side);
	if (keys != nullptr && keys->HasDefenses) {
		return static_cast<int>(keys->Defenses.size());
	}
	std::vector<BuildingTypeClass *> const * const first = Gamma5::First_Defenses(side);
	return first != nullptr ? static_cast<int>(first->size()) : -1;
}

BuildingTypeClass * Base_Defense(int side, int index)
{
	SideKeys const * const keys = Keys_Of(side);
	if (keys != nullptr && keys->HasDefenses) {
		if (index < 0 || index >= static_cast<int>(keys->Defenses.size())) {
			return nullptr;
		}
		return Building(keys->Defenses[index]);
	}
	std::vector<BuildingTypeClass *> const * const first = Gamma5::First_Defenses(side);
	if (first == nullptr || index < 0 || index >= static_cast<int>(first->size())) {
		return nullptr;
	}
	return (*first)[index];
}

namespace {

// A house's paradrop lists: the country's ParaDrop.Types=/Num= (Gamma 2)
// over the side's.
void House_Lists(HouseClass const * house, std::vector<std::string> & types, std::vector<int> & numbers)
{
	int const side = house->SideIndex;
	SideKeys const * const keys = Keys_Of(side);
	CountryKeys const * const country = house->Type != nullptr ? Country_Of(house->Type->ID) : nullptr;
	bool const countryTypes = country != nullptr && country->HasDropTypes;
	bool const countryNum = country != nullptr && country->HasDropNum;
	bool const sideTypes = keys != nullptr && keys->HasDropTypes;
	bool const sideNum = keys != nullptr && keys->HasDropNum;
	// A key not given is gamemd's list of the side (the Allied for side 0,
	// Yuri's for side 2, the Soviet for any other).
	RulesClass const * const rules = RulesClass::Instance;
	DynamicVectorClass<InfantryTypeClass *> const & infantry = side == 0 ? rules->AllyParaDropInf
		: side == 2 ? rules->YuriParaDropInf : rules->SovParaDropInf;
	DynamicVectorClass<int> const & counts = side == 0 ? rules->AllyParaDropNum
		: side == 2 ? rules->YuriParaDropNum : rules->SovParaDropNum;
	// Gamma 6: rulesmd.ini's lists in series 1 to 5.
	std::vector<InfantryTypeClass *> const * const firstTypes = Gamma6::First_Para_Types(side);
	std::vector<int> const * const firstNums = Gamma6::First_Para_Nums(side);
	if (countryTypes) {
		types = country->DropTypes;
	} else if (sideTypes) {
		types = keys->DropTypes;
	} else if (firstTypes != nullptr) {
		for (InfantryTypeClass const * const type : *firstTypes) {
			types.emplace_back(type != nullptr ? type->ID : "");
		}
	} else {
		for (int i = 0; i < infantry.Count; ++i) {
			types.emplace_back(infantry.Items[i] != nullptr ? infantry.Items[i]->ID : "");
		}
	}
	if (countryNum) {
		numbers = country->DropNum;
	} else if (sideNum) {
		numbers = keys->DropNum;
	} else if (firstNums != nullptr) {
		numbers = *firstNums;
	} else {
		for (int i = 0; i < counts.Count; ++i) {
			numbers.push_back(counts.Items[i]);
		}
	}
}

// Whether rulesmd.ini's lists for `side` (Gamma 6, series 1 to 5) differ
// from the live ones gamemd's drop reads.
bool First_Lists_Differ(int side)
{
	std::vector<InfantryTypeClass *> const * const firstTypes = Gamma6::First_Para_Types(side);
	std::vector<int> const * const firstNums = Gamma6::First_Para_Nums(side);
	if (firstTypes == nullptr || firstNums == nullptr) {
		return false;
	}
	RulesClass const * const rules = RulesClass::Instance;
	DynamicVectorClass<InfantryTypeClass *> const & infantry = side == 0 ? rules->AllyParaDropInf
		: side == 2 ? rules->YuriParaDropInf : rules->SovParaDropInf;
	DynamicVectorClass<int> const & counts = side == 0 ? rules->AllyParaDropNum
		: side == 2 ? rules->YuriParaDropNum : rules->SovParaDropNum;
	if (static_cast<int>(firstTypes->size()) != infantry.Count || static_cast<int>(firstNums->size()) != counts.Count) {
		return true;
	}
	for (int i = 0; i < infantry.Count; ++i) {
		if ((*firstTypes)[static_cast<std::size_t>(i)] != infantry.Items[i]) {
			return true;
		}
	}
	for (int i = 0; i < counts.Count; ++i) {
		if ((*firstNums)[static_cast<std::size_t>(i)] != counts.Items[i]) {
			return true;
		}
	}
	return false;
}

// One PDPLANE-like plane of `plane` for each type of the lists that is
// one, carrying its number.
void Send(HouseClass * house, int plane, CellClass * target, std::vector<std::string> const & types,
	std::vector<int> const & numbers)
{
	if (types.size() != numbers.size() || plane == -1 || target == nullptr) {
		return; // lists of unequal length drop none, as gamemd's
	}
	for (std::size_t i = 0; i < types.size(); ++i) {
		int const soldier = types[i].empty() ? -1 : InfantryTypeClass::FindIndex(types[i].c_str());
		if (soldier != -1) {
			Reinforcements::Create_Paradrop(house, plane, 1, Mission::ParadropApproach, target, nullptr, soldier,
				numbers[i]);
			continue;
		}
		int const vehicle = types[i].empty() ? -1 : UnitTypeClass::FindIndex(types[i].c_str());
		if (vehicle == -1) {
			continue;
		}
		DroppingUnits = true;
		Reinforcements::Create_Paradrop(house, plane, 1, Mission::ParadropApproach, target, nullptr, vehicle,
			numbers[i]);
		DroppingUnits = false;
	}
}

// Gamma 2 (Ares 0.2): a Type=ParaDrop or Type=AmerParaDrop weapon's
// ParaDrop.* (or Paradrop.*) keys, by the weapon's ID; the keys upper
// case with the prefix PARADROP.
std::vector<std::pair<std::string, std::vector<std::pair<std::string, std::string>>>> SuperDrops;

std::string Upper(char const * text)
{
	std::string out = text != nullptr ? text : "";
	for (char & c : out) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return out;
}

std::vector<std::pair<std::string, std::string>> const * Drop_Keys(SuperWeaponTypeClass const * type)
{
	if (!In_Series() || !Gamma2::In_Series() || type == nullptr || (type->Type != 5 && type->Type != 6)) {
		return nullptr;
	}
	std::string const id = Upper(type->ID);
	for (auto const & entry : SuperDrops) {
		if (entry.first == id) {
			return entry.second.empty() ? nullptr : &entry.second;
		}
	}
	return nullptr;
}

std::string const * Drop_Key(std::vector<std::pair<std::string, std::string>> const & keys, std::string const & key)
{
	for (auto const & entry : keys) {
		if (entry.first == key) {
			return &entry.second;
		}
	}
	return nullptr;
}

// The prefixes plane `number` is read under, in order: the country's,
// the side's and the weapon's plane X (from the second), then their
// default plane.
std::vector<std::string> Drop_Prefixes(HouseClass const * house, int number)
{
	std::string const country = house->Type != nullptr ? Upper(house->Type->ID) : std::string();
	std::string const side = house->SideIndex >= 0 && house->SideIndex < SideClass::Array.Count
		? Upper(SideClass::Array.Items[house->SideIndex]->ID) : std::string();
	std::vector<std::string> prefixes;
	if (number >= 2) {
		std::string const plane = "PLANE" + std::to_string(number) + ".";
		if (!country.empty()) {
			prefixes.push_back("PARADROP." + country + "." + plane);
		}
		if (!side.empty()) {
			prefixes.push_back("PARADROP." + side + "." + plane);
		}
		prefixes.push_back("PARADROP." + plane);
	}
	if (!country.empty()) {
		prefixes.push_back("PARADROP." + country + ".");
	}
	if (!side.empty()) {
		prefixes.push_back("PARADROP." + side + ".");
	}
	prefixes.push_back("PARADROP.");
	return prefixes;
}

std::vector<char> Buffer(std::string const & text)
{
	std::vector<char> buffer(text.begin(), text.end());
	buffer.push_back('\0');
	return buffer;
}

} // namespace

void Read_Super_Drop_Keys(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || !Gamma2::In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	std::string const id = Upper(type->ID);
	std::vector<std::pair<std::string, std::string>> * keys = nullptr;
	for (auto & entry : SuperDrops) {
		if (entry.first == id) {
			keys = &entry.second;
		}
	}
	int const count = ini->GetKeyCount(type->ID);
	for (int i = 0; i < count; ++i) {
		char const * const name = ini->GetKeyName(type->ID, i);
		if (name == nullptr || (std::strncmp(name, "ParaDrop.", 9) != 0 && std::strncmp(name, "Paradrop.", 9) != 0)) {
			continue;
		}
		char value[0x200];
		ini->ReadString(type->ID, name, "", value, sizeof(value));
		if (keys == nullptr) {
			SuperDrops.emplace_back(id, std::vector<std::pair<std::string, std::string>>());
			keys = &SuperDrops.back().second;
		}
		std::string const key = "PARADROP." + Upper(name + 9);
		bool stored = false;
		for (auto & entry : *keys) {
			if (entry.first == key) {
				entry.second = value;
				stored = true;
			}
		}
		if (!stored) {
			keys->emplace_back(key, value);
		}
	}
}

int Drop_Planes(SuperWeaponTypeClass const * type, HouseClass const * house)
{
	auto const * const keys = Drop_Keys(type);
	if (keys == nullptr || house == nullptr) {
		return -1;
	}
	for (std::string const & prefix : Drop_Prefixes(house, 1)) {
		if (std::string const * const count = Drop_Key(*keys, prefix + "COUNT")) {
			int const planes = std::atoi(count->c_str());
			return planes > 0 ? planes : 0;
		}
	}
	return 1;
}

void Drop_Plan(SuperWeaponTypeClass const * type, HouseClass const * house, int number, int plane, int & aircraft,
	std::vector<std::string> & types, std::vector<int> & numbers)
{
	types.clear();
	numbers.clear();
	aircraft = Drop_Plane(house, plane);
	auto const * const keys = Drop_Keys(type);
	if (keys == nullptr || house == nullptr) {
		return;
	}
	std::vector<std::string> const prefixes = Drop_Prefixes(house, number);
	// The aircraft, read on its own; a name no type has is passed over.
	for (std::string const & prefix : prefixes) {
		if (std::string const * const name = Drop_Key(*keys, prefix + "AIRCRAFT")) {
			int const index = AircraftTypeClass::FindIndex(Trimmed(Buffer(*name).data()).c_str());
			if (index != -1) {
				aircraft = index;
				break;
			}
		}
	}
	// The types with the numbers given beside them.
	for (std::string const & prefix : prefixes) {
		if (std::string const * const named = Drop_Key(*keys, prefix + "TYPES")) {
			std::vector<char> list = Buffer(*named);
			types = Names(list.data());
			if (std::string const * const counted = Drop_Key(*keys, prefix + "NUM")) {
				std::vector<char> counts = Buffer(*counted);
				numbers = Numbers(counts.data());
			}
			return;
		}
	}
	// None: the American paradrop's lists, else the house's.
	if (type->Type == 6) {
		RulesClass const * const rules = RulesClass::Instance;
		for (int i = 0; i < rules->AmerParaDropInf.Count; ++i) {
			types.emplace_back(rules->AmerParaDropInf.Items[i] != nullptr ? rules->AmerParaDropInf.Items[i]->ID : "");
		}
		for (int i = 0; i < rules->AmerParaDropNum.Count; ++i) {
			numbers.push_back(rules->AmerParaDropNum.Items[i]);
		}
		return;
	}
	House_Lists(house, types, numbers);
}

bool Super_Para_Drop(SuperWeaponTypeClass const * type, HouseClass * house, int plane, CellClass * target)
{
	int const planes = Drop_Planes(type, house);
	if (planes < 0) {
		return false;
	}
	for (int number = 1; number <= planes; ++number) {
		int aircraft = plane;
		std::vector<std::string> types;
		std::vector<int> numbers;
		Drop_Plan(type, house, number, plane, aircraft, types, numbers);
		Send(house, aircraft, target, types, numbers);
	}
	return true;
}

bool Para_Drop(HouseClass * house, int plane, CellClass * target)
{
	if (house == nullptr) {
		return false;
	}
	int const side = house->SideIndex;
	SideKeys const * const keys = Keys_Of(side);
	// Gamma 2's country lists over the side's, and its aircraft.
	CountryKeys const * const country = house->Type != nullptr ? Country_Of(house->Type->ID) : nullptr;
	bool const countryTypes = country != nullptr && country->HasDropTypes;
	bool const countryNum = country != nullptr && country->HasDropNum;
	bool const sideTypes = keys != nullptr && keys->HasDropTypes;
	bool const sideNum = keys != nullptr && keys->HasDropNum;
	int const aircraft = Drop_Plane(house, plane);
	if (!countryTypes && !countryNum && !sideTypes && !sideNum && aircraft == plane && !First_Lists_Differ(side)) {
		return false;
	}
	plane = aircraft;
	std::vector<std::string> types;
	std::vector<int> numbers;
	House_Lists(house, types, numbers);
	Send(house, plane, target, types, numbers);
	return true;
}

int Drop_Plane(HouseClass const * house, int plane)
{
	if (!In_Series() || !Gamma2::In_Series() || house == nullptr) {
		return plane;
	}
	CountryKeys const * const country = house->Type != nullptr ? Country_Of(house->Type->ID) : nullptr;
	if (country != nullptr && !country->Aircraft.empty()) {
		int const index = AircraftTypeClass::FindIndex(country->Aircraft.c_str());
		if (index != -1) {
			return index;
		}
	}
	SideKeys const * const keys = Keys_Of(house->SideIndex);
	if (keys != nullptr && !keys->Aircraft.empty()) {
		int const index = AircraftTypeClass::FindIndex(keys->Aircraft.c_str());
		if (index != -1) {
			return index;
		}
	}
	return plane;
}

AnimTypeClass * House_Parachute(HouseClass const * house, AnimTypeClass * fallback)
{
	if (!In_Series() || !Gamma2::In_Series() || house == nullptr) {
		return fallback;
	}
	CountryKeys const * const country = house->Type != nullptr ? Country_Of(house->Type->ID) : nullptr;
	if (country != nullptr && !country->Parachute.empty()) {
		int const index = AnimTypeClass::FindIndex(country->Parachute.c_str());
		if (index != -1) {
			return AnimTypeClass::Array.Items[index];
		}
	}
	SideKeys const * const keys = Keys_Of(house->SideIndex);
	if (keys != nullptr && !keys->Parachute.empty()) {
		int const index = AnimTypeClass::FindIndex(keys->Parachute.c_str());
		if (index != -1) {
			return AnimTypeClass::Array.Items[index];
		}
	}
	// Gamma 6: rulesmd.ini's Parachute in series 2 to 5.
	return Gamma6::First_Anim(Gamma6::FirstParachute, fallback);
}

bool Board_Units(TechnoClass * plane, HouseClass * house, int kind, int count)
{
	if (!DroppingUnits) {
		return false;
	}
	if (plane->WhatAmI() != AbstractType::Aircraft || kind == -1 || count <= 0) {
		return true;
	}
	AircraftClass * const aircraft = static_cast<AircraftClass *>(plane);
	UnitTypeClass * const type = UnitTypeClass::Array.Items[kind];
	if (type == nullptr) {
		return true;
	}
	aircraft->HasPassengers = true;
	for (int made = 0; made < count; ++made) {
		FootClass * const passenger = static_cast<FootClass *>(type->CreateObject(house));
		if (passenger != nullptr) {
			passenger->Limbo();
			aircraft->Passengers.AddPassenger(passenger);
		}
	}
	return true;
}

int Random_Country()
{
	if (!In_Series()) {
		return -1;
	}
	int total = 0;
	for (int i = 0; i < HouseTypeClass::Array.Count && i < MaxCountries; ++i) {
		HouseTypeClass const * const country = HouseTypeClass::Array.Items[i];
		if (country != nullptr && country->Multiplay) {
			CountryKeys const * const keys = Country_Of(country->ID);
			int const weight = keys != nullptr ? keys->Weight : 1;
			total += weight > 0 ? weight : 0;
		}
	}
	if (total <= 0) {
		return -1;
	}
	int left = ScenarioClass::Instance->Random.RandomRanged(0, total - 1);
	for (int i = 0; i < HouseTypeClass::Array.Count && i < MaxCountries; ++i) {
		HouseTypeClass const * const country = HouseTypeClass::Array.Items[i];
		if (country == nullptr || !country->Multiplay) {
			continue;
		}
		CountryKeys const * const keys = Country_Of(country->ID);
		int const weight = keys != nullptr ? keys->Weight : 1;
		if (weight <= 0) {
			continue;
		}
		if (left < weight) {
			return i;
		}
		left -= weight;
	}
	return -1;
}

BuildingTypeClass * Ai_Power_Plant(HouseClass * house, BuildingTypeClass * plant)
{
	if (house == nullptr || house->Type == nullptr) {
		return plant;
	}
	CountryKeys const * const keys = Country_Of(house->Type->ID);
	if (keys == nullptr || !keys->HasPlants) {
		// Gamma 6: rulesmd.ini's power plant in series 1 to 5.
		return Gamma6::First_Power_Plant(plant);
	}
	BuildingTypeClass * first = nullptr;
	for (std::size_t i = keys->Plants.size(); i-- > 0;) {
		BuildingTypeClass * const type = Building(keys->Plants[i]);
		if (type == nullptr) {
			continue;
		}
		first = type;
		if (house->CanBuild(type, false, false) == CanBuildResult::Buildable) {
			return type;
		}
	}
	return first != nullptr ? first : plant;
}

void Reset_Sides()
{
	Sides.clear();
	SuperDrops.clear();
	Countries.clear();
	DroppingUnits = false;
}

} // namespace Gamma1
} // namespace Library
