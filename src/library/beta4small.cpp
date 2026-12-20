// Library Beta 4 to Beta 6: NPatch Extended's small base fixes (17 a
// shipyard's rally point on water, 65 the damage sound at exactly half
// health, 71 no Industrial Plant discount for Organic vehicles, 76
// superweapons in a campaign after a skirmish without them, 81 a planted
// C4 announced; 29 passengers out of a helicopter killed on the ground,
// 74 the stop command drops what a Magnetron holds; the keys no longer
// read; 97 VideoBackBuffer=; build note #172 a Robot Tank's EMP); beta4.h.

#include "library/beta4.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "session/sessionclass.h"
#include "techno/technoclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"
#include "types/technotypeclass.h"

namespace Library {
namespace Beta4 {

bool Water_Rally(BuildingClass const * building)
{
	return Fix(17) && building != nullptr && building->Type->Naval;
}

bool Reaches_Half(BuildingClass const * building, int applied)
{
	if (!Fix(65) || building == nullptr || applied <= 0) {
		return false;
	}
	int const half = building->Type->Strength >> 1;
	return building->Health == half && building->Health + applied > half;
}

bool Plant_Skips(TechnoTypeClass const * type)
{
	return Fix(71) && type != nullptr && type->WhatAmI() == AbstractType::UnitType && type->Organic;
}

bool Campaign_Super_Weapons()
{
	return Fix(76) && SessionClass::Instance.GameMode == 0; // 0xA8B238
}

bool C4_Alarm(BuildingClass const * building, ObjectClass const * attacker)
{
	return Fix(81) && building != nullptr && attacker != nullptr && !building->Type->Insignificant
		&& !building->IsStrange();
}

bool Ground_Crash_Escape(UnitClass * unit)
{
	return Fix(29) && unit != nullptr && unit->Type->Crashable && !unit->Type->Explodes && unit->GetHeight() <= 0;
}

bool Stop_Drops(TechnoClass const * techno)
{
	return Fix(74) && techno != nullptr && techno->LocomotorTarget != nullptr;
}

bool Withdrawn()
{
	return In_Series();
}

bool Back_Buffer_Default()
{
	return !Fix(97);
}

bool Emp_Keeps_Off(TechnoClass const * techno)
{
	return In_Series() && techno != nullptr && techno->Deactivated;
}

} // namespace Beta4
} // namespace Library
