// VERIFIES 0x717880 (TechnoTypeClass::HasMultipleTurrets). Expected values
// read off the pseudocode.
#include "buildingtype/buildingtypeclass.h"

#include <cstdio>

int main()
{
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
