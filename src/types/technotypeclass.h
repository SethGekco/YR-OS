#pragma once

#include "runtime/structures.h"
#include "runtime/vectorclass.h"
#include "types/objecttypeclass.h"

class BuildingTypeClass;
class HouseClass;
class UnitTypeClass;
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
// hundreds of other keys, 0xDF8 bytes in all. Only the fields the converted
// methods read are declared; names from YRpp's TechnoTypeClass.h. Converted
// methods: gamemd 0x717880 / 0x7177C0 / 0x7177E0 / 0x48DCD0 / 0x7178C0. Abstract, like
// the executable's: its WhatAmI slot is pure, the four concrete kinds
// override it. The INI constructor (0x7xxxxx) is not converted yet (MERGE);
// the default constructor is the loading path (see AbstractTypeClass()).
class TechnoTypeClass : public ObjectTypeClass
{
public:
	static int const MaxWeapons = 18;

	// The vtable at 0x7F4ED8 has 48 slots, 8 after ObjectTypeClass's 40.
	//
	// Slot 33 (+0x84): with a house, Cost times the house's FactoryPlant
	// cost multiplier times its country's cost multiplier for the type
	// (each stored as a float first), truncated; without one, Cost.
	int GetActualCost(HouseClass * house) const override;

	// Slot 43 (+0xAC): the Cost key. BuildingTypeClass does not override it.
	// gamemd 0x711EB0 TechnoTypeClass::GetCost() const
	virtual int GetCost() const { return Cost; }

	// TurretCount > 0: the type's art has per-turret voxels (%sTUR, %sBARL).
	bool HasMultipleTurrets() const;

	// &Weapon[index] / &EliteWeapon[index]; the index is not checked.
	WeaponStruct * GetWeapon(int index);
	WeaponStruct * GetEliteWeapon(int index);

	// Entry `index` of the type array of a kind (the object or the type
	// kind: Unit/UnitType, Aircraft/AircraftType, Building/BuildingType,
	// Infantry/InfantryType); null for any other kind. The index is not
	// checked.
	static TechnoTypeClass * GetByTypeAndIndex(AbstractType type, int index);

	// Where the damage smoke particle system sits: DamageSmokeOffset as it
	// is, or, when DamSmkOffScrnRel, its X and Y turned through the
	// tactical view's matrix and the Z recovered as the diagonal of a
	// square with side 10 Z (negated for a non-negative Z), with both
	// horizontal components shifted by -10 Z.
	void GetParticleSysOffset(CoordStruct * result) const;

	// The fields start zeroed, as the loading path and the tests expect.
	AbilitiesStruct VeteranAbilities{};   // +0x29C
	AbilitiesStruct EliteAbilities{};     // +0x2AE
	int CloakingSpeed = 0;                // +0x310  frames per cloak stage
	int PipWrap = 0;                      // +0x3E4  ammo pips per row; StartReloading counts reload units in it
	DynamicVectorClass<BuildingTypeClass *> Dock; // +0x3E8  the buildings the type docks at (YRpp TypeList)
	UnitTypeClass * UndeploysInto = nullptr; // +0x408  the vehicle a building unpacks into
	int NavalTargeting = 0;               // +0x600  YRpp NavalTargetingType
	int Cost = 0;                         // +0x610
	DynamicVectorClass<int> Prerequisite; // +0x638  building type indices (YRpp TypeList<int>; HouseClass::AllPrerequisitesAvailable reads Items at +0x63C)
	int ThreatPosed = 0;                  // +0x670
	int Speed = 0;                        // +0x678
	int SpeedType = 0;                    // +0x67C  YRpp SpeedType; 3 is Amphibious
	int Ammo = 0;                         // +0x684
	bool Unnatural = false;               // +0x694
	int Reload = 0;                       // +0x698  frames
	int EmptyReload = 0;                  // +0x69C  frames; -1 for none
	int ReloadIncrement = 0;              // +0x6A0
	CoordStruct DamageSmokeOffset{};      // +0x7B0
	bool DamSmkOffScrnRel = false;        // +0x7BC  the offset is screen-relative (rotated with the view)
	bool Gunner = false;                  // +0x805  the first passenger mans the weapon
	int TurretCount = 0;                  // +0x808
	WeaponStruct Weapon[MaxWeapons] = {}; // +0x898
	WeaponStruct EliteWeapon[MaxWeapons] = {}; // +0xA94
	bool Repairable = false;              // +0xCCC
	bool IsGattling = false;              // +0xCD5
	bool OmniCrusher = false;             // +0xD29  crushes anything that is not OmniCrushResistant
	bool OmniCrushResistant = false;      // +0xD2A
	bool ImmuneToPsionics = false;        // +0xD35
	bool Warpable = false;                // +0xD3A  a temporal weapon may erase it
	bool MissileSpawn = false;            // +0xD68  the spawned aircraft are missiles
	bool Underwater = false;              // +0xD69
	bool Organic = false;                 // +0xD97
};
