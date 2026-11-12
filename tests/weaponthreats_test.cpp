// VERIFIES 0x772A90 (WeaponTypeClass::AllowedThreats). Expected values read
// off the pseudocode: 4 for AA, 0xB8 for AG.
#include "types/weapontypeclass.h"
#include "w13a_lastingrules.h"

#include "bullettype/bullettypeclass.h"

#include <cstdio>

int main()
{
	// Type destructors tell the rules (w13a_lastingrules.h).
	W13a::UseLastingRules();
	int failures = 0;
	BulletTypeClass projectile;
	WeaponTypeClass weapon;
	weapon.Projectile = &projectile;
	if (weapon.AllowedThreats() != 0) {
		std::printf("FAIL neither\n");
		++failures;
	}
	projectile.AA = true;
	if (weapon.AllowedThreats() != 0x4) {
		std::printf("FAIL AA\n");
		++failures;
	}
	projectile.AG = true;
	if (weapon.AllowedThreats() != 0xBC) {
		std::printf("FAIL both\n");
		++failures;
	}
	projectile.AA = false;
	if (weapon.AllowedThreats() != 0xB8) {
		std::printf("FAIL AG\n");
		++failures;
	}
	W13a::UseLastingRules();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
