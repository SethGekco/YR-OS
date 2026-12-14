#include "library/gamma2.h"

#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "ini/iniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "theater/theater.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cctype>
#include <set>
#include <string>
#include <unordered_map>

// Not game functions: library Gamma 2, Ares 0.2; gamma2.h.

namespace Library {
namespace Gamma2 {

namespace {

std::string Upper(char const * text)
{
	std::string result = text != nullptr ? text : "";
	for (char & c : result) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return result;
}

std::set<std::string> PassengerTurrets;                 // [TechnoType] PassengerTurret=yes
std::unordered_map<std::string, std::string> Palettes; // [Animation] CustomPalette=
std::unordered_map<std::string, UnitTypeClass *> WaterImages; // [VehicleType] WaterImage=

} // namespace

void Read_Art_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	std::string const id = Upper(type->ID);
	if (ini->Exists(type->ID, "PassengerTurret")) {
		if (ini->ReadBool(type->ID, "PassengerTurret", PassengerTurrets.count(id) != 0)) {
			PassengerTurrets.insert(id);
		} else {
			PassengerTurrets.erase(id);
		}
	}
	char name[0x40];
	if (type->WhatAmI() == AbstractType::UnitType && ini->Exists(type->ID, "WaterImage")) {
		ini->ReadString(type->ID, "WaterImage", "", name, sizeof(name));
		// "must be listed in [VehicleTypes]": a name no vehicle type has
		// is none.
		int const index = name[0] != '\0' ? UnitTypeClass::FindIndex(name) : -1;
		if (index != -1) {
			WaterImages[id] = UnitTypeClass::Array.Items[index];
		} else {
			WaterImages.erase(id);
		}
	}
}

UnitTypeClass * Water_Image(UnitClass const * unit)
{
	if (!In_Series() || unit == nullptr || unit->Type == nullptr || WaterImages.empty() || unit->OnBridge) {
		return nullptr;
	}
	auto const found = WaterImages.find(Upper(unit->Type->ID));
	if (found == WaterImages.end() || found->second->Voxel != unit->Type->Voxel) {
		return nullptr; // a voxel unit takes a voxel image, a shape one a shape
	}
	CellClass const * const cell = unit->GetCell();
	return cell != nullptr && cell->Land == LandType::Water ? found->second : nullptr;
}

void Passenger_Turret(TechnoClass * techno)
{
	if (!In_Series() || techno == nullptr || PassengerTurrets.empty()) {
		return;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (type == nullptr || !type->HasMultipleTurrets() || type->TurretCount <= 0
		|| PassengerTurrets.count(Upper(type->ID)) == 0) {
		return;
	}
	int turret = techno->Passengers.NumPassengers;
	if (turret >= type->TurretCount) {
		turret = type->TurretCount - 1;
	}
	if (turret < 0) {
		turret = 0;
	}
	techno->CurrentTurretNumber = turret;
}

void Read_Anim_Type(AnimTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char value[0x40];
	if (ini->ReadString(type->ID, "CustomPalette", "", value, sizeof(value)) == 0) {
		return; // a later read without the key keeps it
	}
	std::string file = value;
	while (!file.empty() && (file.back() == ' ' || file.back() == '\t')) {
		file.pop_back();
	}
	std::size_t start = 0;
	while (start < file.size() && (file[start] == ' ' || file[start] == '\t')) {
		++start;
	}
	Palettes[Upper(type->ID)] = file.substr(start);
}

ConvertClass * Custom_Palette(char const * id)
{
	if (!In_Series() || id == nullptr || Palettes.empty()) {
		return nullptr;
	}
	auto const found = Palettes.find(Upper(id));
	if (found == Palettes.end() || found->second.empty()) {
		return nullptr;
	}
	std::string file = found->second;
	// ~~~: the theater's three letters.
	std::size_t const marks = file.find("~~~");
	if (marks != std::string::npos) {
		int const theater = ScenarioClass::Instance != nullptr ? ScenarioClass::Instance->Theater : -1;
		if (theater < 0 || theater >= 6) {
			return nullptr;
		}
		file.replace(marks, 3, Theater::Array[theater].Extension);
	}
	return Gamma1::File_Palette(file.c_str());
}

void Reset_Art()
{
	PassengerTurrets.clear();
	Palettes.clear();
	WaterImages.clear();
}

} // namespace Gamma2
} // namespace Library
