#pragma once

#include "runtime/timer.h"
#include "techno/veterancystruct.h"

class AbstractClass;
class CaptureManagerClass;
class HouseClass;
class PlanningTokenClass;
class TechnoTypeClass;
struct WeaponStruct;

// The recoil of a turret or barrel when its weapon fires: compress, hold,
// recover. Names from YRpp's TechnoClass.h (RecoilData); converted from
// gamemd 0x70ECE0 / 0x70ED10.
struct RecoilData
{
	enum : int
	{
		Inactive = 0,
		Compressing = 1,
		Holding = 2,
		Recovering = 3,
	};

	// Starts a recoil when Travel is set: TravelPerFrame = Travel over the
	// compress frames (at least one).
	void Fire();

	// One frame: moves by TravelPerFrame, counts the frames down and steps
	// through the states; recovering moves back at the same rate over the
	// recover frames.
	void Update();

	int Travel;           // +0x00 YRpp: Turret.Travel, pixels
	int CompressFrames;   // +0x04
	int RecoverFrames;    // +0x08
	int HoldFrames;       // +0x0C
	float TravelPerFrame; // +0x10
	float TravelSoFar;    // +0x14
	int State;            // +0x18 YRpp RecoilState
	int TravelFramesLeft; // +0x1C
};
static_assert(sizeof(RecoilData) == 0x20);

// A unit, building, aircraft or infantry. Names from YRpp's TechnoClass.h
// (sizeof 0x520 there; PlanningToken is the third field from the end).
// MERGE: the base classes (RadioClass, MissionClass, ObjectClass,
// AbstractClass) belong to the 0x401000-0x5fffff conversion; only the fields
// the converted methods touch are declared, and only the virtuals they
// call, by their vtable offset. The real vtable has 300-odd slots;
// GetTechnoType is slot 33 (+0x84), GetWeapon slot 254 (+0x3F8).
class TechnoClass
{
public:
	virtual ~TechnoClass() = default;

	// The type this object is an instance of.
	virtual TechnoTypeClass * GetTechnoType() const = 0;  // vtable +0x84

	// Weapon slot `index` of this object (the type's, or elite, weapon).
	virtual WeaponStruct * GetWeapon(int index) = 0;      // vtable +0x3F8

	void SetArchiveTarget(AbstractClass * target);

	// (?) Accessors for PlanningToken, named by behavior; YRpp names only the
	// field. Used by the waypoint-planning code at 0x6385C0 / 0x6386E0.
	PlanningTokenClass * GetPlanningToken() const;
	void SetPlanningToken(PlanningTokenClass * token);

	// Whether a veteran or elite ability applies: veterans have the type's
	// VeteranAbilities, elites both lists. The ability index is not checked.
	bool HasAbility(int ability) const;

	// The weapon the turret shows: the current weapon on a multi-turret type,
	// otherwise weapon 0.
	WeaponStruct * GetTurretWeapon();

	// Damage plus AmbientDamage of weapon `which`; with -1, of the current
	// weapon on a multi-turret non-gattling type, otherwise the average of
	// weapons 0 and 1 that exist.
	int CombatDamage(int which);

	// The ArrayIndex of the house this object answers to: the player at this
	// computer's when the owner is under their control, else the owner's.
	int GetControllingHouse() const;

	// The house that made this object: while mind-controlled, what the
	// controller's capture manager recorded; else the house it was owned
	// by before a house-level mind control; else the owner.
	HouseClass * GetOriginalOwner() const;

	// Mind-controlled by an object, or marked as controlled by one.
	bool IsMindControlled() const;

	// Whether the targeting timer has run out (or never ran).
	bool TargetingTimerFinished() const;

	// Gattling stage and value; negative values are ignored.
	void SetCurrentWeaponStage(int stage);
	// (?) YRpp: sub_70DE00; sets GattlingValue, named by behavior.
	void SetGattlingValue(int value);

	// Iron Curtain / force shield tint: `intensity` scaled by a per-stage
	// curve over the tint timer, capped at 2000; stages outside 1..9 return
	// it unchanged.
	int GetInvulnerabilityTintIntensity(int intensity) const;

	// The same for the airstrike (laser target) tint, stages 1..9.
	int GetAirstrikeTintIntensity(int intensity) const;

	// Both tints: the airstrike curve applied to the invulnerability one.
	int GetEffectTintIntensity(int intensity) const;

	// DisguiseAs (0x70E280) waits for vtable slot +0x49C (YRpp
	// RadarTrackingFlash; 0x70CCF0 has no pseudocode and calls
	// RadarClass::RefreshCrd), see docs/PLAN.md.

	// Whether something drains this object (YRpp lists this as
	// BuildingClass::IsBeingDrained; it reads only this field).
	bool IsBeingDrained() const;

	// Whether the object is switched off (YRpp lists this as
	// UnitClass::IsDeactivated; it reads only this field).
	bool IsDeactivated() const;

	// Forgets `techno` in the two sidebar tab object slots; null forgets
	// both. A member function called on a null `this` in the executable,
	// so a static here.
	static void ClearSidebarTabObject(TechnoClass * techno);

	// (?) The two objects the sidebar's tabs follow, globals at 0xB0FE5C and
	// 0xB0FE60; named by behavior after YRpp's ClearSidebarTabObject.
	static TechnoClass * SidebarTabObjects[2];

	int CurrentWeaponNumber;        // +0x138
	int CurrentGattlingStage;       // +0x140
	int GattlingValue;              // +0x144
	VeterancyStruct Veterancy;      // +0x150
	CDTimerClass TargetingTimer;    // +0x180
	CDTimerClass IronTintTimer;     // +0x198
	int IronTintStage;              // +0x1A4
	CDTimerClass AirstrikeTintTimer; // +0x1B4
	int AirstrikeTintStage;         // +0x1C0
	bool Deactivated;               // +0x1C8
	TechnoClass * DrainingMe;       // +0x1D0
	bool Disguised;                 // +0x1D8
	int DisguiseCreationFrame;      // +0x1DC
	AbstractClass * ArchiveTarget;  // +0x218
	HouseClass * Owner;             // +0x21C
	CaptureManagerClass * CaptureManager;    // +0x2BC
	TechnoClass * MindControlledBy; // +0x2C0
	bool MindControlledByAUnit;     // +0x2C4
	HouseClass * MindControlledByHouse;      // +0x2CC
	HouseClass * OriginallyOwnedByHouse;     // +0x2E0
	PlanningTokenClass * PlanningToken;   // +0x514
};
