#pragma once

#include "object/objectclass.h"

// A projectile in flight (YRpp BulletClass.h): an ObjectClass followed by
// its type, firer, flight data and target. Only the target is declared
// (MERGE: the rest; the ObjectClass virtuals stay pure).
class BulletClass : public ObjectClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::Bullet; }

	// The target is gone: outside scenario setup, a target on the ground
	// is replaced by the cell under it (unless that is the zero cell);
	// otherwise the bullet has no target.
	void LoseTarget();

	AbstractClass * Target = nullptr; // +0x10C
};
