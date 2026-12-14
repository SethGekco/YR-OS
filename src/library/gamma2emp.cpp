#include "library/gamma2.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "factory/factoryclass.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/gamma1.h"
#include "library/gamma11.h"
#include "library/library.h"
#include "runtime/fpu.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <cctype>
#include <cstdlib>
#include <string>
#include <unordered_map>

// Library Gamma 2 (Ares 0.2): the EMP's changes over Gamma 1's (Restored
// Tiberian Sun logic, "EMP"; the "Destroy units by EMP" page).

namespace Library {
namespace Gamma2 {

namespace {

struct EmpKeys
{
	double Modifier = 1.0; // EMP.Modifier=
	int Threshold = -1;    // EMP.Threshold= (inair)
};
std::unordered_map<std::string, EmpKeys> Emps; // by the type's ID, upper case

std::string Upper(char const * text)
{
	std::string upper(text);
	for (char & c : upper) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return upper;
}

EmpKeys const * Emp_Of(TechnoTypeClass const * type)
{
	if (Emps.empty() || !In_Series() || type == nullptr) {
		return nullptr;
	}
	auto const found = Emps.find(Upper(type->ID));
	return found != Emps.end() ? &found->second : nullptr;
}

bool Same_Word(char const * value, char const * word)
{
	for (; *value != '\0' && *word != '\0'; ++value, ++word) {
		if (std::toupper(static_cast<unsigned char>(*value)) != std::toupper(static_cast<unsigned char>(*word))) {
			return false;
		}
	}
	return *value == '\0' && *word == '\0';
}

} // namespace

void Read_Emp(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	bool const modifier = ini->Exists(type->ID, "EMP.Modifier");
	bool const threshold = ini->Exists(type->ID, "EMP.Threshold");
	if (!modifier && !threshold) {
		return;
	}
	EmpKeys & keys = Emps[Upper(type->ID)];
	if (modifier) {
		keys.Modifier = ini->ReadDouble(type->ID, "EMP.Modifier", keys.Modifier);
	}
	char value[0x20];
	if (threshold && ini->ReadString(type->ID, "EMP.Threshold", "", value, sizeof(value)) > 0) {
		if (Same_Word(value, "inair")) {
			keys.Threshold = -1;
		} else if (Same_Word(value, "yes") || Same_Word(value, "true")) {
			keys.Threshold = 1;
		} else if (Same_Word(value, "no") || Same_Word(value, "false")) {
			keys.Threshold = 0;
		} else {
			char * end = nullptr;
			long const frames = std::strtol(value, &end, 10);
			if (end != value) {
				keys.Threshold = static_cast<int>(frames);
			} else {
				Strict_Error(type->ID, "EMP.Threshold", value);
			}
		}
	}
}

double Emp_Modifier(TechnoTypeClass const * type)
{
	EmpKeys const * const keys = Emp_Of(type);
	return keys != nullptr ? keys->Modifier : 1.0;
}

int Emp_Threshold(TechnoTypeClass const * type)
{
	if (!In_Series()) {
		return 0;
	}
	EmpKeys const * const keys = Emp_Of(type);
	return keys != nullptr ? keys->Threshold : -1;
}

int Emp_Duration(TechnoClass const * techno, int duration)
{
	if (!In_Series() || techno == nullptr || duration <= 0) {
		return duration;
	}
	return FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(duration), Emp_Modifier(techno->GetTechnoType())));
}

bool Emp_Destroys(TechnoClass const * techno, int frames)
{
	if (!In_Series() || techno == nullptr || frames <= 0) {
		return false;
	}
	int const threshold = Emp_Threshold(techno->GetTechnoType());
	if (threshold > 0) {
		return frames > threshold;
	}
	if (threshold < 0) {
		// A parachuting object is not in the air.
		bool const flying = techno->IsInAir() && !techno->HasParachute && techno->Parachute == nullptr
			&& !Gamma11::Magnet_Held(techno); // Gamma 11 (2.0): nor a magnetron's
		return flying && frames > -threshold;
	}
	return false;
}

void Emp_Destroy(TechnoClass * techno, WarheadTypeClass * warhead, TechnoClass * firer)
{
	if (techno == nullptr || !techno->IsAlive) {
		return;
	}
	if (techno->IsInAir() && techno->Crash(firer)) {
		return;
	}
	int damage = techno->Health;
	techno->ReceiveDamage(&damage, 0, warhead, firer, true, false, firer != nullptr ? firer->Owner : nullptr);
}

bool Emp_Unpowered(BuildingClass const * building)
{
	return In_Series() && building != nullptr && static_cast<int>(building->EMPLockRemaining) > 0;
}

void Emp_Changed(TechnoClass * techno)
{
	if (In_Series() && techno != nullptr && techno->WhatAmI() == AbstractType::Building && techno->Owner != nullptr) {
		techno->Owner->RecheckPower = true;
	}
}

bool Factory_Stopped(FactoryClass const * factory)
{
	if (!In_Series() || factory == nullptr || factory->Owner == nullptr || factory->Object == nullptr) {
		return false;
	}
	TechnoTypeClass const * const type = factory->Object->GetTechnoType();
	if (type == nullptr) {
		return false;
	}
	AbstractType const kind = type->WhatAmI();
	bool const naval = kind == AbstractType::UnitType && type->Naval;
	HouseClass const * const house = factory->Owner;
	bool any = false;
	for (int i = 0; i < house->Buildings.Count; ++i) {
		BuildingClass const * const building = house->Buildings.Items[i];
		if (building == nullptr || building->InLimbo || building->Type == nullptr || building->Type->Factory != kind) {
			continue;
		}
		if (kind == AbstractType::UnitType && building->Type->Naval != naval) {
			continue;
		}
		if (static_cast<int>(building->EMPLockRemaining) <= 0) {
			return false; // one at work
		}
		any = true;
	}
	return any;
}

void Reset_Emp()
{
	Emps.clear();
}

} // namespace Gamma2
} // namespace Library
