// VERIFIES 0x6CC260 (SuperClass::GetRechargeTime). Expected values read
// off the pseudocode.
#include "super/superclass.h"

#include <cstdio>

int main()
{
	int failures = 0;
	SuperWeaponTypeClass type{};
	type.RechargeTime = 9000;
	SuperClass super{};
	super.Type = &type;

	super.CustomChargeTime = -1;
	if (super.GetRechargeTime() != 9000) {
		std::printf("FAIL default falls back to the type\n");
		++failures;
	}
	super.CustomChargeTime = 500;
	if (super.GetRechargeTime() != 500) {
		std::printf("FAIL custom time wins\n");
		++failures;
	}
	super.CustomChargeTime = 0;
	if (super.GetRechargeTime() != 0) {
		std::printf("FAIL zero is a valid custom time\n");
		++failures;
	}
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
