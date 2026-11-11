#pragma once

#include "abstracttype/abstracttypeclass.h"

class BulletTypeClass;
class WarheadTypeClass;

// A weapon's rules ([Weapons] in rulesmd.ini): an AbstractTypeClass
// followed by the weapon keys. Only the fields the converted methods read
// are declared; names from YRpp's WeaponTypeClass.h. The INI constructor
// is not converted yet (MERGE); the default constructor is the loading
// path (see AbstractTypeClass()).
class WeaponTypeClass : public AbstractTypeClass
{
public:
	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x7730D0 WeaponTypeClass::Size() const
	int Size() const override { return 0x160; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long GetClassID(ClassID * id) const override;

	// gamemd 0x7730E0 WeaponTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::WeaponType; }

	// The kinds of target the projectile allows, as YRpp ThreatType bits:
	// Air (0x4) when it is AA, Infantry | Vehicles | Buildings | Fakes
	// (0xB8) when it is AG.
	unsigned AllowedThreats() const;

	int AmbientDamage = 0;                 // +0x98
	BulletTypeClass * Projectile = nullptr; // +0xA0
	int Damage = 0;                        // +0xA4
	WarheadTypeClass * Warhead = nullptr;  // +0xAC
	int Range = 0;                         // +0xB4   in leptons (256 times the INI value); -512 (Range=-2) reaches everything
	int MinimumRange = 0;                  // +0xB8   in leptons; 0 is none
	bool CellRangefinding = false;         // +0x134  ranges are measured from the middle of the firer's cell
	bool NeverUse = false;                 // +0x136
	bool InfiniteMindControl = false;      // +0x140
	bool DrainWeapon = false;              // +0x142
	bool Camera = false;                   // +0x147  the weapon only looks (a spy plane's camera)
	bool AreaFire = false;                 // +0x150
};
