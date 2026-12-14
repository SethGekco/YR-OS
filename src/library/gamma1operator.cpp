#include "library/gamma1.h"

#include "foot/footclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "text/stricmp.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <string>
#include <unordered_map>
#include <vector>

// Not game functions: library Gamma 1's Operator= (an InfantryType or
// _ANY_ among the passengers before the techno works); gamma1.h.

namespace Library {
namespace Gamma1 {

namespace {

struct OperatorKeys
{
	bool Any = false;                     // _ANY_
	InfantryTypeClass * Type = nullptr;   // the InfantryType
	bool List = false;                    // Gamma 12: Types (and _ANY_ any passenger)
	std::vector<ObjectTypeClass const *> Types; // Gamma 12: InfantryTypes and VehicleTypes
};
std::unordered_map<std::string, OperatorKeys> Operators; // by the type's ID, upper case; only types with one

std::string Upper(char const * text)
{
	std::string out = text != nullptr ? text : "";
	for (char & c : out) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return out;
}

OperatorKeys const * Keys_Of(TechnoClass const * techno)
{
	if (Operators.empty() || !In_Series() || techno == nullptr) {
		return nullptr;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (type == nullptr) {
		return nullptr;
	}
	auto const found = Operators.find(Upper(type->ID));
	return found != Operators.end() ? &found->second : nullptr;
}

// Whether `passenger` is one of the operators `keys` ask for: a soldier of
// the type (any soldier for _ANY_); Gamma 12's list: a passenger of a
// type listed (any passenger for _ANY_).
bool Matches(OperatorKeys const & keys, ObjectClass const * passenger)
{
	if (keys.List) {
		if (keys.Any) {
			return true;
		}
		ObjectTypeClass const * const type = passenger->GetType();
		for (ObjectTypeClass const * const wanted : keys.Types) {
			if (wanted == type) {
				return true;
			}
		}
		return false;
	}
	if (passenger->WhatAmI() != AbstractType::Infantry) {
		return false;
	}
	return keys.Any || static_cast<InfantryClass const *>(passenger)->Type == keys.Type;
}

// The comma-separated names of a list, trimmed, empty ones left out.
std::vector<std::string> Split(char const * list)
{
	std::vector<std::string> names;
	std::string name;
	for (char const * c = list;; ++c) {
		if (*c == ',' || *c == '\0') {
			std::size_t const start = name.find_first_not_of(" \t");
			if (start != std::string::npos) {
				std::size_t const end = name.find_last_not_of(" \t");
				names.push_back(name.substr(start, end - start + 1));
			}
			name.clear();
			if (*c == '\0') {
				break;
			}
		} else {
			name += *c;
		}
	}
	return names;
}

} // namespace

void Read_Operator(TechnoTypeClass const * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr) {
		return;
	}
	char value[0x20];
	if (ini->ReadString(type->ID, "Operator", "", value, sizeof value) == 0) {
		return;
	}
	std::string const id = Upper(type->ID);
	if (Gamma12::In_Series()) {
		// Gamma 12 (Ares 3.0): a list of InfantryTypes and VehicleTypes (an
		// unknown name left out), _ANY_ any passenger; none, or no name
		// known: no operator.
		char list[0x200];
		ini->ReadString(type->ID, "Operator", "", list, sizeof list);
		OperatorKeys keys;
		keys.List = true;
		for (std::string const & name : Split(list)) {
			if (Game_stricmp(name.c_str(), "_ANY_") == 0) {
				keys.Any = true;
				continue;
			}
			int const infantry = InfantryTypeClass::FindIndex(name.c_str());
			if (infantry != -1) {
				keys.Types.push_back(InfantryTypeClass::Array.Items[infantry]);
				continue;
			}
			int const unit = UnitTypeClass::FindIndex(name.c_str());
			if (unit != -1) {
				keys.Types.push_back(UnitTypeClass::Array.Items[unit]);
			}
		}
		if (!keys.Any && keys.Types.empty()) {
			Operators.erase(id);
		} else {
			Operators[id] = keys;
		}
		return;
	}
	if (Game_stricmp(value, "_ANY_") == 0) {
		Operators[id] = OperatorKeys{true, nullptr, false, {}};
		return;
	}
	int const index = InfantryTypeClass::FindIndex(value);
	if (index == -1) {
		Operators.erase(id); // none, or a name that makes no infantry type
		return;
	}
	Operators[id] = OperatorKeys{false, InfantryTypeClass::Array.Items[index], false, {}};
}

bool Operated(TechnoClass const * techno)
{
	OperatorKeys const * const keys = Keys_Of(techno);
	if (keys == nullptr) {
		return true;
	}
	for (ObjectClass const * passenger = techno->Passengers.FirstPassenger; passenger != nullptr;
		 passenger = passenger->NextObject) {
		if (Matches(*keys, passenger)) {
			return true;
		}
	}
	return false;
}

void Operate(UnitClass * unit)
{
	if (unit == nullptr || Keys_Of(unit) == nullptr || unit->InLimbo) {
		return;
	}
	if (!Operated(unit)) {
		if (!unit->Deactivated) {
			unit->Deactivate();
		}
		return;
	}
	// Back on, unless a robot tank's control centre is down as well.
	// Gamma 2: nor PoweredBy= (Gamma2::Powered), nor a neutralised one.
	if (unit->Deactivated && !(unit->Type->PoweredUnit && !unit->Owner->GainedPoweredCenter(unit->Type))
		&& Gamma2::Powered(unit) && !Gamma2::Neutralised(unit)) {
		unit->Reactivate();
	}
}

bool Needs_Operator(TechnoClass const * techno)
{
	return Keys_Of(techno) != nullptr;
}

bool Is_Operator(TechnoClass const * techno, ObjectClass const * passenger)
{
	OperatorKeys const * const keys = Keys_Of(techno);
	return keys != nullptr && passenger != nullptr && Matches(*keys, passenger);
}

void Reset_Operators()
{
	Operators.clear();
}

} // namespace Gamma1
} // namespace Library
