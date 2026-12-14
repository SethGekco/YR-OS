// Not game functions: library Gamma 2 (Ares 0.2), carryalls:
// [AircraftType] Carryall.SizeLimit=, [UnitType] Carryall.Allowed=
// (docs/LIBRARIES.md, "Gamma 2"; see gamma2.h).
#include "library/gamma2.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "ini/iniclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <unordered_map>

namespace Library {
namespace Gamma2 {

namespace {

std::unordered_map<TechnoTypeClass const *, int> SizeLimit; // a carryall's, when given
std::unordered_map<TechnoTypeClass const *, bool> Allowed;  // a unit's, when given

} // namespace

void Read_Carryall_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	AbstractType const kind = type->WhatAmI();
	if (kind == AbstractType::AircraftType && ini->Exists(type->ID, "Carryall.SizeLimit")) {
		auto const found = SizeLimit.find(type);
		SizeLimit[type] = ini->ReadInteger(type->ID, "Carryall.SizeLimit", found != SizeLimit.end() ? found->second : -1);
	}
	if (kind == AbstractType::UnitType && ini->Exists(type->ID, "Carryall.Allowed")) {
		auto const found = Allowed.find(type);
		Allowed[type] = ini->ReadBool(type->ID, "Carryall.Allowed", found != Allowed.end() && found->second);
	}
}

bool May_Tote(TechnoClass const * carryall, ObjectClass const * object)
{
	if (!In_Series() || carryall == nullptr || object == nullptr || object->WhatAmI() != AbstractType::Unit) {
		return true;
	}
	UnitClass const * const unit = static_cast<UnitClass const *>(object);
	UnitTypeClass const * const type = unit->Type;
	if (type == nullptr) {
		return true;
	}
	if (unit->ParasiteEatingMe != nullptr) {
		return false;
	}
	if (carryall->WhatAmI() == AbstractType::Aircraft) {
		AircraftTypeClass const * const lifter = static_cast<AircraftClass const *>(carryall)->Type;
		auto const limit = SizeLimit.find(lifter);
		if (limit != SizeLimit.end() && limit->second >= 0 && static_cast<TechnoTypeClass const *>(type)->Size > limit->second) {
			return false;
		}
	}
	auto const allowed = Allowed.find(type);
	if (allowed != Allowed.end()) {
		return allowed->second;
	}
	return !type->Organic && !type->NonVehicle;
}

void Reset_Carryalls()
{
	SizeLimit.clear();
	Allowed.clear();
}

} // namespace Gamma2
} // namespace Library
