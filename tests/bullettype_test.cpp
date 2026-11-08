// VERIFIES 0x46C840 (BulletTypeClass::SetScaledSpawnDelay).
#include "bullettype/bullettypeclass.h"

#include <cstdio>

int main()
{
	BulletTypeClass type;
	type.SetScaledSpawnDelay(42);
	if (type.ScaledSpawnDelay != 42 || type.WhatAmI() != AbstractType::BulletType) {
		std::printf("FAIL SetScaledSpawnDelay\n");
		return 1;
	}
	type.SetScaledSpawnDelay(-1);
	if (type.ScaledSpawnDelay != -1) {
		std::printf("FAIL SetScaledSpawnDelay negative\n");
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
