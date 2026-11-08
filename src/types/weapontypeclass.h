#pragma once

#include "abstracttype/abstracttypeclass.h"

class BulletTypeClass;

// A weapon's rules ([Weapons] in rulesmd.ini): an AbstractTypeClass
// followed by the weapon keys. Only the fields the converted methods read
// are declared; names from YRpp's WeaponTypeClass.h. AllowedThreats
// (0x772A90) waits for BulletTypeClass::AA / AG (+0x2A4 / +0x2A5) in the
// 0x401000-0x4fffff range's header. The INI constructor is not converted
// yet (MERGE); the default constructor is the loading path (see
// AbstractTypeClass()).
class WeaponTypeClass : public AbstractTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::WeaponType; }

	int AmbientDamage = 0;                 // +0x98
	BulletTypeClass * Projectile = nullptr; // +0xA0
	int Damage = 0;                        // +0xA4
};
