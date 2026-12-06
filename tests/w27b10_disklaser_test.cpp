// DiskLaserClass::WhatAmI (0x4A7C80, slot 11; wave 27b, batch 10):
// `mov eax, 0x49; ret`, AbstractType 73 (DiskLaser), by hand from the
// disassembly; asked by qualified name and through the vtable.
// VERIFIES 0x4A7C80
#include "abstract/abstractclass.h"
#include "disklaser/disklaserclass.h"

#include <cstdio>

int main()
{
	int failures = 0;
	DiskLaserClass * const laser = new DiskLaserClass;
	if (static_cast<int>(laser->DiskLaserClass::WhatAmI()) != 0x49) {
		std::printf("FAIL WhatAmI: 0x49\n");
		++failures;
	}
	AbstractClass const * const abstract = laser;
	if (abstract->WhatAmI() != AbstractType::DiskLaser) {
		std::printf("FAIL WhatAmI through the vtable\n");
		++failures;
	}
	delete laser;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
