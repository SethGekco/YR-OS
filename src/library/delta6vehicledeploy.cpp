// Library Delta 6 (Phobos 0.5): "Deployment Enhancement" (vehicles with
// passengers, harvesters); delta6.h.
//
// A vehicle with another deploy (DeployFire=, IsSimpleDeployer=,
// DeploysInto=) that is a transport lets its passengers out when deployed
// (gamemd: UnitClass::Mission_Unload asks Passengers= first). [VehicleType]
// Deploy.SkipPassengerUnload= (no) passes the unload over for the other
// deploy; Deploy.NoPassenger= (no) does once it carries nobody. A
// harvester or weeder with IsSimpleDeployer= or DeploysInto= now deploys
// as such (gamemd: a deploy order with no dock makes it idle), never while
// it unloads its load; Deploy.NoTiberium= (no) only when it carries none.
// (A DeployFire= harvester already fires in gamemd.)
//
// Modelled: the passengers' unload passed over, the transport's bridge
// tests in TechnoClass::CanDeploySlashUnload are too; one that would deploy
// into a building with passengers aboard does not (they would die with
// the vehicle), nor a harvester that may not, as the deploy cursor and the
// deploy command show.
//
// Phobos 0.6, "Units in Tank Bunker with deploy functions no longer
// perform them when unloaded from of Tank Bunker": a vehicle in a bunker
// told to unload (UnitClass::Mission_Unload) leaves it (EmptyBunker), and
// gamemd then goes on to the vehicle's own deploy: a harvester's unload, a
// simple deployer's deploy, a DeploysInto= vehicle's unpacking. From
// Delta 6 Bunker_Unload_Only ends it there, as for a vehicle with no deploy
// (MissionClass's Mission_Unload).

#include "library/delta6.h"

#include "ini/iniclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

struct Keys
{
	bool SkipPassengerUnload = false; // Deploy.SkipPassengerUnload=
	bool NoPassenger = false;         // Deploy.NoPassenger=
	bool NoTiberium = false;          // Deploy.NoTiberium=
};

std::unordered_map<UnitTypeClass const *, Keys> types;

Keys const * Keys_Of(UnitTypeClass const * type)
{
	auto const found = types.find(type);
	return found != types.end() ? &found->second : nullptr;
}

// Another deploy than the passengers' or the load's.
bool Other_Deploy(UnitTypeClass const * type)
{
	return type->DeployFire || type->IsSimpleDeployer || type->DeploysInto != nullptr;
}

} // namespace

void Read_Vehicle_Deploy_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::UnitType) {
		return;
	}
	char const * const section = type->ID;
	if (!ini->Exists(section, "Deploy.SkipPassengerUnload") && !ini->Exists(section, "Deploy.NoPassenger")
		&& !ini->Exists(section, "Deploy.NoTiberium")) {
		return;
	}
	Keys & keys = types[static_cast<UnitTypeClass const *>(type)];
	keys.SkipPassengerUnload = ini->ReadBool(section, "Deploy.SkipPassengerUnload", keys.SkipPassengerUnload);
	keys.NoPassenger = ini->ReadBool(section, "Deploy.NoPassenger", keys.NoPassenger);
	keys.NoTiberium = ini->ReadBool(section, "Deploy.NoTiberium", keys.NoTiberium);
}

bool Skips_Passengers(UnitClass const * unit)
{
	if (types.empty() || !In_Series() || unit == nullptr || unit->Type->Passengers <= 0 || !Other_Deploy(unit->Type)) {
		return false;
	}
	Keys const * const keys = Keys_Of(unit->Type);
	return keys != nullptr && (keys->SkipPassengerUnload || (keys->NoPassenger && unit->Passengers.NumPassengers == 0));
}

bool Harvester_Deploys(UnitClass const * unit)
{
	if (!In_Series() || unit == nullptr || !(unit->Type->Harvester || unit->Type->Weeder)
		|| !(unit->Type->IsSimpleDeployer || unit->Type->DeploysInto != nullptr) || unit->Unloading) {
		return false;
	}
	Keys const * const keys = Keys_Of(unit->Type);
	return !(keys != nullptr && keys->NoTiberium && unit->Tiberium.GetTotalAmount() > 0.0f);
}

bool Bunker_Unload_Only()
{
	return In_Series();
}

bool Vehicle_Deploy_Refused(UnitClass const * unit)
{
	if (!In_Series() || unit == nullptr) {
		return false;
	}
	if (unit->Type->DeploysInto != nullptr && unit->Passengers.NumPassengers > 0 && Skips_Passengers(unit)) {
		return true;
	}
	return (unit->Type->Harvester || unit->Type->Weeder)
		&& (unit->Type->IsSimpleDeployer || unit->Type->DeploysInto != nullptr) && !Harvester_Deploys(unit);
}

void Reset_Vehicle_Deploy()
{
	types.clear();
}

} // namespace Delta6
} // namespace Library
