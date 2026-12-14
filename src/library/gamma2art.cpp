#include "library/gamma2.h"

#include "animtype/animtypeclass.h"
#include "ini/iniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "theater/theater.h"
#include "types/technotypeclass.h"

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

} // namespace

void Read_Art_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "PassengerTurret")) {
		return;
	}
	std::string const id = Upper(type->ID);
	if (ini->ReadBool(type->ID, "PassengerTurret", PassengerTurrets.count(id) != 0)) {
		PassengerTurrets.insert(id);
	} else {
		PassengerTurrets.erase(id);
	}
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
}

} // namespace Gamma2
} // namespace Library
