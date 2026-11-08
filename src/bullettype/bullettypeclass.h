#pragma once

#include "types/objecttypeclass.h"

// A projectile type from rulesmd.ini (YRpp BulletTypeClass.h): an
// ObjectTypeClass followed by the projectile keys. Only the field the
// converted function sets is declared (MERGE: the INI constructor and the
// rest); the default constructor is the loading path (see
// AbstractTypeClass()).
class BulletTypeClass : public ObjectTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::BulletType; }

	// The spawn delay after scaling by the firer's ROF multipliers.
	void SetScaledSpawnDelay(int delay);

	bool AA = false;          // +0x2A4  may be fired at aircraft
	bool AG = false;          // +0x2A5  may be fired at ground targets
	int ScaledSpawnDelay = 0; // +0x2E8
};
