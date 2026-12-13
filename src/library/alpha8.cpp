#include "library/alpha8.h"

#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/beta1.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"
#include "side/sideclass.h"

#include <cstring>

// Not game functions: library Alpha 8's side sections and the AI's power
// plants (RockPatch_Docs_Using_the_new_AI_PS.htm; alpha8.h).

namespace Library {
namespace Alpha8 {

namespace {

// A side's PowerPlant= and Hunter=, by the side's name.
struct SideKeys
{
	char Side[0x20];
	char PowerPlant[0x20];
	char Hunter[0x20];

	bool operator==(SideKeys const & other) const
	{
		return std::strcmp(Side, other.Side) == 0;
	}
	bool operator!=(SideKeys const & other) const
	{
		return !(*this == other);
	}
};
DynamicVectorClass<SideKeys> Sides;

// A side's PowerPlants= entry: the side's name and a building's.
struct PlantEntry
{
	char Side[0x20];
	char Plant[0x20];

	bool operator==(PlantEntry const & other) const
	{
		return std::strcmp(Side, other.Side) == 0 && std::strcmp(Plant, other.Plant) == 0;
	}
	bool operator!=(PlantEntry const & other) const
	{
		return !(*this == other);
	}
};
DynamicVectorClass<PlantEntry> Plants;

int Side_Index(char const * side)
{
	for (int index = 0; index < Sides.Count; ++index) {
		if (std::strcmp(Sides.Items[index].Side, side) == 0) {
			return index;
		}
	}
	return -1;
}

SideKeys & Keys_Of(char const * side)
{
	int index = Side_Index(side);
	if (index == -1) {
		SideKeys keys;
		std::memset(&keys, 0, sizeof(keys));
		std::strncpy(keys.Side, side, sizeof(keys.Side) - 1);
		Sides.AddItem(keys);
		index = Sides.Count - 1;
	}
	return Sides.Items[index];
}

BuildingTypeClass * Building(char const * name)
{
	if (name == nullptr || name[0] == '\0') {
		return nullptr;
	}
	int const index = BuildingTypeClass::FindIndex(name);
	return index != -1 ? BuildingTypeClass::Array.Items[index] : nullptr;
}

char * Trim(char * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	int end = static_cast<int>(std::strlen(text)) - 1;
	while (end >= 0 && (text[end] == ' ' || text[end] == '\t')) {
		text[end--] = '\0';
	}
	return text;
}

} // namespace

bool In_Series()
{
	return Alpha_Series() >= 8;
}

void Read_General(CCINIClass * ini)
{
	Read_Maximums(ini);
	Read_Armor_Types(ini);
	Read_Hunter_Seeker_Buildings(ini);
	char value[0x200];
	for (int side = 0; side < SideClass::Array.Count; ++side) {
		char const * const section = SideClass::Array.Items[side]->ID;
		if (ini->GetSection(section) == nullptr) {
			continue;
		}
		if (ini->ReadString(section, "PowerPlant", "", value, 0x20) != 0) {
			SideKeys & keys = Keys_Of(section);
			std::strncpy(keys.PowerPlant, Trim(value), sizeof(keys.PowerPlant) - 1);
		}
		if (ini->ReadString(section, "Hunter", "", value, 0x20) != 0) {
			SideKeys & keys = Keys_Of(section);
			std::strncpy(keys.Hunter, Trim(value), sizeof(keys.Hunter) - 1);
		}
		if (ini->ReadString(section, "PowerPlants", "", value, sizeof(value)) != 0) {
			for (int index = Plants.Count - 1; index >= 0; --index) {
				if (std::strcmp(Plants.Items[index].Side, section) == 0) {
					Plants.RemoveItem(index);
				}
			}
			char * token = std::strtok(value, ",");
			while (token != nullptr) {
				char * const name = Trim(token);
				if (name[0] != '\0') {
					PlantEntry entry;
					std::memset(&entry, 0, sizeof(entry));
					std::strncpy(entry.Side, section, sizeof(entry.Side) - 1);
					std::strncpy(entry.Plant, name, sizeof(entry.Plant) - 1);
					Plants.AddItem(entry);
				}
				token = std::strtok(nullptr, ",");
			}
		}
	}
}

BuildingTypeClass * Ai_Power_Plant(HouseClass * house, BuildingTypeClass * plant)
{
	if (!In_Series() || house == nullptr) {
		return plant;
	}
	int const side = house->SideIndex;
	BuildingTypeClass * fallback = plant;
	if (side >= 3 && RulesClass::Instance != nullptr) {
		fallback = RulesClass::Instance->ThirdPowerPlant;
	}
	if (side == 1 && Beta1::In_Series() && RulesClass::Instance != nullptr) {
		// NPatch 1.00 (Using_the_new_AI_PS.htm): the second side's default
		// is NodRegularPower; gamemd's NodAdvancedPower test is gone.
		fallback = RulesClass::Instance->NodRegularPower;
	}
	if (side < 0 || side >= SideClass::Array.Count) {
		return fallback;
	}
	char const * const name = SideClass::Array.Items[side]->ID;
	int const keys = Side_Index(name);
	if (keys != -1) {
		BuildingTypeClass * const own = Building(Sides.Items[keys].PowerPlant);
		if (own != nullptr) {
			fallback = own;
		}
	}
	// The ones the house can build, then one of them by chance.
	DynamicVectorClass<BuildingTypeClass *> buildable;
	for (int index = 0; index < Plants.Count; ++index) {
		if (std::strcmp(Plants.Items[index].Side, name) != 0) {
			continue;
		}
		BuildingTypeClass * const type = Building(Plants.Items[index].Plant);
		if (type != nullptr
				&& house->CanBuild(type, false, false) == CanBuildResult::Buildable) {
			buildable.AddItem(type);
		}
	}
	if (buildable.Count == 0 || ScenarioClass::Instance == nullptr) {
		return fallback;
	}
	int const pick = ScenarioClass::Instance->Random.RandomRanged(0, buildable.Count - 1);
	return buildable.Items[pick];
}

char const * Hunter_Name(int side)
{
	if (!In_Series() || side < 0 || side >= SideClass::Array.Count) {
		return "";
	}
	int const keys = Side_Index(SideClass::Array.Items[side]->ID);
	return keys != -1 ? Sides.Items[keys].Hunter : "";
}

void Reset()
{
	Sides.Clear();
	Plants.Clear();
	Reset_UI();
	Reset_Armors();
	Reset_Prerequisites();
	Reset_Supers();
	Reset_Misc();
}

} // namespace Alpha8
} // namespace Library
