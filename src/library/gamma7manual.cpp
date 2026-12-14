// Library Gamma 7 (Ares 0.A and 0.B): manual control (new/manual:
// NoManualFire, NoManualUnload, NoManualEnter, NoSelfGuardArea) and
// mass selection (new/buildings/massselect: MassSelectable); gamma7.h.

#include "library/gamma7.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ini/iniclass.h"
#include "library/gamma11.h"
#include "object/objectclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <unordered_map>

namespace Library {
namespace Gamma7 {

namespace {

struct ManualKeys
{
	bool NoFire = false;      // NoManualFire=
	bool NoUnload = false;    // NoManualUnload= (vehicles)
	bool NoEnter = false;     // NoManualEnter=
	bool NoSelfGuard = false; // NoSelfGuardArea= (infantry)
	int Mass = -1;            // MassSelectable= (buildings): -1 not given
};

std::unordered_map<TechnoTypeClass const *, ManualKeys> Manual;

ManualKeys const * Keys_Of(ObjectClass const * object)
{
	if (Manual.empty() || !In_Series() || object == nullptr
		|| (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return nullptr;
	}
	auto const found = Manual.find(static_cast<TechnoClass const *>(object)->GetTechnoType());
	return found != Manual.end() ? &found->second : nullptr;
}

// The action a player gets for `action`: NoManualFire hides attacking,
// NoManualUnload the transport's own unload, NoManualEnter entering the
// object.
int Filter(ObjectClass const * doer, ObjectClass const * object, int action)
{
	ManualKeys const * const mine = Keys_Of(doer);
	if (mine != nullptr && mine->NoFire && (action == 5 || action == 52 || action == 53)) {
		return 0; // Attack, AreaAttack, IvanBomb: nothing
	}
	if (mine != nullptr && mine->NoUnload && object == doer && (action == 4 || action == 30)
		&& doer->WhatAmI() == AbstractType::Unit) {
		UnitTypeClass const * const type = static_cast<UnitClass const *>(doer)->Type;
		if (type->Passengers > 0 && type->DeploysInto == nullptr && !type->IsSimpleDeployer) {
			return 7; // Self_Deploy, NoDeploy: Select
		}
	}
	// Gamma 11 (Ares 2.0): a transport aircraft's too.
	if (mine != nullptr && mine->NoUnload && object == doer && (action == 4 || action == 30)
		&& doer->WhatAmI() == AbstractType::Aircraft && static_cast<AircraftClass const *>(doer)->Type->Passengers > 0) {
		return 7;
	}
	if (action == 3 || action == 31) {
		ManualKeys const * const theirs = Keys_Of(object);
		if (theirs != nullptr && theirs->NoEnter) {
			return 7; // Enter, NoEnter: Select, as over no transport
		}
	}
	return action;
}

} // namespace

void Read_Manual_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	ManualKeys keys;
	auto const found = Manual.find(type);
	bool const had = found != Manual.end();
	if (had) {
		keys = found->second;
	}
	keys.NoFire = ini->ReadBool(section, "NoManualFire", keys.NoFire);
	keys.NoEnter = ini->ReadBool(section, "NoManualEnter", keys.NoEnter);
	AbstractType const kind = type->WhatAmI();
	// Gamma 11 (Ares 2.0): aircraft too.
	if (kind == AbstractType::UnitType || (Gamma11::In_Series() && kind == AbstractType::AircraftType)) {
		keys.NoUnload = ini->ReadBool(section, "NoManualUnload", keys.NoUnload);
	}
	if (kind == AbstractType::InfantryType) {
		keys.NoSelfGuard = ini->ReadBool(section, "NoSelfGuardArea", keys.NoSelfGuard);
	}
	if (kind == AbstractType::BuildingType && ini->Exists(section, "MassSelectable")) {
		keys.Mass = ini->ReadBool(section, "MassSelectable", keys.Mass == 1) ? 1 : 0;
	}
	if (had || keys.NoFire || keys.NoEnter || keys.NoUnload || keys.NoSelfGuard || keys.Mass != -1) {
		Manual[type] = keys;
	}
}

int Manual_Object_Action(ObjectClass * doer, ObjectClass * object)
{
	return Filter(doer, object, doer->MouseOverObject(object, false));
}

int Manual_Cell_Action(ObjectClass * doer, CellStruct const * cell, bool checkFog)
{
	return Filter(doer, nullptr, doer->MouseOverCell(cell, checkFog, false));
}

bool No_Self_Guard_Area(ObjectClass const * soldier)
{
	ManualKeys const * const keys = Keys_Of(soldier);
	return keys != nullptr && keys->NoSelfGuard;
}

bool Mass_Selectable(BuildingTypeClass const * type, bool fallback)
{
	if (Manual.empty() || !In_Series() || type == nullptr) {
		return fallback;
	}
	auto const found = Manual.find(type);
	return found != Manual.end() && found->second.Mass != -1 ? found->second.Mass == 1 : fallback;
}

void Reset_Manual()
{
	Manual.clear();
}

} // namespace Gamma7
} // namespace Library
