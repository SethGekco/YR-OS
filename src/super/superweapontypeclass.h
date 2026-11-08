#pragma once

// A superweapon's rules. Only the field SuperClass::GetRechargeTime reads is
// declared; name from YRpp's SuperWeaponTypeClass.h.
// MERGE: the AbstractTypeClass base belongs to the 0x401000-0x5fffff
// conversion.
class SuperWeaponTypeClass
{
public:
	int RechargeTime;  // +0xB0 in frames
};
