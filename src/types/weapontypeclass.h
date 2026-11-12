#pragma once

#include "abstracttype/abstracttypeclass.h"

class AnimTypeClass;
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

	// Every weapon type (YRpp: WeaponTypeClass::Array), the
	// DynamicVectorClass<WeaponTypeClass *> at 0x887568, bound to the
	// generated global.
	static DynamicVectorClass<WeaponTypeClass *> & Array; // 0x887568

	// (?) The index in Array of the weapon type whose ID is `name`
	// (compared without case), -1 for none. A __fastcall static in the
	// executable (the name in ECX). Named by behavior; YRpp's FindIndex.
	static int FindIndex(char const * name);

	// The kinds of target the projectile allows, as YRpp ThreatType bits:
	// Air (0x4) when it is AA, Infantry | Vehicles | Buildings | Fakes
	// (0xB8) when it is AG.
	unsigned AllowedThreats() const;

	int AmbientDamage = 0;                 // +0x98
	int Burst = 0;                         // +0x9C   shots per salvo
	BulletTypeClass * Projectile = nullptr; // +0xA0
	int Damage = 0;                        // +0xA4
	WarheadTypeClass * Warhead = nullptr;  // +0xAC
	int ROF = 0;                           // +0xB0   YRpp's name: frames between salvos
	int Range = 0;                         // +0xB4   in leptons (256 times the INI value); -512 (Range=-2) reaches everything
	int MinimumRange = 0;                  // +0xB8   in leptons; 0 is none
	DynamicVectorClass<int> Report;        // +0xBC   YRpp TypeList<int>: the firing sounds (Items +0xC0, Count +0xCC)
	AnimTypeClass * AssaultAnim = nullptr; // +0x114  YRpp's name: the animation an assaulting occupant's weapon shows
	bool UseFireParticles = false;         // +0x129  the weapon fires through the object's FireParticleSystem
	bool UseSparkParticles = false;        // +0x12A  ... through its SparkParticleSystem
	bool OmniFire = false;                 // +0x12B  the weapon fires whichever way the firer faces
	bool IsRailgun = false;                // +0x12D  ... through its RailgunParticleSystem
	bool IsSonic = false;                  // +0x130  ... as the object's Wave
	bool Spawner = false;                  // +0x131  the weapon launches the object's spawns
	bool DecloakToFire = false;            // +0x133
	bool CellRangefinding = false;         // +0x134  ranges are measured from the middle of the firer's cell
	bool NeverUse = false;                 // +0x136
	bool InfiniteMindControl = false;      // +0x140
	bool FireWhileMoving = false;          // +0x141
	bool DrainWeapon = false;              // +0x142
	bool FireInTransport = false;          // +0x143  the weapon fires from an open-topped transport
	bool Camera = false;                   // +0x147  the weapon only looks (a spy plane's camera)
	bool IonSensitive = false;             // +0x14F  the weapon is offline during an ion storm
	bool AreaFire = false;                 // +0x150
	bool IsMagBeam = false;                // +0x15C  a magnetron's beam
};
