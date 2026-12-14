// Library Gamma 12 (Ares 3.0): Chronosphere.KillCargo= (new/superweapons/
// types/chronosphere), Deliver.BaseNormal= (types/unitdelivery) and the
// Hunter Seeker harvesters (types/hunterseeker); gamma12.h.

#include "library/gamma12.h"

#include "building/buildingclass.h"
#include "ini/iniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cctype>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace Library {
namespace Gamma12 {

namespace {

std::unordered_set<SuperWeaponTypeClass const *> KillsCargo; // Chronosphere.KillCargo=yes
std::unordered_set<std::string> Unbasing;                    // upper-case IDs: Deliver.BaseNormal=no
bool DeliveringUnbased = false;                              // such a delivery under way
std::unordered_set<ObjectClass const *> Unbased;             // the buildings it placed

std::string Upper(char const * text)
{
	std::string out = text != nullptr ? text : "";
	for (char & c : out) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return out;
}

} // namespace

void Read_Kind_Keys(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (ini->Exists(section, "Chronosphere.KillCargo")) {
		if (ini->ReadBool(section, "Chronosphere.KillCargo", false)) {
			KillsCargo.insert(type);
		} else {
			KillsCargo.erase(type);
		}
	}
	if (ini->Exists(section, "Deliver.BaseNormal")) {
		if (ini->ReadBool(section, "Deliver.BaseNormal", true)) {
			Unbasing.erase(Upper(section));
		} else {
			Unbasing.insert(Upper(section));
		}
	}
}

void Kill_Cargo(SuperClass const * warp, TechnoClass * techno)
{
	if (!In_Series() || KillsCargo.empty() || warp == nullptr || techno == nullptr) {
		return;
	}
	if (KillsCargo.count(Gamma2::Warp_Sphere(warp)) == 0) {
		return;
	}
	// Nobody is credited (the trip, not a soldier, kills them).
	techno->KillPassengers(nullptr);
	if (techno->WhatAmI() == AbstractType::Building) {
		BuildingClass * const building = static_cast<BuildingClass *>(techno);
		if (building->Occupants.Count > 0) {
			building->KillOccupants(nullptr);
		}
	}
}

void Delivery_Begins(char const * weapon)
{
	DeliveringUnbased = In_Series() && !Unbasing.empty() && Unbasing.count(Upper(weapon)) != 0;
}

void Delivery_Ends()
{
	DeliveringUnbased = false;
}

void Delivered(ObjectClass const * building)
{
	if (DeliveringUnbased && building != nullptr) {
		Unbased.insert(building);
	}
}

bool Base_Normal(ObjectClass const * building)
{
	return Unbased.empty() || Unbased.count(building) == 0;
}

void Forget_Delivered(ObjectClass const * object)
{
	if (!Unbased.empty()) {
		Unbased.erase(object);
	}
}

bool Hunter_Harvests(UnitTypeClass const * type)
{
	return In_Series() && type != nullptr && type->Harvester;
}

bool Release_Harvester(UnitClass * unit)
{
	if (unit == nullptr || !Hunter_Harvests(unit->Type)) {
		return false;
	}
	unit->QueueMission(Mission::Harvest, false);
	unit->NextMission();
	return true;
}

void Reset_Kinds()
{
	KillsCargo.clear();
	Unbasing.clear();
	Unbased.clear();
	DeliveringUnbased = false;
}

} // namespace Gamma12
} // namespace Library
