// An arcing weapon's speed worked out from its range (wave 12b, upper range).
// VERIFIES 0x7729F0
//
// Expected values by hand: sqrt(range * gravity * 1.2) truncated, the
// floater gravity half of [AudioVisual] Gravity.
#include "bullettype/bullettypeclass.h"
#include "w13a_lastingrules.h"
#include "rules/rulesclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	// Type destructors tell the rules (w13a_lastingrules.h).
	W13a::UseLastingRules();
	static RulesClass rules;
	RulesClass::Instance = &rules;
	rules.Gravity = 6;
	BulletTypeClass projectile;
	WeaponTypeClass weapon;
	weapon.Range = 1280;
	weapon.Speed = 7;

	weapon.CalculateSpeed();
	Check("no projectile: the speed is kept", weapon.Speed == 7);

	weapon.Projectile = &projectile;
	projectile.ROT = 10;
	weapon.CalculateSpeed();
	Check("a homing projectile: the speed is kept", weapon.Speed == 7);

	projectile.ROT = 0;
	weapon.CalculateSpeed();
	// Changed for Math::sqrt's chopped narrowing (2e6d666): 7680 * 1.2
	// chops to 9215.9999999999982 (1.2 is not exact), which sqrt's fstp
	// DWORD now chops to the float under 9216 (0x460FFFFF) instead of
	// rounding up to 9216.0f; the table gives 95.9948, truncated 95 (it was
	// 96).
	Check("arcing: sqrt(1280 * 6 * 1.2) = 95.99, 95", weapon.Speed == 95);

	projectile.Floater = true;
	weapon.CalculateSpeed();
	Check("a floater: sqrt(1280 * 3 * 1.2) = 67.88, 67", weapon.Speed == 67);

	projectile.Floater = false;
	weapon.Range = 0;
	weapon.CalculateSpeed();
	Check("no range: 0", weapon.Speed == 0);

	weapon.Projectile = nullptr;
	W13a::UseLastingRules();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
