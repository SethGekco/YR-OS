// Library Delta 2 (Phobos 0.2 to 0.2.2.2): vanilla fixes; delta2.h.

#include "library/delta2.h"

#include "aircraft/aircraftclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "game/typeselecting.h"
#include "infantry/infantryclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "platform/ime.h"
#include "scenario/scenarioclass.h"
#include "trigger/tactionclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

namespace Library {
namespace Delta2 {

namespace {

constexpr int FireOk = 0;
constexpr int FireCloaked = 9;

} // namespace

bool In_Series()
{
	return Delta_Series() >= 2;
}

bool Dead_Already(TechnoClass const * techno)
{
	return In_Series() && techno != nullptr && techno->Health <= 0;
}

bool Debris_One_Pass(TechnoTypeClass const * type)
{
	return In_Series() && type != nullptr && type->DebrisMaximums.Count > 1;
}

bool Keep_Victims(bool infinite)
{
	return In_Series() && infinite;
}

bool Deploy_Fire_Ready(InfantryClass * infantry, AbstractClass * target)
{
	int const error = infantry->GetFireError(target, 1, true); // slot 240
	if (error == FireCloaked && In_Series()) {
		infantry->Uncloak(false);
	}
	return error == FireOk;
}

int Move_Cell_Scale()
{
	return In_Series() ? 1000 : 128;
}

void Build_At_Placed(TActionClass const * action, BuildingClass * building)
{
	// Delta 4 (Phobos 0.4): always ([ParamTypes] 53, the third parameter,
	// no longer asked).
	if (!In_Series() || action == nullptr || building == nullptr || (action->Param3 == 0 && Delta_Series() < 4)
		|| !building->IsAlive) {
		return;
	}
	if (building->CurrentMission == Mission::Construction || building->Type->LoadBuildup() == nullptr) {
		return;
	}
	building->BeginMode(0);
	building->QueueMission(Mission::Construction, false);
}

bool Deploy_Fire(UnitClass * unit, int & delay)
{
	if (!In_Series() || unit == nullptr) {
		return false;
	}
	// A mission given meanwhile (a stop among them) ends the deploy fire.
	if (unit->QueuedMission != Mission::None && unit->QueuedMission != Mission::Unload) {
		unit->SetTarget(nullptr);
		unit->NextMission();
		delay = 1;
		return true;
	}
	CellStruct here;
	unit->GetMapCoords(&here);
	unit->SetTarget(MapClass::Instance.GetCellAt(here));
	int index = unit->Type->DeployFireWeapon;
	if (index < 0 || index > 1 || unit->GetWeapon(index) == nullptr || unit->GetWeapon(index)->WeaponType == nullptr) {
		index = 0;
	}
	// Delta 3 (0.3.0.1): DeployFireWeapon= only when the type sets it.
	index = Delta3::Deploy_Fire_Weapon(unit, unit->Target, index);
	int const error = unit->GetFireError(unit->Target, index, true);
	// Delta 3 (0.3.0.1): a cloaked vehicle whose deploy weapon has
	// DecloakToFire= decloaks to fire it.
	Delta3::Deploy_Fire_Decloak(unit, error);
	if (error == FireOk) {
		unit->Fire(unit->Target, index);
		WeaponTypeClass const * const weapon = unit->GetWeapon(index)->WeaponType;
		if (weapon != nullptr && weapon->FireOnce) {
			// Delta 3 (0.3.0.1): then no deploying for a while.
			Delta3::Deploy_Fired_Once(unit, weapon);
			unit->SetTarget(nullptr);
			unit->QueueMission(Mission::Guard, false);
			unit->NextMission();
			delay = 1;
			return true;
		}
	}
	delay = ScenarioClass::Instance->Random.RandomRanged(0, 2) + 14;
	return true;
}

bool Rally_Sound(BuildingClass const * building)
{
	if (!In_Series() || building == nullptr) {
		return true;
	}
	return building->Type->UndeploysInto == nullptr || building->IsUnitFactory();
}

void Placement_Failed(TechnoClass * product)
{
	if (!In_Series() || product == nullptr || product->WhatAmI() != AbstractType::Building) {
		return;
	}
	Game::SetSidebarTabObject(static_cast<BuildingClass *>(product));
}

bool No_Bridge_Tile(int tile)
{
	return In_Series() ? tile == 0xFFFF : (tile == 0xFFFF || tile == 0xFF);
}

void Extra_Burst(AircraftClass * aircraft)
{
	if (!In_Series() || aircraft == nullptr || aircraft->Target == nullptr) {
		return;
	}
	WeaponTypeClass const * const weapon = aircraft->GetWeapon(aircraft->SelectWeapon(aircraft->Target))->WeaponType;
	if (weapon == nullptr) {
		return;
	}
	for (int shot = 1; shot < weapon->Burst && aircraft->Target != nullptr; ++shot) {
		aircraft->Fire(aircraft->Target, aircraft->SelectWeapon(aircraft->Target));
	}
}

unsigned short Typed_Char(unsigned key)
{
	if (!In_Series() || key > 0xFF) {
		return static_cast<unsigned short>(key);
	}
	return static_cast<unsigned short>(Platform::Typed_Char_To_Wide(static_cast<unsigned char>(key)));
}

bool Preview_Empty(int width, int height)
{
	return In_Series() && (width == 0 || height == 0);
}

bool Dll_In_Process(char const * dll, ClassID const & id)
{
	return In_Series() && Platform_RegisterDllClass(dll, id);
}

} // namespace Delta2
} // namespace Library
