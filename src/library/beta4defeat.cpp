// Library Beta 4 to Beta 6: NPatch Extended's defeat fixes (56 a defeated
// player's garrisoned and tech buildings to the civilians, 57 a garrison
// keeps a player in the game, 58 a defeated player's squid lets go, 60 no
// base plan for a passive house); beta4.h.

#include "library/beta4.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "session/sessionclass.h"
#include "side/sideclass.h"

namespace Library {
namespace Beta4 {

namespace {

// The first house of the Civilian side (SlaveManagerClass::Killed's).
HouseClass * Civilians()
{
	int const side = SideClass::FindIndex("Civilian");
	for (int i = 0; i < HouseClass::ArrayCount; ++i) {
		HouseClass * const house = HouseClass::ArrayItems[i];
		if (house != nullptr && house->Type != nullptr && house->Type->SideIndex == side) {
			return house;
		}
	}
	return nullptr;
}

} // namespace

HouseClass * Neutral_Owner(TechnoClass const * techno, HouseClass const * defeated)
{
	if (!Fix(56) || techno == nullptr || techno->WhatAmI() != AbstractType::Building || techno->Owner != defeated
		|| SessionClass::Instance.GameMode == 0) {
		return nullptr;
	}
	BuildingClass const * const building = static_cast<BuildingClass const *>(techno);
	if (!building->Type->CanBeOccupied && !building->Type->Capturable) {
		return nullptr;
	}
	HouseClass * const civilians = Civilians();
	return civilians != defeated ? civilians : nullptr;
}

void Give_Building(TechnoClass * techno, HouseClass * civilians)
{
	BuildingClass * const building = static_cast<BuildingClass *>(techno);
	// Emptied: the occupants are the defeated player's.
	if (building->GetOccupantCount() > 0) {
		building->KillOccupants(nullptr);
	}
	building->SetOwningHouse(civilians, false);
}

bool Garrison_Alive(HouseClass const * house)
{
	if (!Fix(57) || house == nullptr) {
		return false;
	}
	for (int i = 0; i < BuildingClass::Array.Count; ++i) {
		BuildingClass const * const building = BuildingClass::Array.Items[i];
		for (int k = 0; k < building->Occupants.Count; ++k) {
			InfantryClass const * const soldier = building->Occupants.Items[k];
			if (soldier != nullptr && soldier->Owner == house) {
				return true;
			}
		}
	}
	return false;
}

bool Squid_Lets_Go(TechnoClass const * squid)
{
	return Fix(58) && squid != nullptr && squid->Owner != nullptr && squid->Owner->Defeated;
}

bool No_Base_Plan(HouseClass const * house)
{
	return Fix(60) && house != nullptr && house->Type != nullptr && house->Type->MultiplayPassive;
}

} // namespace Beta4
} // namespace Library
