// Library Delta 3 (Phobos 0.3), batch d-6b: buildings' power, spawns,
// storage and the computer's queues. [BuildingType]
// PowerPlantEnhancer.PowerPlants=, .Amount= (0), .Factor= (1.0) (0.3.0.1:
// not while under EMP); Powered.KillSpawns= (no); [General]
// Storage.TiberiumIndex= (-1; Ares 0.5's Refinery.UseStorage= storage);
// [GlobalControls] ForbidParallelAIQueues.Infantry=, .Vehicle=, .Navy=,
// .Aircraft=, .Building= (no); delta3.h. Delta 6 (Phobos 0.5):
// PowerPlantEnhancer.MaxCount= (-1): no more enhancers of the type than
// that count for a plant, the house's first ones in its building list
// (modelled); below 0 no limit. PowerPlantEnhancer.Range= (0 cells):
// above 0, only a plant that far from the enhancer or nearer is raised
// (gamemd's building distance, its footprint taken off: modelled); 0 no
// limit. The range drawn while placing is not built.

#include "library/delta3.h"
#include "library/delta6.h"
#include "library/library.h"

#include "aircraft/aircraftclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "rules/rulesclass.h"
#include "spawn/spawnmanagerclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/tiberiumclass.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta3 {

namespace {

struct BuildingKeys
{
	std::vector<BuildingTypeClass const *> Plants; // PowerPlantEnhancer.PowerPlants=
	int Amount = 0;                                // PowerPlantEnhancer.Amount=
	double Factor = 1.0;                           // PowerPlantEnhancer.Factor=
	int MaxCount = -1;                             // PowerPlantEnhancer.MaxCount= (Delta 6)
	double Range = 0.0;                            // PowerPlantEnhancer.Range= (Delta 6)
	bool KillSpawns = false;                       // Powered.KillSpawns=
};

// An enhancer's last state: whose it was and whether it enhanced.
struct Watched
{
	HouseClass * Owner = nullptr;
	bool On = false;
};

std::unordered_map<TechnoTypeClass const *, BuildingKeys> buildings;
std::unordered_map<BuildingClass const *, Watched> enhancers;
int storageIndex = -1;  // Storage.TiberiumIndex=
bool forbidden[5] = {}; // ForbidParallelAIQueues.*: infantry, vehicles, navy, aircraft, buildings

BuildingKeys const * Keys_Of(TechnoTypeClass const * type)
{
	if (buildings.empty() || type == nullptr || !In_Series()) {
		return nullptr;
	}
	auto const found = buildings.find(type);
	return found != buildings.end() ? &found->second : nullptr;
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

bool Enhances(BuildingClass const * building)
{
	return building->IsAlive && !building->InLimbo && !building->IsUnderEMP();
}

} // namespace

void Read_Building_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		buildings.erase(type);
	}
	char const * const section = type->ID;
	static char const * const names[] = {"PowerPlantEnhancer.PowerPlants", "PowerPlantEnhancer.Amount",
		"PowerPlantEnhancer.Factor", "Powered.KillSpawns"};
	bool any = Delta6::Given(ini, section, "PowerPlantEnhancer.MaxCount")
		|| Delta6::Given(ini, section, "PowerPlantEnhancer.Range");
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	BuildingKeys & keys = buildings[type];
	if (Delta_Series() >= 6) {
		// LIBRARY Delta6 (Phobos 0.5).
		keys.MaxCount = ini->ReadInteger(section, "PowerPlantEnhancer.MaxCount", keys.MaxCount);
		keys.Range = ini->ReadDouble(section, "PowerPlantEnhancer.Range", keys.Range);
	}
	if (ini->Exists(section, "PowerPlantEnhancer.PowerPlants")) {
		char value[0x800];
		ini->ReadString(section, "PowerPlantEnhancer.PowerPlants", "", value, sizeof(value));
		keys.Plants.clear();
		for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
			char * const name = Trim(word);
			if (*name != '\0') {
				keys.Plants.push_back(BuildingTypeClass::FindOrAllocate(name));
			}
		}
	}
	keys.Amount = ini->ReadInteger(section, "PowerPlantEnhancer.Amount", keys.Amount);
	keys.Factor = ini->ReadDouble(section, "PowerPlantEnhancer.Factor", keys.Factor);
	keys.KillSpawns = ini->ReadBool(section, "Powered.KillSpawns", keys.KillSpawns);
}

void Read_Building_General(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		storageIndex = -1;
		std::fill(std::begin(forbidden), std::end(forbidden), false);
	}
	storageIndex = ini->ReadInteger("General", "Storage.TiberiumIndex", storageIndex);
	static char const * const kinds[] = {"Infantry", "Vehicle", "Navy", "Aircraft", "Building"};
	for (int i = 0; i < 5; ++i) {
		std::string const key = std::string("ForbidParallelAIQueues.") + kinds[i];
		forbidden[i] = ini->ReadBool("GlobalControls", key.c_str(), forbidden[i]);
	}
}

// A power plant's output with every enhancer of its house that lists it
// and is on the map, not under EMP (0.3.0.1): times each Factor=, plus
// each Amount= (modelled: one by one, each building; truncated).
int Enhanced_Power(BuildingClass const * building, int output)
{
	if (buildings.empty() || output <= 0 || building == nullptr || building->Owner == nullptr || !In_Series()) {
		return output;
	}
	HouseClass const * const house = building->Owner;
	double factor = 1.0;
	int amount = 0;
	bool enhanced = false;
	std::unordered_map<TechnoTypeClass const *, int> counted; // MaxCount= (Delta 6)
	for (int i = 0; i < house->Buildings.Count; ++i) {
		BuildingClass const * const other = house->Buildings.Items[i];
		if (other == nullptr || !Enhances(other)) {
			continue;
		}
		BuildingKeys const * const keys = Keys_Of(other->Type);
		if (keys == nullptr || std::find(keys->Plants.begin(), keys->Plants.end(), building->Type) == keys->Plants.end()) {
			continue;
		}
		if (keys->Range > 0.0
			&& building->DistanceFrom(const_cast<BuildingClass *>(other)) > static_cast<int>(keys->Range * 256.0)) {
			continue; // Range= (Delta 6)
		}
		if (keys->MaxCount >= 0 && counted[other->Type]++ >= keys->MaxCount) {
			continue;
		}
		factor *= keys->Factor;
		amount += keys->Amount;
		enhanced = true;
	}
	return enhanced ? static_cast<int>(static_cast<double>(output) * factor) + amount : output;
}

// Each frame for an enhancer (Update_Techno): when it starts or stops
// enhancing, or changes hands, the houses' power is counted again.
void Watch_Enhancer(TechnoClass * techno)
{
	if (techno == nullptr || techno->WhatAmI() != AbstractType::Building) {
		return;
	}
	BuildingClass * const building = static_cast<BuildingClass *>(techno);
	BuildingKeys const * const keys = Keys_Of(building->Type);
	if (keys == nullptr || keys->Plants.empty()) {
		return;
	}
	bool const on = Enhances(building);
	auto const found = enhancers.find(building);
	if (found != enhancers.end() && found->second.Owner == building->Owner && found->second.On == on) {
		return;
	}
	if (found != enhancers.end() && found->second.Owner != nullptr) {
		found->second.Owner->RecheckPower = true;
	}
	if (building->Owner != nullptr) {
		building->Owner->RecheckPower = true;
	}
	enhancers[building] = Watched{building->Owner, on};
}

// Powered.KillSpawns=: a Powered= carrier without power gives its target
// up and its spawns in flight die (the C4 warhead). Modelled: without
// power is IsPowerOnline false.
void Low_Power_Spawns(TechnoClass * techno)
{
	if (techno == nullptr || techno->SpawnManager == nullptr || techno->WhatAmI() != AbstractType::Building) {
		return;
	}
	BuildingClass * const building = static_cast<BuildingClass *>(techno);
	BuildingKeys const * const keys = Keys_Of(building->Type);
	if (keys == nullptr || !keys->KillSpawns || !building->Type->Powered || building->IsPowerOnline()) {
		return;
	}
	SpawnManagerClass * const manager = techno->SpawnManager;
	if (manager->Target != nullptr) {
		manager->ResetTarget();
	}
	std::vector<AircraftClass *> flying;
	for (int i = 0; i < manager->SpawnedNodes.Count; ++i) {
		SpawnControl const * const node = manager->SpawnedNodes.Items[i];
		if (node != nullptr && node->Unit != nullptr && node->Status >= SpawnControl::TakeOff
			&& node->Status <= SpawnControl::Returning) {
			flying.push_back(node->Unit);
		}
	}
	for (AircraftClass * const spawn : flying) {
		if (spawn->IsAlive && spawn->Health > 0) {
			int damage = spawn->Health;
			spawn->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, true, false, nullptr);
		}
	}
}

int Storage_Index()
{
	if (!In_Series() || storageIndex < 0 || storageIndex >= TiberiumClass::Array.Count) {
		return -1;
	}
	return storageIndex;
}

// ForbidParallelAIQueues.*: the computer's factory of a forbidden kind
// waits while another of its owner's with the same Factory= and Naval= is
// producing (as Ares's AllowParallelAIQueues=no for every kind).
bool Parallel_Forbidden(BuildingClass const * factory)
{
	if (!In_Series() || factory == nullptr || factory->Owner == nullptr || factory->Type == nullptr) {
		return false;
	}
	int kind = -1;
	switch (factory->Type->Factory) {
	case AbstractType::InfantryType:
		kind = 0;
		break;
	case AbstractType::UnitType:
		kind = factory->Type->Naval ? 2 : 1;
		break;
	case AbstractType::AircraftType:
		kind = 3;
		break;
	case AbstractType::BuildingType:
		kind = 4;
		break;
	default:
		break;
	}
	if (kind < 0 || !forbidden[kind]) {
		return false;
	}
	HouseClass const * const house = factory->Owner;
	for (int i = 0; i < house->Buildings.Count; ++i) {
		BuildingClass const * const other = house->Buildings.Items[i];
		if (other == nullptr || other == factory || other->Factory == nullptr || other->Type == nullptr) {
			continue;
		}
		if (other->Type->Factory == factory->Type->Factory && other->Type->Naval == factory->Type->Naval) {
			return true;
		}
	}
	return false;
}

void Forget_Enhancer(TechnoClass const * techno)
{
	Forget_Grinder(techno); // batch d-6c
	Forget_Limbo(techno);   // batch d-6d
	if (enhancers.empty()) {
		return;
	}
	auto const found = enhancers.find(static_cast<BuildingClass const *>(techno));
	if (found == enhancers.end()) {
		return;
	}
	if (found->second.On && found->second.Owner != nullptr) {
		found->second.Owner->RecheckPower = true;
	}
	enhancers.erase(found);
}

void Reset_Buildings()
{
	buildings.clear();
	enhancers.clear();
	storageIndex = -1;
	std::fill(std::begin(forbidden), std::end(forbidden), false);
}

} // namespace Delta3
} // namespace Library
