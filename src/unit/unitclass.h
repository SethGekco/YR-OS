#pragma once

#include "foot/footclass.h"

class EBolt;
class LightConvertClass;
class UnitTypeClass;

// A vehicle (YRpp UnitClass.h): a FootClass (0x6C0 bytes) followed by the
// vehicle state. Only the fields the converted functions touch are declared,
// with their original offsets. The vtable (0x7F5C70, 344 slots) adds three
// drawing slots to FootClass's 341 (MERGE: UnitClass vtable and fields). A
// slot whose body is not converted is pure here (docs/PLAN.md, wave 4a).
class UnitClass : public FootClass
{
public:
	// Slot 11 (+0x2C): mov eax, 1.
	// gamemd 0x746E20 UnitClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Unit; }

	// Slot 12 (+0x30): the object's size, 0x8E8 bytes.
	// gamemd 0x746DD0 UnitClass::Size() const
	int Size() const override { return 0x8E8; }

	// Slot 3 (+0x0C), IPersist: the class id
	// {0E272DCA-9C0F-11D1-B709-00A024DDAFD1}; E_POINTER without `id`.
	long GetClassID(ClassID * id) const override;

	// Slot 32 (+0x80): not for a NonVehicle type (the type is read
	// unchecked).
	bool IsStrange() const override;

	// Slots 51 and 52 (+0xCC, +0xD0): what the unit shows as its type and
	// its house: the real ones (Type, Owner) when the owner is an ally of
	// the player at this computer and `disguisedAgainstAllies` is not
	// set; otherwise the disguise (Disguise, DisguisedAsHouse), null
	// without one.
	ObjectTypeClass * GetDisguise(bool disguisedAgainstAllies) const override;
	HouseClass * GetDisguiseHouse(bool disguisedAgainstAllies) const override;

	// Slot 284 (+0x470): the disguise goes: Disguised is cleared, the
	// radar pixel refreshed (slot 295) and Disguise and DisguisedAsHouse
	// forgotten.
	void ClearDisguise() override;

	// Slot 223 (+0x37C): a unit in its death sequence (DeathFrameCounter
	// not -1) counts as under EMP; else TechnoClass's answer.
	bool IsUnderEMP() const override;

	// Slot 185 (+0x2E4): a deployed unit of a DeployFire type uses the
	// type's DeployFireWeapon; else TechnoClass's choice. tests/fakes.h
	// still answers 0.
	int SelectWeapon(AbstractClass * target) const override;

	// Slot 170 (+0x2A8): the turret's direction (SecondaryFacing) for a
	// type with a Turret, else the body's (PrimaryFacing).
	DirStruct * TurretFacing(DirStruct * buffer) const override;

	// Slot 194 (+0x308): the turret's direction for a type with a Turret,
	// else TechnoClass's answer.
	DirStruct * GetRealFacing(DirStruct * buffer) const override;

	// Slot 173 (+0x2B4): the stored tiberium as a fraction of the type's
	// Storage for a Harvester or Weeder type; 0.0 for any other.
	double GetStoragePercentage() const override;

	// (?) Slot 167 (+0x29C): whether the door transition (UnloadTimer) is
	// in none of the states AreStates11, AreStates10 and AreStates01.
	// Named by behavior.
	bool IsDoorClosed() const override;

	// (?) Small questions the game keeps out of line, named by behavior:
	// the type's DeployFire; whether a simple deployer may deploy where
	// it is (an IsSimpleDeployer type, and on the ground unless the type
	// has DeployToLand); the Deployed flag; Deployed or Deploying.
	bool IsDeployFire() const;
	bool CanSimpleDeployHere() const;
	bool IsDeployed() const;
	bool IsDeployedOrDeploying() const;

	// Slot 61 (+0xF4): clears the vehicle bit (0x20) of the cell under
	// `coords`: the bridge's when the position is at least the bridge
	// height over the ground, else the ground's.
	void UnmarkAllOccupationBits(CoordStruct const & coords) override;

	// Slot 60 (+0xF0): sets the vehicle bit (0x20) of the cell under
	// `coords`: the bridge's when the position is at least the bridge
	// height over the ground and the cell is a bridge head, else the
	// ground's.
	void MarkAllOccupationBits(CoordStruct const & coords) override;

	// Slots 303 and 304 (+0x4AC, +0x4B0): the class's own vtable entries
	// are five-byte jumps to TechnoClass's bodies (0x70F070, 0x70F090).
	// gamemd 0x746CB0 UnitClass::CanUseWaypoint() const (?)
	bool CanUseWaypoint() const override { return TechnoClass::CanUseWaypoint(); }
	// gamemd 0x746CC0 UnitClass::CanAttackOnTheMove() const (?)
	bool CanAttackOnTheMove() const override { return TechnoClass::CanAttackOnTheMove(); }

	// Slot 73 (+0x124). Pure: the Unit vtable holds FootClass's body
	// (0x4D3780), not converted.
	bool Mark(MarkType mark) override = 0;

	// Slot 101 (+0x194). Pure: UnitClass's body (0x737430, 1,826 bytes) is
	// not converted.
	RadioCommand ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data) override = 0;

	// Slot 34 (+0x88): mov eax, [ecx+0x6C4].
	ObjectTypeClass * GetType() const override;

	// Slot 36 (+0x90). Pure: UnitClass's body (0x746B20, 357 bytes) is not
	// converted.
	WideChar const * GetUIName() const override = 0;

	// Slot 128 (+0x200). Pure: 0x744270 (vtable-only) is not written.
	bool ReadyToNextMission() const override = 0;

	// Slot 9 (+0x24): TechnoClass's Init; then, for a unit with a type: a
	// unit whose type is among its owner's country's VeteranUnits starts
	// veteran; so does a Trainable, non-Naval one of an owner whose war
	// factory was infiltrated (WarFactoryInfiltrated); and a Gunner type
	// starts on weapon 0 (SetCurrentWeaponNumber). The owner's country
	// (HouseClass::Type) is read unchecked. tests/fakes.h keeps its
	// counting recorder; the body is tested by its qualified name.
	void Init() override;

	// (?) Whether the unit is in the middle of deploying or undeploying
	// (Deploying or Undeploying). Named by behavior; TechnoClass's
	// SetOwningHouse (0x7014A0) and GetFireError (0x6FC0B0) ask it.
	bool IsDeployingOrUndeploying() const;

	// Slot 240 (+0x3C0): TechnoClass::GetFireError for a vehicle. A dying
	// unit (DeathFrameCounter set) is CANT (6), one whose spawns are taking
	// off is BUSY (10), one with a DirectRockerLinkedUnit ILLEGAL (5). Of
	// TechnoClass's answer, OK or FACING (2) becomes MUST_DEPLOY (11) for
	// a DeployToFire type that could deploy now (slot 313) on a cell that is
	// not ground it could build on. An OK answer is then CANT for a
	// tethered unit whose first contact is a building; ILLEGAL for a
	// healer (negative CombatDamage) unless the target is a techno that is
	// strange (slot 32) with health below Rules unknown_double_16F8; MOVING
	// (7) while it has a Destination (with a type that is not MobileFire,
	// a weapon that is not FireWhileMoving, a weapon that uses fire or spark
	// particles, or a temporal weapon at work), for a weapon not
	// FireWhileMoving a BalloonHover unit asks its locomotor instead;
	// ROTATING (4) while the unit is not firing but unknown_bool_6AF is set
	// and the projectile does not home (ROT 0); FACING (2) when the turret
	// (a Turret type) or the body faces more than 8 * 256 (16 * 256 for a
	// homing projectile) away from the target, unless the weapon is
	// OmniFire or the type a visceroid; and last the locomotor's Can_Fire,
	// when it is not OK.
	int GetFireError(AbstractClass * target, int weaponIndex, bool checkRange) override;

	// Slot 54 (+0xD8): FootClass's Unlimbo; when that worked, the turret
	// (SecondaryFacing) is turned to `facing` at once, a Cloakable unit
	// that is not in the playfield yet starts out cloaked, and the body
	// animation is set: stopped at stage 0, or, for a SmallVisceroid or
	// LargeVisceroid type, at a random stage 0 .. 29 (the scenario's
	// generator) stepping every frame.
	bool Unlimbo(CoordStruct const & coords, DirType facing) override;

	// Slot 65 (+0x104): a unit tethered to a building that is unloading
	// (its mission, current or queued, is Unload) while that building's
	// UnloadTimer is in any of its four states is not drawn (false): the
	// building shows it. Otherwise ObjectClass's body, with 0 for the
	// third argument. The first radio link of a tethered unit is read
	// unchecked in the original; a missing one counts as no building
	// here. tests/fakes.h keeps its recorder; the body is tested by its
	// qualified name.
	bool DrawIfVisible(RectangleStruct * bounds, bool force, unsigned unknown) override;

	// Slot 91 (+0x16C). Pure: UnitClass's body (0x737C90) is not
	// converted.
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override = 0;

	// Slot 245 (+0x3D4). Pure: UnitClass's body (0x7463A0) is not
	// converted.
	bool SetOwningHouse(HouseClass * house, bool announce) override = 0;

	// Slot 310 (+0x4D8). Pure: 0x7464E0 (vtable-only) is not written.
	void RemoveGunner(FootClass * gunner) override = 0;

	// Gives the unit the flag of house `index` (capture the flag): false
	// when `index` is -1 or the unit already carries one. FlagRemove takes
	// it away again. Both redraw the unit.
	bool FlagAttach(int index);
	bool FlagRemove();

	// Starts the door transition toward "closed" over the type's
	// DeployTime (the transport's door, kept in TechnoClass::UnloadTimer).
	void APCCloseDoor();

	// Starts the door transition toward "open" over the type's
	// DeployTime, unless the locomotor is moving or the flag at +0x6AF
	// (FootClass) is set.
	void APCOpenDoor();

	// A vehicle on Guard whose position is outside the usable map while
	// it counts as in the playfield leaves the game: its team is marked
	// as leaving the map, it is stunned (slot 232) and destroyed (UnInit,
	// slot 62). True when that happened.
	bool UpdateEdgeOfWorld();

	// Slot 195 (+0x30C). The entry is a jump to TechnoClass's body.
	// gamemd 0x740EE0 UnitClass::GetCrew() const
	InfantryTypeClass * GetCrew() const override { return TechnoClass::GetCrew(); }

	// Whether the unit runs `target` over on its own: a crusher (by type
	// or by veteran ability 0x11) facing something crushable within
	// [General] Crush leptons, when its owner allows automatic crushing.
	bool ShouldCrashIt(TechnoClass * target);

	// All vehicles: the DynamicVectorClass<UnitClass*> at 0x8B4108 (Items
	// at 0x8B410C, Count at 0x8B4118), bound to the generated initial
	// value.
	static DynamicVectorClass<UnitClass *> & Array;

	// (?) The palette TerrainPalette vehicles are drawn through (made by
	// 0x7473E0, freed with the scenario); null until then. Named by
	// behavior.
	static LightConvertClass * TerrainPaletteConvert; // 0xB1D140

	// (?) The screen area the pictures of TerrainPalette vehicles cover:
	// each one drawn (TechnoClass::DrawObject) grows it by its frame's
	// rectangle. Named by behavior.
	static RectangleStruct TerrainPaletteArea; // 0xB1CFC0

	// The loading path and the tests: a FootClass without owner or type.
	UnitClass() = default;

	// A vehicle of `type` for `owner` (either may be null): a new unique
	// id; listed in Array; the turret looks where the body does; a
	// locomotor of the type's class is made and linked to the unit; both
	// facings turn at the type's ROT; Ammo is the type's InitialAmmo (its
	// Ammo when that is -1), Cloakable the type's, Health and
	// EstimatedHealth its Strength; the reload timer is stamped; the
	// owner counts the unit (HouseClass::AddTracking); TechnoClass::Init
	// runs; a unit of one of the owner's country's VeteranUnits types, or
	// a Trainable non-naval one of an owner whose war factory was
	// infiltrated, starts as a veteran; a Gunner type takes weapon 0; and
	// the unit is entered in TargetIndex under its id.
	UnitClass(UnitTypeClass * type, HouseClass * owner);

	int CurrentFiringFrame = -1;     // +0x6C0
	UnitTypeClass * Type = nullptr;  // +0x6C4
	UnitClass * FollowerCar = nullptr; // +0x6C8  the vehicle that follows this one (a train's next car)
	int FlagHouseIndex = -1;         // +0x6CC  the house whose flag it carries
	bool IsFollowerCar = false;      // +0x6D0  this vehicle is another one's FollowerCar
	bool Unloading = false;          // +0x6D1
	bool IsHarvesting = false;       // +0x6D2
	bool TerrainPalette = false;     // +0x6D3
	int unknown_int_6D4 = -1;        // +0x6D4  YRpp's name
	int DeathFrameCounter = -1;      // +0x6D8
	bool Deployed = false;           // +0x6E0
	bool Deploying = false;          // +0x6E1
	bool Undeploying = false;        // +0x6E2
	int NonPassengerCount = 0;       // +0x6E4
	EBolt * ElectricBolt = nullptr;  // +0x6DC  the tesla bolt this unit owns
};
