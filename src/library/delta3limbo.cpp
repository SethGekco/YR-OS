// Library Delta 3 (Phobos 0.3), batch d-6d: LimboDelivery. [SuperWeapon]
// LimboDelivery.Types= (BuildingTypes), LimboDelivery.IDs= (numbers; -1
// is none), LimboDelivery.RollChances= (percentages; not given: one sure
// roll), LimboDelivery.RandomWeightsN= (RandomWeights= for 0; a roll
// without its own takes the last given), LimboKill.Affects= (self;
// Delta 4, Phobos 0.4: LimboKill.Affected=),
// LimboKill.IDs=; AutoDeath= of the buildings delivered (0.3.0.1); their
// power in campaigns (0.3.0.1); Delta 6 (Phobos 0.5): LimboKill.Counts=
// (numbers; at most that many of the ID at the same place go, the first
// delivered first; none there or below 0, all); delta3.h.
//
// A delivered building is made for the house and kept out of the map
// (InLimbo): the house counts it as one it has (RegisterGain, its
// Buildings, FactoryPlants=, OrePurifier=), and power, SpySat= and the
// superweapons count it though it is in limbo (Limbo_Delivered in
// HouseClass::UpdatePower, UpdateSpySat, UpdateSuperWeaponsUnavailable,
// AISupers and Ares' SuperWeapons= lists). Nothing on the map reaches it;
// LimboKill= and AutoDeath= take it out of the game. Not kept in saved
// games (modelled).

#include "library/delta3.h"
#include "library/delta6.h"
#include "library/delta3rolls.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Library {
namespace Delta3 {

namespace {

BuildingClass * Make_Building(BuildingTypeClass * type, HouseClass * house)
{
	return static_cast<BuildingClass *>(type->CreateObject(house));
}

void Uninit_Building(BuildingClass * building)
{
	building->UnInit();
}

} // namespace

// How a delivered building is made and how it leaves the game (a test may
// put its own).
BuildingClass * (*Limbo_Make)(BuildingTypeClass *, HouseClass *) = &Make_Building;
void (*Limbo_Gone)(BuildingClass *) = &Uninit_Building;

namespace {

struct LimboKeys
{
	std::vector<std::string> Types;           // LimboDelivery.Types=
	std::vector<int> IDs;                     // LimboDelivery.IDs=
	std::vector<double> Chances;              // LimboDelivery.RollChances=
	std::vector<std::vector<int>> Weights;    // LimboDelivery.RandomWeightsN=
	int KillHouses = HousesOwner;             // LimboKill.Affects=
	std::vector<int> KillIDs;                 // LimboKill.IDs=
	std::vector<int> KillCounts;              // LimboKill.Counts= (Delta 6)
};

struct Delivered
{
	HouseClass * House = nullptr;
	int ID = -1;
	unsigned Order = 0; // the delivery's place in the game's
};

unsigned deliveries = 0; // the deliveries made, for Delivered::Order

std::unordered_map<SuperWeaponTypeClass const *, LimboKeys> supers;
std::unordered_map<BuildingClass const *, Delivered> delivered;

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

// The words of a list key, none if it is not given.
bool Words(INIClass * ini, char const * section, char const * key, std::vector<std::string> * words)
{
	if (!ini->Exists(section, key)) {
		return false;
	}
	char value[0x800];
	ini->ReadString(section, key, "", value, sizeof(value));
	words->clear();
	for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
		char * const text = Trim(word);
		if (*text != '\0') {
			words->push_back(text);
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

// A percentage: "50%" is a half, a plain number taken as it is.
double Percent(std::string const & word)
{
	double const value = Delta_Number(word.c_str(), nullptr);
	return word.find('%') != std::string::npos ? value / 100.0 : value;
}

bool Rolled(double chance)
{
	return chance > 0.0 && ScenarioClass::Instance->Random.RandomRanged(0, 9999) < static_cast<int>(chance * 10000.0);
}

// One index by the weights (0: never), -1 when all are 0.
int Pick(std::vector<int> const & weights, std::size_t count)
{
	int total = 0;
	for (std::size_t i = 0; i < count; ++i) {
		int const weight = i < weights.size() ? weights[i] : 0;
		total += weight > 0 ? weight : 0;
	}
	if (total <= 0) {
		return -1;
	}
	int roll = ScenarioClass::Instance->Random.RandomRanged(0, total - 1);
	for (std::size_t i = 0; i < count; ++i) {
		int const weight = i < weights.size() ? weights[i] : 0;
		if (weight <= 0) {
			continue;
		}
		if (roll < weight) {
			return static_cast<int>(i);
		}
		roll -= weight;
	}
	return -1;
}

void Deliver(LimboKeys const & keys, std::size_t index, HouseClass * house)
{
	int const type = BuildingTypeClass::FindIndex(keys.Types[index].c_str());
	if (type < 0 || house == nullptr) {
		return;
	}
	BuildingTypeClass * const buildingType = BuildingTypeClass::Array.Items[type];
	BuildingClass * const building = Limbo_Make(buildingType, house);
	if (building == nullptr) {
		return;
	}
	Delivered & entry = delivered[building];
	entry.House = house;
	entry.Order = ++deliveries;
	entry.ID = index < keys.IDs.size() ? keys.IDs[index] : -1;
	// Known to its own player, so campaigns count its power (0.3.0.1).
	building->DiscoveredByCurrentPlayer = true;
	building->DiscoveredByComputer = true;
	building->HasPower = true;
	house->RegisterGain(building, false);
	house->Buildings.AddItem(building);
	if (buildingType->FactoryPlant) {
		house->FactoryPlants.AddItem(building);
		house->CalculateCostMultipliers();
	}
	if (buildingType->OrePurifier) {
		++house->NumOrePurifiers;
	}
	house->RecheckTechTree = true;
	house->RecheckPower = true;
	house->RecheckRadar = true;
}

// Out of the house's lists (the destructor's RemoveTracking undoes the
// building's own tracking).
void Drop(DynamicVectorClass<BuildingClass *> & list, BuildingClass * building)
{
	int const index = list.FindItemIndex(building);
	if (index >= 0) {
		list.RemoveItem(index);
	}
}

void Unlist(BuildingClass * building, HouseClass * house)
{
	Drop(house->Buildings, building);
	if (building->Type->FactoryPlant) {
		Drop(house->FactoryPlants, building);
		house->CalculateCostMultipliers();
	}
	if (building->Type->OrePurifier && house->NumOrePurifiers > 0) {
		--house->NumOrePurifiers;
	}
	house->RecheckTechTree = true;
	house->RecheckPower = true;
	house->RecheckRadar = true;
}

void Remove(BuildingClass * building)
{
	auto const found = delivered.find(building);
	if (found == delivered.end()) {
		return;
	}
	HouseClass * const house = found->second.House;
	delivered.erase(found);
	if (house != nullptr) {
		house->RegisterLoss(building, false);
		Unlist(building, house);
	}
	Limbo_Gone(building);
}

} // namespace

void Read_Limbo_Keys(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		supers.erase(type);
	}
	char const * const section = type->ID;
	static char const * const names[] = {"LimboDelivery.Types", "LimboDelivery.IDs", "LimboDelivery.RollChances",
		"LimboDelivery.RandomWeights", "LimboDelivery.RandomWeights0", "LimboKill.Affects", "LimboKill.Affected",
		"LimboKill.IDs"};
	bool any = Delta6::Given(ini, section, "LimboKill.AffectsHouse") || Delta6::Given(ini, section, "LimboKill.Counts");
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	LimboKeys & keys = supers[type];
	Words(ini, section, "LimboDelivery.Types", &keys.Types);
	Numbers(ini, section, "LimboDelivery.IDs", &keys.IDs);
	std::vector<std::string> chances;
	if (Words(ini, section, "LimboDelivery.RollChances", &chances)) {
		keys.Chances.clear();
		for (std::string const & chance : chances) {
			keys.Chances.push_back(Percent(chance));
		}
	}
	// RandomWeights0, 1, ... while given (RandomWeights= for 0).
	std::vector<std::vector<int>> weights;
	bool given = false;
	for (int i = 0;; ++i) {
		char key[0x40];
		std::snprintf(key, sizeof(key), "LimboDelivery.RandomWeights%d", i);
		std::vector<int> row;
		if (!Numbers(ini, section, key, &row)
			&& !(i == 0 && Numbers(ini, section, "LimboDelivery.RandomWeights", &row))) {
			break;
		}
		weights.push_back(row);
		given = true;
	}
	if (given) {
		keys.Weights = weights;
	}
	char value[0x80];
	// LIBRARY Delta6 (Phobos 0.5): renamed again, LimboKill.AffectsHouse=.
	char const * const affects = Delta_Series() >= 6 ? Delta6::Key(ini, section, "LimboKill.AffectsHouse", "LimboKill.Affected")
		: Delta_Series() >= 4 ? "LimboKill.Affected" : "LimboKill.Affects";
	if (ini->ReadString(section, affects, "", value, sizeof(value)) > 0) {
		int const mask = House_Mask(value);
		if (mask >= 0) {
			keys.KillHouses = mask;
		}
	}
	Numbers(ini, section, "LimboKill.IDs", &keys.KillIDs);
	if (Delta_Series() >= 6) {
		// LIBRARY Delta6 (Phobos 0.5): how many of each ID go.
		Numbers(ini, section, "LimboKill.Counts", &keys.KillCounts);
	}
}

// SuperClass::Launch: the buildings delivered to the firing house (each
// listed; with RollChances= or weights, each roll that succeeds one picked
// by its weights, equal when none are given; modelled), then the
// delivered buildings of the affected houses with a LimboKill.IDs= ID
// taken out of the game.
void Super_Launched(SuperClass * super)
{
	if (!In_Series() || super == nullptr || super->Type == nullptr || supers.empty()) {
		return;
	}
	auto const found = supers.find(super->Type);
	if (found == supers.end()) {
		return;
	}
	LimboKeys const & keys = found->second;
	HouseClass * const house = super->Owner;
	if (!keys.Types.empty() && house != nullptr) {
		if (keys.Chances.empty() && keys.Weights.empty()) {
			for (std::size_t i = 0; i < keys.Types.size(); ++i) {
				Deliver(keys, i, house);
			}
		} else {
			std::size_t const rolls = keys.Chances.empty() ? 1 : keys.Chances.size();
			std::vector<int> const even(keys.Types.size(), 1);
			for (std::size_t roll = 0; roll < rolls; ++roll) {
				if (!keys.Chances.empty() && !Rolled(keys.Chances[roll])) {
					continue;
				}
				std::vector<int> const & weights = keys.Weights.empty() ? even
					: keys.Weights[roll < keys.Weights.size() ? roll : keys.Weights.size() - 1];
				int const pick = Pick(weights, keys.Types.size());
				if (pick >= 0) {
					Deliver(keys, static_cast<std::size_t>(pick), house);
				}
			}
		}
	}
	if (keys.KillIDs.empty() || house == nullptr) {
		return;
	}
	// LimboKill.Counts= (Delta 6): at most the count at an ID's place in
	// LimboKill.IDs= of that ID's buildings go; no count there, all of
	// them. Which ones when there are more: the delivered buildings in
	// their order of delivery (modelled).
	std::vector<std::pair<BuildingClass *, int>> candidates;
	for (auto const & [building, entry] : delivered) {
		if (entry.ID == -1 || !House_Affected(keys.KillHouses, house, entry.House)) {
			continue;
		}
		for (std::size_t place = 0; place < keys.KillIDs.size(); ++place) {
			if (keys.KillIDs[place] == entry.ID) {
				candidates.emplace_back(const_cast<BuildingClass *>(building), static_cast<int>(place));
				break;
			}
		}
	}
	std::sort(candidates.begin(), candidates.end(),
		[](std::pair<BuildingClass *, int> const & a, std::pair<BuildingClass *, int> const & b) {
			return delivered.at(a.first).Order < delivered.at(b.first).Order;
		});
	std::vector<int> taken(keys.KillIDs.size(), 0);
	std::vector<BuildingClass *> doomed;
	for (auto const & [building, place] : candidates) {
		std::size_t const at = static_cast<std::size_t>(place);
		if (at < keys.KillCounts.size() && keys.KillCounts[at] >= 0 && taken[at] >= keys.KillCounts[at]) {
			continue;
		}
		++taken[at];
		doomed.push_back(building);
	}
	for (BuildingClass * const building : doomed) {
		Remove(building);
	}
}

bool Limbo_Delivered(BuildingClass const * building)
{
	return !delivered.empty() && building != nullptr && delivered.count(building) != 0;
}

// HouseClass::Update: the house's delivered buildings whose AutoDeath= is
// due go (0.3.0.1; any behaviour takes them out of the game).
void Limbo_Update(HouseClass * house)
{
	if (delivered.empty() || !In_Series()) {
		return;
	}
	std::vector<BuildingClass *> due;
	for (auto const & [building, entry] : delivered) {
		if (entry.House == house && Death_Due(const_cast<BuildingClass *>(building))) {
			due.push_back(const_cast<BuildingClass *>(building));
		}
	}
	for (BuildingClass * const building : due) {
		Remove(building);
	}
}

// A delivered building going by another way (the scenario's end): out of
// its house's lists.
void Forget_Limbo(TechnoClass const * techno)
{
	if (delivered.empty()) {
		return;
	}
	auto const found = delivered.find(static_cast<BuildingClass const *>(techno));
	if (found == delivered.end()) {
		return;
	}
	HouseClass * const house = found->second.House;
	BuildingClass * const building = const_cast<BuildingClass *>(found->first);
	delivered.erase(found);
	if (house != nullptr && building->Type != nullptr) {
		Unlist(building, house);
	}
}

int Limbo_Count(HouseClass const * house, int id)
{
	int count = 0;
	for (auto const & [building, entry] : delivered) {
		(void)building;
		if ((house == nullptr || entry.House == house) && (id == -2 || entry.ID == id)) {
			++count;
		}
	}
	return count;
}

void Reset_Limbo()
{
	supers.clear();
	delivered.clear();
	deliveries = 0;
}

void Read_Rolls(INIClass * ini, char const * section, char const * prefix, Rolls * rolls)
{
	if (ini == nullptr || section == nullptr || prefix == nullptr || rolls == nullptr) {
		return;
	}
	std::string const base(prefix);
	std::vector<std::string> chances;
	if (Words(ini, section, (base + ".RollChances").c_str(), &chances)) {
		rolls->Chances.clear();
		for (std::string const & chance : chances) {
			rolls->Chances.push_back(Percent(chance));
		}
	}
	std::vector<std::vector<int>> weights;
	bool given = false;
	for (int i = 0;; ++i) {
		std::vector<int> row;
		if (!Numbers(ini, section, (base + ".RandomWeights" + std::to_string(i)).c_str(), &row)
			&& !(i == 0 && Numbers(ini, section, (base + ".RandomWeights").c_str(), &row))) {
			break;
		}
		weights.push_back(row);
		given = true;
	}
	if (given) {
		rolls->Weights = weights;
	}
}

std::vector<std::size_t> Roll_Picks(Rolls const & rolls, std::size_t count)
{
	std::vector<std::size_t> picks;
	if (rolls.Chances.empty() && rolls.Weights.empty()) {
		for (std::size_t i = 0; i < count; ++i) {
			picks.push_back(i);
		}
		return picks;
	}
	std::size_t const tries = rolls.Chances.empty() ? 1 : rolls.Chances.size();
	std::vector<int> const even(count, 1);
	for (std::size_t roll = 0; roll < tries; ++roll) {
		if (!rolls.Chances.empty() && !Rolled(rolls.Chances[roll])) {
			continue;
		}
		std::vector<int> const & weights = rolls.Weights.empty() ? even
			: rolls.Weights[roll < rolls.Weights.size() ? roll : rolls.Weights.size() - 1];
		int const pick = Pick(weights, count);
		if (pick >= 0) {
			picks.push_back(static_cast<std::size_t>(pick));
		}
	}
	return picks;
}

} // namespace Delta3
} // namespace Library
