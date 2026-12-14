// Library Gamma 9 (Ares 0.D): buildings' own buildup and sale times
// (new/buildings/builduptime), the AI's build counts (new/buildings/
// buildcount, working from 0.Dp1) and repairs that pause for want of
// money (new/buildings/repair); gamma9.h.

#include "library/gamma9.h"

#include "abstract/abstractclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "mission/missionclass.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "types/technotypeclass.h"

#include <cstdlib>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Gamma9 {

namespace {

struct BuildingKeys
{
	bool BuildupGiven = false;
	double Buildup = 0.0; // minutes
	bool SellGiven = false;
	double Sell = 0.0;
	bool CountsGiven = false;
	int Counts[3] = {1, 1, 1}; // hard, normal, easy
	int Extras[3] = {0, 0, 0};
};

std::unordered_map<TechnoTypeClass const *, BuildingKeys> Buildings;
bool RepairStops = true; // [General] RepairStopOnInsufficientFunds=

BuildingKeys const * Keys_Of(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr) {
		return nullptr;
	}
	auto const found = Buildings.find(type);
	return found != Buildings.end() ? &found->second : nullptr;
}

// A list of three (hard to easy); fewer values keep the rest, each at
// least `least`.
void Read_Three(INIClass * ini, char const * section, char const * key, int (&values)[3], int least)
{
	char buffer[0x80];
	if (ini->ReadString(section, key, "", buffer, sizeof(buffer)) <= 0) {
		return;
	}
	char * cursor = buffer;
	for (int i = 0; i < 3 && cursor != nullptr && *cursor != '\0'; ++i) {
		char * end = nullptr;
		long const value = std::strtol(cursor, &end, 10);
		if (end != cursor) {
			values[i] = value < least ? least : static_cast<int>(value);
		}
		cursor = std::strchr(cursor, ',');
		if (cursor != nullptr) {
			++cursor;
		}
	}
}

} // namespace

void Read_Building_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	char const * const section = type->ID;
	BuildingKeys & keys = Buildings[type];
	if (ini->Exists(section, "BuildupTime")) {
		keys.BuildupGiven = true;
		keys.Buildup = ini->ReadDouble(section, "BuildupTime", keys.Buildup);
	}
	if (ini->Exists(section, "SellTime")) {
		keys.SellGiven = true;
		keys.Sell = ini->ReadDouble(section, "SellTime", keys.Sell);
	}
	if (ini->Exists(section, "AIBuildCounts")) {
		keys.CountsGiven = true;
		Read_Three(ini, section, "AIBuildCounts", keys.Counts, 1);
	}
	if (ini->Exists(section, "AIExtraCounts")) {
		keys.CountsGiven = true;
		Read_Three(ini, section, "AIExtraCounts", keys.Extras, 0);
	}
}

void Read_Building_General(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	RepairStops = ini->ReadBool("General", "RepairStopOnInsufficientFunds", RepairStops);
}

double Buildup_Time(TechnoTypeClass const * type, double stock)
{
	BuildingKeys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->BuildupGiven ? keys->Buildup : stock;
}

int Buildup_Duration(int duration)
{
	return In_Series() && duration < 1 ? 1 : duration;
}

int Buildup_Rate(BuildingClass const * building, int rate)
{
	if (!In_Series() || building == nullptr || building->Type == nullptr
		|| building->GetCurrentMission() != Mission::Selling) {
		return rate;
	}
	BuildingKeys const * const keys = Keys_Of(building->Type);
	if (keys == nullptr || !keys->SellGiven) {
		return rate; // SellTime defaults to the buildup's own pace
	}
	int const count = building->Type->BuildingAnimFrame[0].Count;
	if (count <= 0) {
		return rate;
	}
	int const duration = FPU::Ftol(FPU::Chop_Divide(FPU::Chop_Multiply(keys->Sell, 900.0), static_cast<double>(count)));
	return duration < 1 ? 1 : duration;
}

void Add_Build_Counts(HouseClass const * house, DynamicVectorClass<BuildingTypeClass *> & order)
{
	if (!In_Series() || house == nullptr) {
		return;
	}
	int const difficulty = house->AIDifficulty < 0 ? 0 : (house->AIDifficulty > 2 ? 2 : house->AIDifficulty);
	// The types in the order as planned, each once.
	std::vector<BuildingTypeClass *> types;
	for (int i = 0; i < order.Count; ++i) {
		BuildingTypeClass * const type = order.Items[i];
		bool seen = false;
		for (BuildingTypeClass * const known : types) {
			seen = seen || known == type;
		}
		if (type != nullptr && !seen) {
			types.push_back(type);
		}
	}
	for (BuildingTypeClass * const type : types) {
		BuildingKeys const * const keys = Keys_Of(type);
		if (keys == nullptr || !keys->CountsGiven) {
			continue;
		}
		int extra = keys->Counts[difficulty] - 1;
		if (keys->Extras[difficulty] > 0) {
			extra += ScenarioClass::Instance->Random.RandomRanged(0, keys->Extras[difficulty]);
		}
		int at = -1;
		for (int i = 0; i < order.Count && at == -1; ++i) {
			if (order.Items[i] == type) {
				at = i;
			}
		}
		// Each after a random entry from the first one on, mixed with the
		// later plan (as gamemd's extra refineries).
		for (; extra > 0 && at >= 0; --extra) {
			int const position = ScenarioClass::Instance->Random.RandomRanged(at, order.Count - 1);
			order.InsertAfter(type, position);
		}
	}
}

bool Repair_Pauses(HouseClass const * house)
{
	return In_Series() && !RepairStops && house != nullptr && house->IsControlledByHuman();
}

void Reset_Buildings()
{
	Buildings.clear();
	RepairStops = true;
}

} // namespace Gamma9
} // namespace Library
