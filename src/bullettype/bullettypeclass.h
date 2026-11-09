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
	// gamemd 0x46C850 BulletTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::BulletType; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x2F8).
	// gamemd 0x46C860 BulletTypeClass::Size() const
	int Size() const override { return 0x2F8; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long GetClassID(ClassID * id) const override;

	// The spawn delay after scaling by the firer's ROF multipliers.
	void SetScaledSpawnDelay(int delay);

	bool AA = false;          // +0x2A4  may be fired at aircraft
	bool AG = false;          // +0x2A5  may be fired at ground targets
	int SpawnDelay = 0;       // +0x2E4
	int ScaledSpawnDelay = 0; // +0x2E8
	bool Flat = false;        // +0x2F7  drawn in the Surface layer
};
