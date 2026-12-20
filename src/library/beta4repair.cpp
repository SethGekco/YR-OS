// Library Beta 4 and Beta 5: NPatch Extended's repair and building fixes
// (31 no shipyard repair for organic units, 32 aircraft healed by the
// Machine Shop unless MissileSpawn=yes, 53 the sensor array's ring its
// SensorsSight, 95 a tech building without its engineer keeps its
// animations stopped; 8 ships in a shipyard can be hurt, 21 no one enters
// a transport a Squid holds; 36 and 37 the Repair IFV's targets, 25 no C4
// through the radar map); beta4.h.

#include "library/beta4.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"
#include "ini/cciniclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

namespace Library {
namespace Beta4 {

bool Shipyard_Exposes(BuildingClass const * link)
{
	return Fix(8) && link != nullptr && link->Type->Naval;
}

bool Transport_Held(UnitClass const * transport)
{
	return Fix(21) && transport != nullptr && transport->ParasiteEatingMe != nullptr;
}

bool Repairs_On_Pads()
{
	return Fix(36);
}

bool Organic_Unrepaired(ObjectClass const * object)
{
	return Fix(37) && object != nullptr && object->WhatAmI() == AbstractType::Unit
		&& static_cast<UnitClass const *>(object)->Type->Organic;
}

bool Radar_Drops(int action)
{
	return Fix(25) && action == 16;
}

bool Shipyard_Refuses(BuildingClass const * shipyard, TechnoClass const * from)
{
	if (!Fix(31) || shipyard == nullptr || from == nullptr || !shipyard->Type->Naval) {
		return false;
	}
	TechnoTypeClass const * const type = from->GetTechnoType();
	return type != nullptr && type->Organic;
}

bool Aircraft_Self_Heals(TechnoClass const * techno)
{
	if (!Fix(32) || techno == nullptr || techno->WhatAmI() != AbstractType::Aircraft) {
		return false;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	return type != nullptr && !type->MissileSpawn;
}

int Sensor_Radius(BuildingTypeClass const * type)
{
	return Fix(53) && type != nullptr && type->SensorArray ? type->SensorsSight : -1;
}

bool Tech_Anim_Down(BuildingClass const * building, int slot)
{
	// Ares's rule (Gamma 6): DisableStuff's stop for the animations that
	// replace them; a Powered=yes type stops them already.
	if (!Fix(95) || building == nullptr) {
		return false;
	}
	BuildingTypeClass const * const type = building->Type;
	return type->NeedsEngineer && !building->HasEngineer && !type->Powered && type->BuildingAnim[slot].Powered;
}

bool Erased_Quiet(BuildingClass const * building)
{
	return (Fix(39) || NPSE2()) && building != nullptr && building->IsBeingWarpedOut();
}

bool Pip_Kept(CCINIClass * ini, char const * section, char const * key)
{
	if (!Fix(88) || ini == nullptr) {
		return false;
	}
	char value[0x20];
	return ini->ReadString(section, key, "", value, sizeof(value)) < 1;
}

} // namespace Beta4
} // namespace Library
