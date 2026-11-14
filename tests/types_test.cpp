// VERIFIES 0x717880 (TechnoTypeClass::HasMultipleTurrets). Expected values
// read off the pseudocode.
#include "buildingtype/buildingtypeclass.h"
#include "w12a_typerules.h"

#include <cstdio>

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	int failures = 0;
	BuildingTypeClass type{};  // TechnoTypeClass is abstract
	type.TurretCount = 0;
	if (type.HasMultipleTurrets()) {
		std::printf("FAIL zero turrets\n");
		++failures;
	}
	type.TurretCount = 1;
	if (!type.HasMultipleTurrets()) {
		std::printf("FAIL one turret\n");
		++failures;
	}
	type.TurretCount = -1;
	if (type.HasMultipleTurrets()) {
		std::printf("FAIL negative count\n");
		++failures;
	}
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
