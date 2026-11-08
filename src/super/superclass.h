#pragma once

#include "super/superweapontypeclass.h"

// One house's instance of a superweapon. Names from YRpp's SuperClass.h;
// only the fields GetRechargeTime reads are declared.
// MERGE: the AbstractClass base (0x24 bytes) belongs to the
// 0x401000-0x5fffff conversion.
class SuperClass
{
public:
	// Frames a full recharge takes: the custom time when one is set (not -1),
	// else the type's.
	int GetRechargeTime() const;

	int CustomChargeTime;          // +0x24
	SuperWeaponTypeClass * Type;   // +0x28
};
