#pragma once

#include "abstracttype/abstracttypeclass.h"

// A weapon's rules ([Weapons] in rulesmd.ini): an AbstractTypeClass
// followed by the weapon keys. Only the fields TechnoClass::CombatDamage
// reads are declared; names from YRpp's WeaponTypeClass.h. The INI
// constructor is not converted yet (MERGE); the default constructor is the
// loading path (see AbstractTypeClass()).
class WeaponTypeClass : public AbstractTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::WeaponType; }

	int AmbientDamage = 0;  // +0x98
	int Damage = 0;         // +0xA4
};
