// Library Delta 4 (Phobos 0.4): build limit groups (docs/LIBRARIES.md
// "Delta 4"); delta4.h.
//
// [TechnoType] BuildLimitGroup.Types= (TechnoTypes) and .Nums= (one
// number: the group's sum; one per type: each type's own) stop this
// type's production once the house's count reaches them
// (HouseClass::CanBuild, before gamemd's BuildLimit=, which still
// applies): with one number when the sum of the group's counts does, with
// a number per type when any type's does (.ContentIfAnyMatch=yes) or all
// do (no). Each techno counts as its type's BuildLimitGroup.Factor= (1).
// .NotBuildableIfQueueMatch= (no): yes counts the house's factories'
// objects and queues too (not when the factory asks about its own object
// in production: that one may finish; modelled). The numbers grow by
// .ExtraLimit.Types= owned, each type's count (at most its
// .ExtraLimit.MaxCount= when above 0) times its .ExtraLimit.Nums=, each
// at most .ExtraLimit.MaxNum= when above 0. The types are found by name
// when first asked (modelled).

#include "library/delta4.h"

#include "factory/factoryclass.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta4 {

namespace {

struct Limit_Keys
{
	std::vector<std::string> TypeNames;  // BuildLimitGroup.Types=
	std::vector<int> Nums;               // BuildLimitGroup.Nums=
	bool ContentAny = false;             // BuildLimitGroup.ContentIfAnyMatch=
	bool QueueMatch = false;             // BuildLimitGroup.NotBuildableIfQueueMatch=
	std::vector<std::string> ExtraNames; // BuildLimitGroup.ExtraLimit.Types=
	std::vector<int> ExtraNums;          // BuildLimitGroup.ExtraLimit.Nums=
	std::vector<int> ExtraMaxCounts;     // BuildLimitGroup.ExtraLimit.MaxCount=
	int ExtraMaxNum = 0;                 // BuildLimitGroup.ExtraLimit.MaxNum=
	// The names found, when first asked.
	bool Found = false;
	std::vector<TechnoTypeClass *> Types;
	std::vector<TechnoTypeClass *> Extras;
};

std::unordered_map<TechnoTypeClass const *, Limit_Keys> groups;
std::unordered_map<TechnoTypeClass const *, int> factors; // BuildLimitGroup.Factor=

bool Words(INIClass * ini, char const * section, char const * key, std::vector<std::string> * words)
{
	if (!ini->Exists(section, key)) {
		return false;
	}
	char value[0x800];
	ini->ReadString(section, key, "", value, sizeof(value));
	words->clear();
	std::string word;
	for (char const * c = value;; ++c) {
		if (*c == ',' || *c == '\0') {
			std::size_t const first = word.find_first_not_of(" \t");
			std::size_t const last = word.find_last_not_of(" \t");
			if (first != std::string::npos) {
				words->push_back(word.substr(first, last - first + 1));
			}
			word.clear();
			if (*c == '\0') {
				break;
			}
		} else {
			word += *c;
		}
	}
	return true;
}

bool Numbers(INIClass * ini, char const * section, char const * key, std::vector<int> * numbers)
{
	std::vector<std::string> words;
	if (!Words(ini, section, key, &words)) {
		return false;
	}
	numbers->clear();
	for (std::string const & word : words) {
		numbers->push_back(std::atoi(word.c_str()));
	}
	return true;
}

TechnoTypeClass * Named(std::string const & name)
{
	DynamicVectorClass<TechnoTypeClass *> const & types = TechnoTypeClass::Array;
	for (int i = 0; i < types.Count; ++i) {
		if (types.Items[i] != nullptr && name == types.Items[i]->ID) {
			return types.Items[i];
		}
	}
	return nullptr;
}

void Find(Limit_Keys & keys)
{
	if (keys.Found) {
		return;
	}
	keys.Found = true;
	for (std::string const & name : keys.TypeNames) {
		keys.Types.push_back(Named(name));
	}
	for (std::string const & name : keys.ExtraNames) {
		keys.Extras.push_back(Named(name));
	}
}

int Owned(HouseClass * house, TechnoTypeClass const * type)
{
	int const index = type->GetArrayIndex();
	switch (type->WhatAmI()) {
	case AbstractType::AircraftType:
		return house->OwnedAircraftTypes.GetItemCount(index);
	case AbstractType::BuildingType:
		return house->OwnedBuildingTypes.GetItemCount(index);
	case AbstractType::InfantryType:
		return house->OwnedInfantryTypes.GetItemCount(index);
	case AbstractType::UnitType:
		return house->OwnedUnitTypes.GetItemCount(index);
	default:
		return 0;
	}
}

// The house's factories' objects and queued types of the type.
int Queued(HouseClass const * house, TechnoTypeClass const * type)
{
	int count = 0;
	for (int i = 0; i < FactoryClass::Array.Count; ++i) {
		FactoryClass const * const factory = FactoryClass::Array.Items[i];
		if (factory == nullptr || factory->Owner != house) {
			continue;
		}
		TechnoClass const * const object = factory->GetObject();
		if (object != nullptr && object->GetTechnoType() == type) {
			++count;
		}
		for (int j = 0; j < factory->QueuedObjects.Count; ++j) {
			if (factory->QueuedObjects.Items[j] == type) {
				++count;
			}
		}
	}
	return count;
}

int Factor(TechnoTypeClass const * type)
{
	auto const found = factors.find(type);
	return found != factors.end() ? found->second : 1;
}

} // namespace

bool Group_Limit_Reached(HouseClass * house, TechnoTypeClass const * type, bool allowIfInProduction)
{
	if (groups.empty() || !In_Series() || house == nullptr || type == nullptr) {
		return false;
	}
	auto const found = groups.find(type);
	if (found == groups.end()) {
		return false;
	}
	Limit_Keys & keys = found->second;
	if (keys.TypeNames.empty() || keys.Nums.empty()) {
		return false;
	}
	Find(keys);
	bool const queue = keys.QueueMatch && !allowIfInProduction;
	auto const amount = [&](TechnoTypeClass const * counted) {
		if (counted == nullptr) {
			return 0;
		}
		int const count = Owned(house, counted) + (queue ? Queued(house, counted) : 0);
		return count * Factor(counted);
	};
	int extra = 0;
	for (std::size_t j = 0; j < keys.Extras.size(); ++j) {
		if (keys.Extras[j] == nullptr || j >= keys.ExtraNums.size()) {
			continue;
		}
		int count = Owned(house, keys.Extras[j]);
		if (j < keys.ExtraMaxCounts.size() && keys.ExtraMaxCounts[j] > 0) {
			count = std::min(count, keys.ExtraMaxCounts[j]);
		}
		extra += count * keys.ExtraNums[j];
	}
	auto const limit = [&](int base) {
		int const value = base + extra;
		return keys.ExtraMaxNum > 0 && value > keys.ExtraMaxNum ? keys.ExtraMaxNum : value;
	};
	if (keys.Nums.size() != keys.Types.size() || keys.Nums.size() == 1) {
		int total = 0;
		for (TechnoTypeClass const * counted : keys.Types) {
			total += amount(counted);
		}
		return total >= limit(keys.Nums.front());
	}
	bool any = false;
	bool all = true;
	for (std::size_t i = 0; i < keys.Types.size(); ++i) {
		bool const reached = amount(keys.Types[i]) >= limit(keys.Nums[i]);
		any = any || reached;
		all = all && reached;
	}
	return keys.ContentAny ? any : all;
}

void Read_Build_Limit_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (ini->Exists(section, "BuildLimitGroup.Factor")) {
		factors[type] = ini->ReadInteger(section, "BuildLimitGroup.Factor", Factor(type));
	}
	static char const * const names[] = {"BuildLimitGroup.Types", "BuildLimitGroup.Nums",
		"BuildLimitGroup.ContentIfAnyMatch", "BuildLimitGroup.NotBuildableIfQueueMatch",
		"BuildLimitGroup.ExtraLimit.Types", "BuildLimitGroup.ExtraLimit.Nums", "BuildLimitGroup.ExtraLimit.MaxCount",
		"BuildLimitGroup.ExtraLimit.MaxNum"};
	bool any = false;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	Limit_Keys & keys = groups[type];
	keys.Found = false;
	keys.Types.clear();
	keys.Extras.clear();
	Words(ini, section, "BuildLimitGroup.Types", &keys.TypeNames);
	Numbers(ini, section, "BuildLimitGroup.Nums", &keys.Nums);
	keys.ContentAny = ini->ReadBool(section, "BuildLimitGroup.ContentIfAnyMatch", keys.ContentAny);
	keys.QueueMatch = ini->ReadBool(section, "BuildLimitGroup.NotBuildableIfQueueMatch", keys.QueueMatch);
	Words(ini, section, "BuildLimitGroup.ExtraLimit.Types", &keys.ExtraNames);
	Numbers(ini, section, "BuildLimitGroup.ExtraLimit.Nums", &keys.ExtraNums);
	Numbers(ini, section, "BuildLimitGroup.ExtraLimit.MaxCount", &keys.ExtraMaxCounts);
	keys.ExtraMaxNum = ini->ReadInteger(section, "BuildLimitGroup.ExtraLimit.MaxNum", keys.ExtraMaxNum);
}

void Reset_Build_Limits()
{
	groups.clear();
	factors.clear();
}

} // namespace Delta4
} // namespace Library
