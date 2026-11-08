// VERIFIES 0x726910 (TriggerClass::GetHouse). Expected values read off the
// pseudocode.
#include "trigger/triggerclass.h"

#include <cstdio>

int main()
{
	int failures = 0;
	TriggerClass trigger{};
	if (trigger.GetHouse() != nullptr) {
		std::printf("FAIL null house\n");
		++failures;
	}
	HouseClass * house = reinterpret_cast<HouseClass *>(0x4242);
	trigger.House = house;
	if (trigger.GetHouse() != house) {
		std::printf("FAIL house\n");
		++failures;
	}
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
