#include "library/beta3.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "side/sideclass.h"

#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

// Not game functions: library Beta 3's side sections
// (NPatch_Docs_Adding_a_new_Side.htm); beta3.h.

namespace Library {
namespace Beta3 {

namespace {

// A side section's keys, by the side's name.
struct SideKeys
{
	std::string Side;
	bool HasDivisor = false;
	int Divisor = 0;
	std::string Crew;
	std::string Disguise;
	bool HasCounts = false;
	std::vector<int> Counts;
	bool HasDefenses = false;
	std::vector<std::string> Defenses;
	bool HasDrop = false;
	std::vector<std::string> DropInf;
	std::vector<int> DropNum;
};
std::vector<SideKeys> Sides;

SideKeys * Keys_Of(int side)
{
	if (!In_Series() || side < 0 || side >= MaxSides || side >= SideClass::Array.Count) {
		return nullptr;
	}
	char const * const name = SideClass::Array.Items[side]->ID;
	for (SideKeys & keys : Sides) {
		if (keys.Side == name) {
			return &keys;
		}
	}
	return nullptr;
}

SideKeys & Made(char const * side)
{
	for (SideKeys & keys : Sides) {
		if (keys.Side == side) {
			return keys;
		}
	}
	Sides.emplace_back();
	Sides.back().Side = side;
	return Sides.back();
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

InfantryTypeClass * Infantry(std::string const & name)
{
	if (name.empty()) {
		return nullptr;
	}
	int const index = InfantryTypeClass::FindIndex(name.c_str());
	return index != -1 ? InfantryTypeClass::Array.Items[index] : nullptr;
}

} // namespace

void Read_General(CCINIClass * ini)
{
	char value[0x200];
	for (int side = 0; side < SideClass::Array.Count && side < MaxSides; ++side) {
		char const * const section = SideClass::Array.Items[side]->ID;
		if (ini->GetSection(section) == nullptr) {
			continue;
		}
		if (ini->ReadString(section, "SurvivorDivisor", "", value, sizeof(value)) != 0) {
			SideKeys & keys = Made(section);
			keys.HasDivisor = true;
			keys.Divisor = ini->ReadInteger(section, "SurvivorDivisor", 0);
		}
		if (ini->ReadString(section, "Crew", "", value, 0x20) != 0) {
			Made(section).Crew = Trimmed(value);
		}
		if (ini->ReadString(section, "Disguise", "", value, 0x20) != 0) {
			Made(section).Disguise = Trimmed(value);
		}
		if (ini->ReadString(section, "BaseDefenseCounts", "", value, sizeof(value)) != 0) {
			SideKeys & keys = Made(section);
			keys.HasCounts = true;
			keys.Counts = Numbers(value);
		}
		if (ini->ReadString(section, "BaseDefenses", "", value, sizeof(value)) != 0) {
			SideKeys & keys = Made(section);
			keys.HasDefenses = true;
			keys.Defenses = Names(value);
		}
		if (ini->ReadString(section, "ParaDropInf", "", value, sizeof(value)) != 0) {
			SideKeys & keys = Made(section);
			keys.HasDrop = true;
			keys.DropInf = Names(value);
		}
		if (ini->ReadString(section, "ParaDropNum", "", value, sizeof(value)) != 0) {
			SideKeys & keys = Made(section);
			keys.HasDrop = true;
			keys.DropNum = Numbers(value);
		}
	}
}

InfantryTypeClass * Crew(int side)
{
	SideKeys const * const keys = Keys_Of(side);
	return keys != nullptr ? Infantry(keys->Crew) : nullptr;
}

InfantryTypeClass * Disguise(int side)
{
	SideKeys const * const keys = Keys_Of(side);
	return keys != nullptr ? Infantry(keys->Disguise) : nullptr;
}

int Survivors(BuildingClass const * building)
{
	if (building == nullptr || building->Owner == nullptr) {
		return -1;
	}
	SideKeys const * const keys = Keys_Of(building->Owner->SideIndex);
	if (keys == nullptr || !keys->HasDivisor) {
		return -1;
	}
	int divisor = keys->Divisor;
	if (divisor == 0) {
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

bool Counts_Answer(int side)
{
	SideKeys const * const keys = Keys_Of(side);
	return keys != nullptr && keys->HasCounts;
}

int Base_Defense_Count(int side, int difficulty)
{
	SideKeys const * const keys = Keys_Of(side);
	if (keys == nullptr || difficulty < 0 || difficulty >= static_cast<int>(keys->Counts.size())) {
		return 0;
	}
	return keys->Counts[difficulty];
}

int Base_Defenses(int side)
{
	SideKeys const * const keys = Keys_Of(side);
	return keys != nullptr && keys->HasDefenses ? static_cast<int>(keys->Defenses.size()) : -1;
}

BuildingTypeClass * Base_Defense(int side, int index)
{
	SideKeys const * const keys = Keys_Of(side);
	if (keys == nullptr || index < 0 || index >= static_cast<int>(keys->Defenses.size())) {
		return nullptr;
	}
	int const found = BuildingTypeClass::FindIndex(keys->Defenses[index].c_str());
	return found != -1 ? BuildingTypeClass::Array.Items[found] : nullptr;
}

bool Para_Drop(int side, DynamicVectorClass<InfantryTypeClass *> & kinds, DynamicVectorClass<int> & numbers)
{
	SideKeys const * const keys = Keys_Of(side);
	if (keys == nullptr || !keys->HasDrop) {
		return false;
	}
	if (keys->DropInf.size() != keys->DropNum.size()) {
		return true;
	}
	for (std::size_t index = 0; index < keys->DropInf.size(); ++index) {
		if (InfantryTypeClass * const kind = Infantry(keys->DropInf[index])) {
			kinds.AddItem(kind);
			numbers.AddItem(keys->DropNum[index]);
		}
	}
	return true;
}

void Reset_Sides()
{
	Sides.clear();
}

} // namespace Beta3
} // namespace Library
