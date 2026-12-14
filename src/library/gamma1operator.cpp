#include "library/gamma1.h"

#include "foot/footclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "library/gamma2.h"
#include "text/stricmp.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <string>
#include <unordered_map>

// Not game functions: library Gamma 1's Operator= (an InfantryType or
// _ANY_ among the passengers before the techno works); gamma1.h.

namespace Library {
namespace Gamma1 {

namespace {

struct OperatorKeys
{
	bool Any = false;                     // _ANY_
	InfantryTypeClass * Type = nullptr;   // the InfantryType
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
	if (Game_stricmp(value, "_ANY_") == 0) {
		Operators[id] = OperatorKeys{true, nullptr};
		return;
	}
	int const index = InfantryTypeClass::FindIndex(value);
	if (index == -1) {
		Operators.erase(id); // none, or a name that makes no infantry type
		return;
	}
	Operators[id] = OperatorKeys{false, InfantryTypeClass::Array.Items[index]};
}

bool Operated(TechnoClass const * techno)
{
	OperatorKeys const * const keys = Keys_Of(techno);
	if (keys == nullptr) {
		return true;
	}
	for (ObjectClass const * passenger = techno->Passengers.FirstPassenger; passenger != nullptr;
		 passenger = passenger->NextObject) {
		if (passenger->WhatAmI() != AbstractType::Infantry) {
			continue;
		}
		if (keys->Any || static_cast<InfantryClass const *>(passenger)->Type == keys->Type) {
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
	return keys != nullptr && passenger != nullptr && passenger->WhatAmI() == AbstractType::Infantry
		&& (keys->Any || static_cast<InfantryClass const *>(passenger)->Type == keys->Type);
}

void Reset_Operators()
{
	Operators.clear();
}

} // namespace Gamma1
} // namespace Library
