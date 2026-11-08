#pragma once

// A weapon's rules ([Weapons] in rulesmd.ini). Only the fields
// TechnoClass::CombatDamage reads are declared; names from YRpp's
// WeaponTypeClass.h. MERGE: the AbstractTypeClass base (0x98 bytes) belongs
// to the 0x401000-0x5fffff conversion.
class WeaponTypeClass
{
public:
	int AmbientDamage;  // +0x98
	int Damage;         // +0xA4
};
