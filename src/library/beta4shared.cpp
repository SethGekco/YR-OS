// Library Beta 4 to Beta 6: the NPatch Extended fixes NPSE 2.0 restates
// (3 a Cloning Vat's CreateUnitSound, 4 a stuck Genetic Mutator brute
// removed, 11 a Chronosphere put on hold drops its warp, 34 a red-health
// Battle Bunker garrisoned, 48 no shrapnel at paratroopers, 49 a primary
// factory still deploying receives no units, 52 occupants with nowhere to
// go stay, 73 a sold Gatling cannon falls silent, 89 repair, sell or a
// group key drops a picked superweapon); beta4.h.

#include "library/beta4.h"

#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"

namespace Library {
namespace Beta4 {

bool Red_Takes(BuildingClass const * building)
{
	// The buildings that throw their occupants out at red health (a
	// civilian TechLevel=-1 one) still take no one.
	return Fix(34) && building != nullptr && building->Type->TechLevel != -1;
}

bool Still_Deploying(BuildingClass const * building)
{
	return Fix(49) && building != nullptr && building->CurrentMission == Mission::Construction;
}

bool Keeps_Occupants(BuildingClass const * building)
{
	return Fix(52) && building != nullptr && building->Health > 0;
}

void Sold_Quiet(TechnoClass * techno)
{
	if (!Fix(73) || techno == nullptr || !techno->IsGattlingSoundPlaying) {
		return;
	}
	techno->GattlingSoundController.Stop();
	techno->IsGattlingSoundPlaying = false;
}

void Drop_Super()
{
	if (Fix(89)) {
		DisplayClass::Instance.CurrentSWTypeIndex = -1; // +0x11B8
	}
}

void Clone_Sound(BuildingClass const * vat)
{
	if (!Fix(3) || vat == nullptr || vat->Type->CreateUnitSound == -1) {
		return;
	}
	CoordStruct const where = vat->Location;
	VocClass::PlayAtPos(vat->Type->CreateUnitSound, where, 0);
}

bool Delete_Stuck_Mutation()
{
	return Fix(4);
}

bool Hold_Drops_Warp(SuperClass * super)
{
	// The player aiming this Chronosphere's warp (its source picked):
	// the warp is given up and the source's animation goes.
	if (!Fix(11) || super == nullptr || super->Type->Type != 3 // ChronoSphere
		|| super->Owner != HouseClass::CurrentPlayer) {
		return false;
	}
	int const aimed = Unsorted::CurrentSWType;
	if (aimed < 0 || aimed >= SuperWeaponTypeClass::Array.Count
		|| SuperWeaponTypeClass::Array.Items[aimed]->Type != 4) { // ChronoWarp
		return false;
	}
	Unsorted::CurrentSWType = -1;
	return true;
}

bool Shrapnel_Skips(ObjectClass const * object)
{
	return Fix(48) && object != nullptr && object->WhatAmI() == AbstractType::Infantry && object->IsFallingDown;
}

} // namespace Beta4
} // namespace Library
