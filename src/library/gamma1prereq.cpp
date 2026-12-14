#include "library/gamma1.h"

#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"
#include "theater/theater.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

// Not game functions: library Gamma 1's prerequisites ([TechnoType]
// Prerequisite.RequiredTheaters=, Prerequisite.Negative=,
// Prerequisite.Lists=, Prerequisite.List#=, Prerequisite.StolenTechs=;
// [GenericPrerequisites]) and the stolen technologies they ask for
// (SpyEffect.StolenTechIndex=); gamma1.h.

namespace Library {
namespace Gamma1 {

namespace {

// Ares lists are read up to 2,048 characters.
int const List_Length = 2048;

char const * const Vanilla_Groups[6] = {"POWER", "FACTORY", "BARRACKS", "RADAR", "TECH", "PROC"};

std::string Upper(char const * text)
{
	std::string out = text != nullptr ? text : "";
	for (char & c : out) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return out;
}

std::string Trimmed(char const * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	std::string out = text;
	while (!out.empty() && (out.back() == ' ' || out.back() == '\t')) {
		out.pop_back();
	}
	return out;
}

std::vector<std::string> Names(char const * value)
{
	std::vector<std::string> out;
	std::string copy = value;
	for (char * piece = std::strtok(copy.data(), ","); piece != nullptr; piece = std::strtok(nullptr, ",")) {
		std::string const name = Upper(Trimmed(piece).c_str());
		if (!name.empty()) {
			out.push_back(name);
		}
	}
	return out;
}

// [GenericPrerequisites], in the order read: a name and its buildings.
struct Group
{
	std::string Name;
	std::vector<std::string> Buildings;
	TypeList<int> Indices;
	bool Resolved = false;
};
std::vector<Group> Groups;

struct PrereqKeys
{
	unsigned Theaters = 0; // a bit per theater; 0: all
	std::vector<std::string> Negative;
	std::vector<std::string> Main;                // Prerequisite=
	std::vector<std::vector<std::string>> Lists;  // Prerequisite.List0= .. List#=
	std::vector<bool> Listed;                     // which of Lists were given
	int Count = 0;                                // Prerequisite.Lists=
	std::vector<int> StolenTechs;
	// Resolved against the building types and groups of the moment.
	bool Resolved = false;
	bool Handled = false; // whether the lists differ from gamemd's own check
	std::vector<int> NegativeIndices;
	std::vector<std::vector<int>> ListIndices;
};
std::unordered_map<TechnoTypeClass const *, PrereqKeys> Keys;

// The stolen technologies, by house.
std::unordered_map<HouseClass const *, std::set<int>> Stolen;

Group const * Group_Named(std::string const & name)
{
	for (Group const & group : Groups) {
		if (group.Name == name) {
			return &group;
		}
	}
	return nullptr;
}

int Group_Index(std::string const & name)
{
	for (std::size_t i = 0; i < Groups.size(); ++i) {
		if (Groups[i].Name == name) {
			return static_cast<int>(i);
		}
	}
	return -1;
}

TypeList<int> const & Group_List(int index)
{
	Group & group = Groups[static_cast<std::size_t>(index)];
	if (!group.Resolved) {
		group.Indices.Clear();
		for (std::string const & name : group.Buildings) {
			int const building = BuildingTypeClass::FindIndex(name.c_str());
			if (building != -1) {
				group.Indices.AddItem(building);
			}
		}
		group.Resolved = true;
	}
	return group.Indices;
}

// A name in a prerequisite list: gamemd's six groups (-1 .. -6), the new
// groups (-7 on), a building's index, or nothing (-100).
int Item_Of(std::string const & name, bool & custom)
{
	for (int i = 0; i < 6; ++i) {
		if (name == Vanilla_Groups[i]) {
			if (Group_Named(name) != nullptr) {
				custom = true; // [GenericPrerequisites] names it anew
			}
			return -1 - i;
		}
	}
	int const group = Group_Index(name);
	if (group != -1) {
		custom = true;
		return -7 - group;
	}
	int const building = BuildingTypeClass::FindIndex(name.c_str());
	return building != -1 ? building : -100;
}

std::vector<int> Items_Of(std::vector<std::string> const & names, bool & custom)
{
	std::vector<int> out;
	for (std::string const & name : names) {
		int const item = Item_Of(name, custom);
		if (item != -100) {
			out.push_back(item);
		}
	}
	return out;
}

void Resolve(PrereqKeys & keys)
{
	if (keys.Resolved) {
		return;
	}
	bool custom = false;
	keys.NegativeIndices = Items_Of(keys.Negative, custom);
	keys.ListIndices.clear();
	bool listed = false;
	for (std::size_t i = 0; i < keys.Lists.size(); ++i) {
		if (static_cast<int>(i) > keys.Count && i != 0) {
			break;
		}
		if (i == 0) {
			keys.ListIndices.push_back(Items_Of(keys.Listed[0] ? keys.Lists[0] : keys.Main, custom));
			listed = listed || keys.Listed[0];
		} else if (keys.Listed[i]) {
			keys.ListIndices.push_back(Items_Of(keys.Lists[i], custom));
			listed = true;
		}
	}
	if (keys.ListIndices.empty()) {
		keys.ListIndices.push_back(Items_Of(keys.Main, custom));
	}
	keys.Handled = listed || custom;
	keys.Resolved = true;
}

void Unresolve()
{
	for (auto & entry : Keys) {
		entry.second.Resolved = false;
	}
	for (Group & group : Groups) {
		group.Resolved = false;
	}
}

// The counters' reads are not const.
int Active_Buildings(HouseClass const * house, int index)
{
	return const_cast<HouseClass *>(house)->ActiveBuildingTypes.GetItemCount(index);
}

int Active_Units(HouseClass const * house, int index)
{
	return const_cast<HouseClass *>(house)->ActiveUnitTypes.GetItemCount(index);
}

bool Owns_Any(HouseClass const * house, TypeList<int> const & list)
{
	for (int k = 0; k < list.Count; ++k) {
		if (Active_Buildings(house, list.Items[k]) > 0) {
			return true;
		}
	}
	return Upgrade_Listed(house, list);
}

// One entry of a list, as HouseClass::CanBuild weighs Prerequisite=.
bool Item_Met(HouseClass const * house, int item)
{
	if (item <= -7) {
		// Gamma 7 (0.B): the group's Prerequisite<X>Alternate=.
		return Owns_Any(house, Group_List(-7 - item))
			|| Gamma7::Alternate_Met(house, Groups[static_cast<std::size_t>(-7 - item)].Name.c_str());
	}
	if (item < 0) {
		Group const * const named = Group_Named(Vanilla_Groups[-1 - item]);
		TypeList<int> const * list = nullptr;
		if (named != nullptr) {
			list = &Group_List(Group_Index(named->Name));
		} else {
			RulesClass const * const rules = RulesClass::Instance;
			TypeList<int> const * const lists[6] = {&rules->PrerequisitePower, &rules->PrerequisiteFactory,
				&rules->PrerequisiteBarracks, &rules->PrerequisiteRadar, &rules->PrerequisiteTech,
				&rules->PrerequisiteProc};
			list = lists[-1 - item];
		}
		bool found = Owns_Any(house, *list);
		if (item == -6) {
			// PROC= does not take PrerequisiteProcAlternate's place.
			UnitTypeClass * const alternate = RulesClass::Instance->PrerequisiteProcAlternate;
			if (alternate != nullptr && Active_Units(house, alternate->ArrayIndex) > 0) {
				found = true;
			}
		}
		// Gamma 7 (0.B): the group's Prerequisite<X>Alternate=.
		return found || Gamma7::Alternate_Met(house, Vanilla_Groups[-1 - item]);
	}
	BuildingTypeClass * const wanted = BuildingTypeClass::ArrayItems[item];
	if (wanted->PowersUpBuilding[0] == '\0') {
		return Active_Buildings(house, item) > 0;
	}
	return Has_Upgrade(house, wanted);
}

} // namespace

void Read_Generic_Prerequisites(CCINIClass * ini)
{
	if (ini == nullptr) {
		return;
	}
	char const * const section = "GenericPrerequisites";
	if (ini == CCINIClass::INI_Rules) {
		Groups.clear(); // read afresh with the rules; a map's groups go on top
		Unresolve();
	}
	int const count = ini->GetKeyCount(section);
	if (count <= 0) {
		return;
	}
	std::vector<char> value(List_Length);
	for (int i = 0; i < count; ++i) {
		char const * const key = ini->GetKeyName(section, i);
		if (key == nullptr) {
			continue;
		}
		std::string const name = Upper(Trimmed(key).c_str());
		ini->ReadString(section, key, "", value.data(), List_Length);
		int const index = Group_Index(name);
		if (index != -1) {
			Groups[static_cast<std::size_t>(index)].Buildings = Names(value.data());
		} else {
			Group group;
			group.Name = name;
			group.Buildings = Names(value.data());
			Groups.push_back(group);
		}
	}
	Unresolve();
}

void Read_Prerequisites(TechnoTypeClass const * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Keys.erase(type); // read afresh: a new type may stand where an old one stood
	}
	char const * const section = type->ID;
	std::vector<char> value(List_Length);
	bool any = Keys.count(type) != 0;
	PrereqKeys keys = any ? Keys[type] : PrereqKeys{};
	if (ini->ReadString(section, "Prerequisite", "", value.data(), List_Length) > 0) {
		keys.Main = Names(value.data());
	}
	if (ini->ReadString(section, "Prerequisite.RequiredTheaters", "", value.data(), List_Length) > 0) {
		keys.Theaters = 0;
		for (std::string const & name : Names(value.data())) {
			int const theater = Theater::FindIndex(name.c_str());
			if (theater >= 0 && theater < 32) {
				keys.Theaters |= 1u << theater;
			}
		}
		any = true;
	}
	if (ini->ReadString(section, "Prerequisite.Negative", "", value.data(), List_Length) > 0) {
		keys.Negative = Names(value.data());
		any = true;
	}
	keys.Count = ini->ReadInteger(section, "Prerequisite.Lists", keys.Count);
	if (keys.Count < 0) {
		keys.Count = 0;
	}
	std::size_t const lists = static_cast<std::size_t>(keys.Count) + 1;
	if (keys.Lists.size() < lists) {
		keys.Lists.resize(lists);
		keys.Listed.resize(lists, false);
	}
	char key[0x30];
	for (std::size_t i = 0; i < lists; ++i) {
		std::snprintf(key, sizeof key, "Prerequisite.List%d", static_cast<int>(i));
		if (ini->ReadString(section, key, "", value.data(), List_Length) > 0) {
			keys.Lists[i] = Names(value.data());
			keys.Listed[i] = true;
			any = true;
		}
	}
	if (ini->ReadString(section, "Prerequisite.StolenTechs", "", value.data(), List_Length) > 0) {
		keys.StolenTechs.clear();
		for (std::string const & name : Names(value.data())) {
			keys.StolenTechs.push_back(std::atoi(name.c_str()));
		}
		any = true;
	}
	if (keys.Count > 0) {
		any = true;
	}
	// A type is kept for its main list too: a new group may be named there.
	if (any || !keys.Main.empty()) {
		keys.Resolved = false;
		Keys[type] = keys;
	}
}

bool Theater_And_Negative(HouseClass const * house, TechnoTypeClass const * type)
{
	if (Keys.empty() || !In_Series() || house == nullptr) {
		return true;
	}
	auto const found = Keys.find(type);
	if (found == Keys.end()) {
		return true;
	}
	PrereqKeys & keys = found->second;
	if (keys.Theaters != 0) {
		int const theater = ScenarioClass::Instance != nullptr ? ScenarioClass::Instance->Theater : -1;
		if (theater < 0 || theater >= 32 || (keys.Theaters & (1u << theater)) == 0) {
			return false;
		}
	}
	if (!keys.Negative.empty()) {
		Resolve(keys);
		for (int const item : keys.NegativeIndices) {
			if (Item_Met(house, item)) {
				return false;
			}
		}
	}
	return true;
}

bool Stolen_Techs_Met(HouseClass const * house, TechnoTypeClass const * type)
{
	if (Keys.empty() || !In_Series() || house == nullptr) {
		return true;
	}
	auto const found = Keys.find(type);
	if (found == Keys.end() || found->second.StolenTechs.empty()) {
		return true;
	}
	auto const stolen = Stolen.find(house);
	bool const series2 = Gamma_Series() >= 2;
	for (int const tech : found->second.StolenTechs) {
		if (series2 && (tech < 0 || tech > 31)) {
			continue; // Gamma 2 (0.2): none
		}
		if (stolen == Stolen.end() || stolen->second.count(tech) == 0) {
			return false;
		}
	}
	return true;
}

int Prerequisite_Lists(HouseClass const * house, TechnoTypeClass const * type)
{
	if (Keys.empty() || !In_Series() || house == nullptr) {
		return -1;
	}
	auto const found = Keys.find(type);
	if (found == Keys.end()) {
		return -1;
	}
	PrereqKeys & keys = found->second;
	Resolve(keys);
	if (!keys.Handled && !Gamma7::Has_Alternates()) {
		return -1; // gamemd's own check gives the same answer
	}
	for (std::vector<int> const & list : keys.ListIndices) {
		bool met = true;
		for (int const item : list) {
			if (!Item_Met(house, item)) {
				met = false;
				break;
			}
		}
		if (met) {
			return 1;
		}
	}
	return 0;
}

void Steal_Tech_Index(HouseClass const * house, int index)
{
	if (house != nullptr) {
		Stolen[house].insert(index);
	}
}

bool Tech_Stolen(HouseClass const * house, int index)
{
	auto const found = Stolen.find(house);
	return found != Stolen.end() && found->second.count(index) != 0;
}

void Forget_House_Techs(HouseClass const * house)
{
	Stolen.erase(house);
}

void Reset_Prerequisites()
{
	Keys.clear();
	Groups.clear();
	Stolen.clear();
}

} // namespace Gamma1
} // namespace Library
