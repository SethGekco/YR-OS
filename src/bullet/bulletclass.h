#pragma once

#include "bullettype/bullettypeclass.h"
#include "object/objectclass.h"

// A projectile in flight (YRpp BulletClass.h): an ObjectClass followed by
// its type, firer, flight data and target. Only the type and the target are
// declared (MERGE: the rest; the vtable at 0x7E46E4 has 125 slots, three of
// its own).
class BulletClass : public ObjectClass
{
public:
	// 0x46B550: mov eax, 8.
	AbstractType WhatAmI() const override { return AbstractType::Bullet; }

	// Slot 34 (+0x88). 0x46B5B0 is vtable-only: mov eax, [ecx+0xAC].
	ObjectTypeClass * GetType() const override { return Type; }

	// The target is gone: outside scenario setup, a target on the ground
	// is replaced by the cell under it (unless that is the zero cell);
	// otherwise the bullet has no target.
	void LoseTarget();

	BulletTypeClass * Type = nullptr; // +0xAC
	AbstractClass * Target = nullptr; // +0x10C
};
