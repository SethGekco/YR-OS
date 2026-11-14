// VERIFIES 0x50BD30 (HouseClass::GetArmorMultiplier). Expected values read
// off the pseudocode's switch on the type's kind.
#include "house/houseclass.h"
#include "w12a_typerules.h"
#include "w13a_lastingrules.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// Type destructors tell the rules (w13a_lastingrules.h).
	W13a::UseLastingRules();
	HouseTypeClass country;
	country.ArmorInfantryMult = 1.5f;
	country.ArmorUnitsMult = 2.0f;
	country.ArmorAircraftMult = 0.5f;
	country.ArmorBuildingsMult = 0.75f;
	country.ArmorDefensesMult = 1.25f;
	HouseClass house;
	house.Type = &country;

	UnitTypeClass unit;
	InfantryTypeClass infantry;
	AircraftTypeClass aircraft;
	BuildingTypeClass building;
	WeaponTypeClass weapon;
	Check("vehicles", house.GetArmorMultiplier(&unit) == 2.0);
	Check("infantry", house.GetArmorMultiplier(&infantry) == 1.5);
	Check("aircraft", house.GetArmorMultiplier(&aircraft) == 0.5);
	Check("buildings", house.GetArmorMultiplier(&building) == 0.75);
	building.BuildCat = 5;
	Check("defenses", house.GetArmorMultiplier(&building) == 1.25);
	building.BuildCat = 3;
	Check("other categories are buildings", house.GetArmorMultiplier(&building) == 0.75);
	// A weapon type is no TechnoTypeClass; the kind alone decides, so the
	// pointer is only read through its vtable.
	Check("anything else: 1", house.GetArmorMultiplier(reinterpret_cast<TechnoTypeClass const *>(&weapon)) == 1.0);

	W13a::UseLastingRules();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
