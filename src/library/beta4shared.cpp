// Library Beta 4 to Beta 6: the NPatch Extended fixes NPSE 2.0 restates
// (34 a red-health Battle Bunker garrisoned, 49 a primary factory still
// deploying receives no units, 52 occupants with nowhere to go stay, 73 a
// sold Gatling cannon falls silent, 89 repair, sell or a group key drops a
// picked superweapon); beta4.h.

#include "library/beta4.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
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

} // namespace Beta4
} // namespace Library
