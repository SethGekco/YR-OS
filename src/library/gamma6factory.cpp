#include "library/gamma6.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma11.h"
#include "library/library.h"
#include "session/sessionclass.h"
#include "types/technotypeclass.h"

#include <algorithm>
#include <string>
#include <unordered_map>
#include <vector>

// Not game functions: library Gamma 6, Ares 0.6's factory owners
// (new/prerequisites, "Require Factory Built By Country"; gamma6.h).

namespace Library {
namespace Gamma6 {

namespace {

// A type's FactoryOwners= and FactoryOwners.Forbidden= by name, their
// country indices found when first asked.
struct FactoryKeys
{
	std::vector<std::string> Owners;
	std::vector<std::string> Forbidden;
	bool Resolved = false;
	std::vector<int> OwnerIds;
	std::vector<int> ForbiddenIds;
};

std::unordered_map<ObjectTypeClass const *, FactoryKeys> Factories;
std::unordered_map<ObjectTypeClass const *, bool> AllPlans;          // [BuildingType] FactoryOwners.HaveAllPlans=
std::unordered_map<HouseClass const *, std::vector<int>> Plans;      // the countries whose plans a house took
std::unordered_map<ObjectTypeClass const *, bool> HasPlans;          // [BuildingType] FactoryOwners.HasAllPlans= (Gamma 11)

// Whether `building` or one of its upgrades has `table`'s key set.
bool Planned(std::unordered_map<ObjectTypeClass const *, bool> const & table, BuildingClass const * building,
	bool upgrades)
{
	auto const set = [&table](ObjectTypeClass const * type) {
		auto const found = type != nullptr ? table.find(type) : table.end();
		return found != table.end() && found->second;
	};
	if (set(building->Type)) {
		return true;
	}
	for (int i = 0; upgrades && i < 3; ++i) {
		if (set(building->Upgrades[i])) {
			return true;
		}
	}
	return false;
}

// A list key's names (blanks trimmed); false when the key is not given.
bool Read_Names(INIClass * ini, char const * section, char const * key, std::vector<std::string> & names)
{
	names.clear();
	if (!ini->Exists(section, key)) {
		return false;
	}
	char value[0x800];
	ini->ReadString(section, key, "", value, sizeof(value));
	std::string name;
	for (char const * at = value;; ++at) {
		if (*at == ',' || *at == '\0') {
			std::size_t start = 0;
			while (start < name.size() && (name[start] == ' ' || name[start] == '\t')) {
				++start;
			}
			std::size_t end = name.size();
			while (end > start && (name[end - 1] == ' ' || name[end - 1] == '\t')) {
				--end;
			}
			if (end > start) {
				names.push_back(name.substr(start, end - start));
			}
			name.clear();
			if (*at == '\0') {
				break;
			}
			continue;
		}
		name += *at;
	}
	return true;
}

void Resolve(FactoryKeys & keys)
{
	if (keys.Resolved) {
		return;
	}
	keys.OwnerIds.clear();
	keys.ForbiddenIds.clear();
	for (std::string const & name : keys.Owners) {
		int const index = HouseTypeClass::FindIndexOfName(name.c_str());
		if (index >= 0) {
			keys.OwnerIds.push_back(index);
		}
	}
	for (std::string const & name : keys.Forbidden) {
		int const index = HouseTypeClass::FindIndexOfName(name.c_str());
		if (index >= 0) {
			keys.ForbiddenIds.push_back(index);
		}
	}
	keys.Resolved = true;
}

bool Listed(std::vector<int> const & list, int country)
{
	return std::find(list.begin(), list.end(), country) != list.end();
}

// The country a building was first owned by: its initial owner's, else
// its owner's.
int Country_Of(BuildingClass const * building)
{
	HouseClass const * const first = building->InitialOwner != nullptr ? building->InitialOwner : building->Owner; // +0x14C
	return first != nullptr && first->Type != nullptr ? first->Type->ArrayIndex : -1;
}

// Whether `building` is a factory for `type`: its Factory= kind, and for a
// vehicle the same Naval=.
bool Builds(BuildingClass const * building, TechnoTypeClass const * type)
{
	BuildingTypeClass const * const kind = building->Type;
	if (kind == nullptr || kind->Factory != type->WhatAmI()) {
		return false;
	}
	return type->WhatAmI() != AbstractType::UnitType || kind->Naval == type->Naval;
}

} // namespace

void Read_Factory_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	ObjectTypeClass const * const object = type;
	if (ini == CCINIClass::INI_Rules) {
		Factories.erase(object);
		AllPlans.erase(object);
		HasPlans.erase(object);
	}
	char const * const section = type->ID;
	std::vector<std::string> names;
	if (Read_Names(ini, section, "FactoryOwners", names)) {
		FactoryKeys & keys = Factories[object];
		keys.Owners = names;
		keys.Resolved = false;
	}
	if (Read_Names(ini, section, "FactoryOwners.Forbidden", names)) {
		FactoryKeys & keys = Factories[object];
		keys.Forbidden = names;
		keys.Resolved = false;
	}
	// Gamma 11 (Ares 2.0) renamed it FactoryOwners.Permanent=.
	char const * const permanent = Gamma11::In_Series() ? "FactoryOwners.Permanent" : "FactoryOwners.HaveAllPlans";
	if (type->WhatAmI() == AbstractType::BuildingType && ini->Exists(section, permanent)) {
		auto const found = AllPlans.find(object);
		AllPlans[object] = ini->ReadBool(section, permanent, found != AllPlans.end() && found->second);
	}
	// Gamma 11 (Ares 2.0): FactoryOwners.HasAllPlans=.
	if (Gamma11::In_Series() && type->WhatAmI() == AbstractType::BuildingType
		&& ini->Exists(section, "FactoryOwners.HasAllPlans")) {
		auto const found = HasPlans.find(object);
		HasPlans[object] = ini->ReadBool(section, "FactoryOwners.HasAllPlans", found != HasPlans.end() && found->second);
	}
}

bool Factory_Owners_Met(HouseClass const * house, TechnoTypeClass const * type)
{
	if (!In_Series() || house == nullptr || type == nullptr || Factories.empty()) {
		return true;
	}
	auto const found = Factories.find(type);
	if (found == Factories.end()) {
		return true;
	}
	// The AI ignores the keys on buildings.
	if (type->WhatAmI() == AbstractType::BuildingType) {
		bool human = house->IsHumanPlayer;
		if (SessionClass::Instance.GameMode == 0) {
			human = house->IsHumanPlayer || house->IsInPlayerControl;
		}
		if (!human) {
			return true;
		}
	}
	FactoryKeys & keys = found->second;
	Resolve(keys);
	if (keys.OwnerIds.empty() && keys.ForbiddenIds.empty()) {
		return true;
	}
	// FactoryOwners=: a factory built by a listed country, or its plans.
	// FactoryOwners.Forbidden=: a factory or plans of a country not in it.
	bool owner = keys.OwnerIds.empty();
	bool allowed = keys.ForbiddenIds.empty();
	auto const weigh = [&](int country) {
		owner = owner || Listed(keys.OwnerIds, country);
		allowed = allowed || !Listed(keys.ForbiddenIds, country);
	};
	for (int i = 0; i < house->Buildings.Count && !(owner && allowed); ++i) {
		BuildingClass const * const building = house->Buildings.Items[i];
		// Gamma 11 (Ares 2.0): a HasAllPlans= building counts for every type.
		if (building != nullptr && !building->InLimbo
			&& (Builds(building, type) || (!HasPlans.empty() && Planned(HasPlans, building, false)))) {
			weigh(Country_Of(building));
		}
	}
	auto const plans = Plans.find(house);
	if (plans != Plans.end()) {
		for (int country : plans->second) {
			weigh(country);
		}
	}
	return owner && allowed;
}

void Take_Plans(BuildingClass const * building, HouseClass const * taker)
{
	if (!In_Series() || building == nullptr || taker == nullptr || AllPlans.empty()) {
		return;
	}
	// Gamma 11 (Ares 2.0): its upgrades too.
	if (!Planned(AllPlans, building, Gamma11::In_Series())) {
		return;
	}
	std::vector<int> & plans = Plans[taker];
	auto const add = [&plans](int country) {
		if (country >= 0 && !Listed(plans, country)) {
			plans.push_back(country);
		}
	};
	add(Country_Of(building));
	// The first owner's own plans come along.
	if (building->InitialOwner != nullptr && building->InitialOwner != taker) {
		auto const theirs = Plans.find(building->InitialOwner);
		if (theirs != Plans.end()) {
			std::vector<int> const copy = theirs->second;
			for (int country : copy) {
				add(country);
			}
		}
	}
}

void Reset_Factory()
{
	Factories.clear();
	AllPlans.clear();
	Plans.clear();
	HasPlans.clear();
}

} // namespace Gamma6
} // namespace Library
