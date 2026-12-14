// Not game functions: library Gamma 2 (Ares 0.2), new keys of the
// weapons and the techno types: LaserThickness=, Chronoshift.Allow= and
// VoiceIFVRepair= (docs/LIBRARIES.md, "Gamma 2"; see gamma2.h).
#include "library/gamma2.h"

#include "audio/vocclass.h"
#include "ini/iniclass.h"
#include "laserdraw/laserdrawclass.h"
#include "rules/rulesclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <cctype>
#include <string>
#include <unordered_map>

namespace Library {
namespace Gamma2 {

namespace {

std::unordered_map<std::string, int> Thickness;    // LaserThickness= by the weapon's ID, upper case
std::unordered_map<std::string, bool> ChronoAllow; // Chronoshift.Allow= by the type's ID, upper case
std::unordered_map<std::string, bool> ChronoVehicle; // [BuildingType] Chronoshift.IsVehicle=, likewise
std::unordered_map<std::string, int> RepairVoice;  // VoiceIFVRepair= by the type's ID, upper case
std::unordered_map<std::string, double> CurtainModifier; // IronCurtain.Modifier= by the type's ID, upper case

std::string Upper(char const * text)
{
	std::string upper(text);
	for (char & c : upper) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return upper;
}

} // namespace

void Read_Weapon_Type(WeaponTypeClass const * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr) {
		return;
	}
	Read_Abductor_Keys(weapon, ini);
	if (!ini->Exists(weapon->ID, "LaserThickness")) {
		return;
	}
	int & thickness = Thickness[Upper(weapon->ID)];
	thickness = ini->ReadInteger(weapon->ID, "LaserThickness", thickness);
}

void Laser_Thickness(LaserDrawClass * laser, WeaponTypeClass const * weapon)
{
	if (!In_Series() || laser == nullptr || weapon == nullptr || !weapon->IsHouseColor) {
		return;
	}
	auto const found = Thickness.find(Upper(weapon->ID));
	if (found != Thickness.end() && found->second > 0) {
		laser->Thickness = found->second;
	}
}

void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini->Exists(type->ID, "Chronoshift.Allow")) {
		auto const found = ChronoAllow.find(Upper(type->ID));
		bool const before = found != ChronoAllow.end() ? found->second : true;
		ChronoAllow[Upper(type->ID)] = ini->ReadBool(type->ID, "Chronoshift.Allow", before);
	}
	if (type->WhatAmI() == AbstractType::BuildingType && ini->Exists(type->ID, "Chronoshift.IsVehicle")) {
		auto const found = ChronoVehicle.find(Upper(type->ID));
		bool const before = found != ChronoVehicle.end() && found->second;
		ChronoVehicle[Upper(type->ID)] = ini->ReadBool(type->ID, "Chronoshift.IsVehicle", before);
	}
	Read_Jammer(type, ini);
	Read_Emp(type, ini);
	Read_Art_Keys(type, ini);
	Read_Building_Keys(type, ini);
	Read_Thief_Keys(type, ini);
	Read_Prism_Keys(type, ini);
	Read_Experience_Keys(type, ini);
	Read_Factory_Keys(type, ini);
	Read_Carryall_Keys(type, ini);
	Read_Abduction_Keys(type, ini);
	Read_Reverse_Keys(type, ini);
	Read_Cameo_PCX(type);
	if (ini->Exists(type->ID, "IronCurtain.Modifier")) {
		auto const found = CurtainModifier.find(Upper(type->ID));
		double const before = found != CurtainModifier.end() ? found->second : 1.0;
		CurtainModifier[Upper(type->ID)] = ini->ReadDouble(type->ID, "IronCurtain.Modifier", before);
	}
	// As the rules read their voices: a name no sound has keeps the value.
	char name[0x80];
	if (ini->ReadString(type->ID, "VoiceIFVRepair", "", name, sizeof(name)) != 0) {
		int const index = VocClass::FindIndex(name);
		if (index != -1) {
			RepairVoice[Upper(type->ID)] = index;
		}
	}
}

bool Chrono_Allowed(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr) {
		return true;
	}
	auto const found = ChronoAllow.find(Upper(type->ID));
	return found == ChronoAllow.end() || found->second;
}

bool Chrono_Is_Vehicle(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr || ChronoVehicle.empty()) {
		return false;
	}
	auto const found = ChronoVehicle.find(Upper(type->ID));
	return found != ChronoVehicle.end() && found->second;
}

bool Repair_Voice(TechnoClass const * techno, WeaponTypeClass const * weapon, int * voice)
{
	if (!In_Series() || techno == nullptr || weapon == nullptr || weapon->Damage >= 0 || voice == nullptr) {
		return false;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	bool const named = techno->IsTypeNamed("FV");
	if (type == nullptr || (!type->Gunner && !named)) {
		return false;
	}
	auto const found = RepairVoice.find(Upper(type->ID));
	if (found != RepairVoice.end()) {
		*voice = found->second;
	} else {
		*voice = named ? RulesClass::Instance->VoiceIFVRepair : -1;
	}
	return true;
}

double Curtain_Modifier(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr || CurtainModifier.empty()) {
		return 1.0;
	}
	auto const found = CurtainModifier.find(Upper(type->ID));
	return found != CurtainModifier.end() ? found->second : 1.0;
}

void Reset_Types()
{
	Thickness.clear();
	ChronoAllow.clear();
	ChronoVehicle.clear();
	RepairVoice.clear();
	CurtainModifier.clear();
	Reset_Jammers();
	Reset_Emp();
}

} // namespace Gamma2
} // namespace Library
