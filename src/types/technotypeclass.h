#pragma once

#include "runtime/structures.h"
#include "types/objecttypeclass.h"

class WeaponTypeClass;

// The 18 veteran/elite abilities ([VeteranAbilities]/[EliteAbilities] in
// rulesmd.ini), one flag each in YRpp's Ability order: FASTER, STRONGER,
// FIREPOWER, SCATTER, ROF, SIGHT, CLOAK, TIBERIUM_PROOF, VEIN_PROOF,
// SELF_HEAL, EXPLODES, RADAR_INVISIBLE, SENSORS, FEARLESS, C4,
// TIBERIUM_HEAL, GUARD_AREA, CRUSHER.
struct AbilitiesStruct
{
	bool Flags[18];
};
static_assert(sizeof(AbilitiesStruct) == 0x12);

// One weapon slot of a type: the weapon and where it fires from, 0x1C bytes
// in the executable (32-bit pointers). Names from YRpp's TechnoTypeClass.h.
struct WeaponStruct
{
	WeaponTypeClass * WeaponType;  // +0x00
	CoordStruct FLH;               // +0x04
	int BarrelLength;              // +0x10
	int BarrelThickness;           // +0x14
	bool TurretLocked;             // +0x18
};

// The rules of a unit, building, aircraft or infantry type: an
// ObjectTypeClass (0x294 bytes) followed by the weapons, abilities and the
// hundreds of other keys. Only the fields the converted methods read are
// declared; names from YRpp's TechnoTypeClass.h. Converted methods: gamemd
// 0x717880 / 0x7177C0 / 0x7177E0. Abstract, like the executable's: its
// WhatAmI slot is pure, the four concrete kinds override it. The INI
// constructor (0x7xxxxx) is not converted yet (MERGE); the default
// constructor is the loading path (see AbstractTypeClass()).
class TechnoTypeClass : public ObjectTypeClass
{
public:
	static int const MaxWeapons = 18;

	// TurretCount > 0: the type's art has per-turret voxels (%sTUR, %sBARL).
	bool HasMultipleTurrets() const;

	// &Weapon[index] / &EliteWeapon[index]; the index is not checked.
	WeaponStruct * GetWeapon(int index);
	WeaponStruct * GetEliteWeapon(int index);

	AbilitiesStruct VeteranAbilities;     // +0x29C
	AbilitiesStruct EliteAbilities;       // +0x2AE
	int TurretCount;                      // +0x808
	WeaponStruct Weapon[MaxWeapons];      // +0x898
	WeaponStruct EliteWeapon[MaxWeapons]; // +0xA94
	bool IsGattling;                      // +0xCD5
};
