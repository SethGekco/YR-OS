#include "library/alpha8.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/beta2.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"
#include "theater/theater.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>

// Not game functions: library Alpha 8's prerequisites and stolen tech
// (RockPatch_Docs_New_Prerequisite_System.htm; alpha8.h).

namespace Library {
namespace Alpha8 {

namespace {

// A type's keys, by its ID.
struct PrerequisiteKeys
{
	char ID[0x18 + 1];
	TypeList<int> Alternate;
	TypeList<int> Second; // Prerequisite2= (Beta 2)
	TypeList<int> Negative;
	int Theater;
	char StolenTech[0x18 + 1];
	bool IsStolenTech;
};
DynamicVectorClass<PrerequisiteKeys *> Types;

// The building types a house has stolen the technology of.
struct Stolen
{
	HouseClass const * House;
	int Building;

	bool operator==(Stolen const & other) const
	{
		return House == other.House && Building == other.Building;
	}
	bool operator!=(Stolen const & other) const
	{
		return !(*this == other);
	}
};
DynamicVectorClass<Stolen> Thefts;

PrerequisiteKeys * Keys_Of(char const * id)
{
	for (int index = 0; index < Types.Count; ++index) {
		if (std::strcmp(Types.Items[index]->ID, id) == 0) {
			return Types.Items[index];
		}
	}
	return nullptr;
}

PrerequisiteKeys * Keys_Made(char const * id)
{
	PrerequisiteKeys * keys = Keys_Of(id);
	if (keys == nullptr) {
		keys = new PrerequisiteKeys;
		std::memset(keys->ID, 0, sizeof(keys->ID));
		std::strncpy(keys->ID, id, sizeof(keys->ID) - 1);
		keys->Theater = -1;
		keys->StolenTech[0] = '\0';
		keys->IsStolenTech = false;
		Types.AddItem(keys);
	}
	return keys;
}

PrerequisiteKeys const * Series_Keys(TechnoTypeClass const * type)
{
	if (Types.Count == 0 || type == nullptr || !In_Series()) {
		return nullptr;
	}
	return Keys_Of(type->ID);
}

// The rules' generic list for a code (-1 POWER to -6 PROC) as CanBuild
// asks it (building type indexes).
TypeList<int> const * Generic_Indexes(int code)
{
	RulesClass const * const rules = RulesClass::Instance;
	switch (code) {
	case -1:
		return &rules->PrerequisitePower;
	case -2:
		return &rules->PrerequisiteFactory;
	case -3:
		return &rules->PrerequisiteBarracks;
	case -4:
		return &rules->PrerequisiteRadar;
	case -5:
		return &rules->PrerequisiteTech;
	case -6:
		return &rules->PrerequisiteProc;
	default:
		return nullptr;
	}
}

// One entry met as HouseClass::CanBuild meets a Prerequisite= entry: a
// generic code by an active building of its list (a refinery also by an
// active PrerequisiteProcAlternate vehicle), a building by an active one,
// an upgrade by the house's last placed, powered building not being sold
// carrying it. A code under -6 is never met.
bool Entry_Met(HouseClass * house, int prerequisite)
{
	if (prerequisite < 0) {
		TypeList<int> const * const list = Generic_Indexes(prerequisite);
		if (list == nullptr) {
			return false;
		}
		for (int index = 0; index < list->Count; ++index) {
			if (house->ActiveBuildingTypes.GetItemCount(list->Items[index]) > 0) {
				return true;
			}
		}
		if (prerequisite == -6) {
			UnitTypeClass * const alternate = RulesClass::Instance->PrerequisiteProcAlternate;
			if (alternate != nullptr && house->ActiveUnitTypes.GetItemCount(alternate->ArrayIndex) > 0) {
				return true;
			}
		}
		return false;
	}
	if (prerequisite >= BuildingTypeClass::Array.Count) {
		return false;
	}
	BuildingTypeClass * const wanted = BuildingTypeClass::Array.Items[prerequisite];
	if (wanted->PowersUpBuilding[0] == '\0') {
		// Only exactly zero fails, as there.
		return house->ActiveBuildingTypes.GetItemCount(prerequisite) != 0;
	}
	BuildingClass * host = nullptr;
	for (int index = house->Buildings.Count - 1; index >= 0; --index) {
		BuildingClass * const building = house->Buildings.Items[index];
		if (building->InLimbo || !building->HasPower || building->GetCurrentMission() == Mission::Selling
			|| building->QueuedMission == Mission::Selling) {
			continue;
		}
		host = building;
		break;
	}
	if (host == nullptr) {
		return false;
	}
	for (int index = 0; index < 3; ++index) {
		if (host->Upgrades[index] == wanted) {
			return true;
		}
	}
	return false;
}

// One entry met as HouseClass::AllPrerequisitesAvailable meets one: the
// building, or one of a generic code's rules' Build... list, among
// `buildings`.
bool Entry_Among(int prerequisite, DynamicVectorClass<BuildingTypeClass *> const & buildings, int count)
{
	RulesClass const & rules = *RulesClass::Instance;
	if (prerequisite < 0) {
		DynamicVectorClass<BuildingTypeClass *> const * list = nullptr;
		switch (prerequisite) {
		case -6:
			list = &rules.BuildRefinery;
			break;
		case -5:
			list = &rules.BuildTech;
			break;
		case -4:
			list = &rules.BuildRadar;
			break;
		case -3:
			list = &rules.BuildBarracks;
			break;
		case -2:
			list = &rules.BuildWeapons;
			break;
		case -1:
			list = &rules.BuildPower;
			break;
		default:
			return false;
		}
		for (int index = 0; index < list->Count; ++index) {
			for (int owned = 0; owned < count; ++owned) {
				if (buildings.Items[owned] == list->Items[index]) {
					return true;
				}
			}
		}
		return false;
	}
	if (prerequisite >= BuildingTypeClass::Array.Count) {
		return false;
	}
	BuildingTypeClass * const wanted = BuildingTypeClass::Array.Items[prerequisite];
	for (int owned = 0; owned < count; ++owned) {
		if (buildings.Items[owned] == wanted) {
			return true;
		}
	}
	return false;
}

} // namespace

void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini)
{
	Read_Plane_Type(type, ini);
	char const * const section = type->ID;
	char value[0x20];
	bool const alternate = ini->ReadString(section, "AlternatePrerequisite", "", value, sizeof(value)) != 0;
	bool const second = Beta2::In_Series() && ini->ReadString(section, "Prerequisite2", "", value, sizeof(value)) != 0;
	bool const negative = ini->ReadString(section, "NegativePrerequisite", "", value, sizeof(value)) != 0;
	bool const theater = ini->ReadString(section, "RequiresTheater", "", value, sizeof(value)) != 0;
	bool const stolen = ini->ReadString(section, "RequiresStolenTech", "", value, sizeof(value)) != 0;
	bool const isStolen = ini->ReadString(section, "IsStolenTech", "", value, sizeof(value)) != 0;
	if (!alternate && !second && !negative && !theater && !stolen && !isStolen) {
		return;
	}
	PrerequisiteKeys * const keys = Keys_Made(section);
	if (alternate) {
		TypeList<int> const defaults(keys->Alternate);
		TypeList<int> list;
		keys->Alternate = *INIClass::GetPrerequisites(&list, ini, section, "AlternatePrerequisite", defaults);
	}
	if (second) {
		TypeList<int> const defaults(keys->Second);
		TypeList<int> list;
		keys->Second = *INIClass::GetPrerequisites(&list, ini, section, "Prerequisite2", defaults);
	}
	if (negative) {
		TypeList<int> const defaults(keys->Negative);
		TypeList<int> list;
		keys->Negative = *INIClass::GetPrerequisites(&list, ini, section, "NegativePrerequisite", defaults);
	}
	if (theater) {
		ini->ReadString(section, "RequiresTheater", "", value, sizeof(value));
		keys->Theater = Theater::FindIndex(value);
	}
	if (stolen) {
		ini->ReadString(section, "RequiresStolenTech", "", value, sizeof(value));
		std::memset(keys->StolenTech, 0, sizeof(keys->StolenTech));
		std::strncpy(keys->StolenTech, value, sizeof(keys->StolenTech) - 1);
	}
	if (isStolen) {
		keys->IsStolenTech = ini->ReadBool(section, "IsStolenTech", keys->IsStolenTech);
	}
}

bool Theater_And_Stolen_Tech(HouseClass const * house, TechnoTypeClass const * type)
{
	PrerequisiteKeys const * const keys = Series_Keys(type);
	if (keys == nullptr) {
		return true;
	}
	if (keys->StolenTech[0] != '\0') {
		int const building = BuildingTypeClass::FindIndex(keys->StolenTech);
		Stolen const theft = {house, building};
		if (building == -1 || Thefts.FindItemIndex(theft) == -1) {
			return false;
		}
	}
	if (keys->Theater != -1 && (ScenarioClass::Instance == nullptr || ScenarioClass::Instance->Theater != keys->Theater)) {
		return false;
	}
	return true;
}

bool Negative_Prerequisite(HouseClass * house, TechnoTypeClass const * type)
{
	PrerequisiteKeys const * const keys = Series_Keys(type);
	if (keys == nullptr) {
		return false;
	}
	for (int index = 0; index < keys->Negative.Count; ++index) {
		if (Entry_Met(house, keys->Negative.Items[index])) {
			return true;
		}
	}
	return false;
}

namespace {

// Whether a given list has all its entries met (false: none given).
bool All_Met(HouseClass * house, TypeList<int> const & list)
{
	if (list.Count == 0) {
		return false;
	}
	for (int index = 0; index < list.Count; ++index) {
		if (!Entry_Met(house, list.Items[index])) {
			return false;
		}
	}
	return true;
}

bool All_Among(TypeList<int> const & list, DynamicVectorClass<BuildingTypeClass *> const & buildings, int count)
{
	if (list.Count == 0) {
		return false;
	}
	for (int index = 0; index < list.Count; ++index) {
		if (!Entry_Among(list.Items[index], buildings, count)) {
			return false;
		}
	}
	return true;
}

} // namespace

bool Alternate_Prerequisite(HouseClass * house, TechnoTypeClass const * type)
{
	PrerequisiteKeys const * const keys = Series_Keys(type);
	if (keys == nullptr) {
		return false;
	}
	// Beta 2: "OR have all buildings in Prerequisite2= list".
	return All_Met(house, keys->Alternate) || All_Met(house, keys->Second);
}

int Ai_Prerequisites(TechnoTypeClass const * type, DynamicVectorClass<BuildingTypeClass *> const & buildings, int count)
{
	PrerequisiteKeys const * const keys = Series_Keys(type);
	if (keys == nullptr) {
		return -1;
	}
	for (int index = 0; index < keys->Negative.Count; ++index) {
		if (Entry_Among(keys->Negative.Items[index], buildings, count)) {
			return 0;
		}
	}
	return All_Among(keys->Alternate, buildings, count) || All_Among(keys->Second, buildings, count) ? 1 : -1;
}

bool Steal_Tech(BuildingTypeClass const * type, HouseClass const * spy)
{
	PrerequisiteKeys const * const keys = Series_Keys(type);
	if (keys == nullptr || !keys->IsStolenTech || spy == nullptr) {
		return false;
	}
	Stolen const theft = {spy, type->ArrayIndex};
	if (Thefts.FindItemIndex(theft) == -1) {
		Thefts.AddItem(theft);
	}
	return true;
}

bool Has_Stolen_Tech(HouseClass const * house, int building)
{
	Stolen const theft = {house, building};
	return Thefts.FindItemIndex(theft) != -1;
}

void Forget_House(HouseClass const * house)
{
	for (int index = Thefts.Count - 1; index >= 0; --index) {
		if (Thefts.Items[index].House == house) {
			Thefts.RemoveItem(index);
		}
	}
}

void Reset_Prerequisites()
{
	for (int index = 0; index < Types.Count; ++index) {
		delete Types.Items[index];
	}
	Types.Clear();
	Thefts.Clear();
}

} // namespace Alpha8
} // namespace Library
