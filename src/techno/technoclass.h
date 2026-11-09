#pragma once

#include "runtime/timer.h"
#include "stage/stageclass.h"
#include "techno/passengersclass.h"
#include "techno/radioclass.h"
#include "techno/veterancystruct.h"

class AbstractClass;
class CaptureManagerClass;
class HouseClass;
class PlanningTokenClass;
class TechnoTypeClass;
class TemporalClass;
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

// A unit, building, aircraft or infantry: a RadioClass (0xF0 bytes) followed
// by the combat state, 0x520 bytes in all. Names and offsets from YRpp's
// TechnoClass.h; only the fields the converted methods touch are declared.
// The vtable (0x7F4960, 309 slots) adds 148 to RadioClass's 161; the slots
// declared are those converted or frontier code calls, in vtable order with
// their offsets. Destroyed (+0x3B8) and ForceCreate (+0x490) hold the
// return-zero stub 0x4C9150 in TechnoClass's vtable (pure in the
// executable) and are not declared yet. A slot whose body is not converted
// is pure here (docs/PLAN.md, wave 4a).
class TechnoClass : public RadioClass
{
public:
	// Slot 15 (+0x3C). 0x6F9DC0 is vtable-only: mov eax, [ecx+0x21C].
	HouseClass * GetOwningHouse() const override { return Owner; }

	// Slot 33 (+0x84). 0x6F3270 is vtable-only: a jump through slot 34, so
	// the type the concrete class answers.
	TechnoTypeClass * GetTechnoType() const override;

	// Slot 37 (+0x94): a building whose type is Repairable and whose health
	// is not full.
	bool CanBeRepaired() const override;

	// Slot 44 (+0xB0). Pure: TechnoClass's body (0x6F3AD0, 653 bytes) is not
	// converted.
	CoordStruct * GetFLH(CoordStruct * result, int weaponIndex, CoordStruct base) const override = 0;

	// Slot 63 (+0xFC). 0x703850 is vtable-only: Uncloak(false).
	void Reveal() override;

	// Slot 73 (+0x124): ObjectClass's Mark; when it did something and the
	// object is tethered, the first radio link is asked to redraw.
	bool Mark(MarkType mark) override;

	// Slot 101 (+0x194). Pure: TechnoClass's body (0x6F4AB0, 938 bytes)
	// needs HouseClass::TakeMoney (0x4F9790), ParasiteClass::ExitUnit
	// (0x62A4A0) and ObjectClass::UnInit (slot 62), none converted. The
	// concrete classes' own bodies (Aircraft 0x4190B0, Building 0x43C2D0,
	// Foot 0x4D8FB0, Unit 0x737430) are not converted either.
	RadioCommand ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data) override = 0;

	// Slot 85 (+0x154), ObjectClass's slot (objectclass.h does not declare
	// it yet, so it is a new virtual here): puts the object under the iron
	// curtain (or the force shield) for `duration` frames and restarts the
	// tint. `source` is not read. YRpp declares a DamageState result the
	// pseudocode does not show. BuildingClass's override drops a planted
	// C4 first; FootClass's (0x4DEAE0) and InfantryClass's (0x522600) are
	// not converted (they need ReceiveDamage, slot 91) and are pure there.
	virtual void IronCurtain(int duration, HouseClass * source, bool forceShield);

	// Slot 88 (+0x160). 0x41BF40 is vtable-only: frames left on the iron
	// curtain timer.
	bool IsIronCurtained() const override;

	// Slot 117 (+0x1D4). 0x70C5B0 is vtable-only: mov al, [ecx+0x270].
	bool IsBeingWarpedOut() const override { return BeingWarpedOut; }

	// Slots 118 and 119 (+0x1D8, +0x1DC), ObjectClass's slots (new virtuals
	// here, see IronCurtain): phasing back in after a chrono jump; warping
	// something out with a temporal weapon that has a target.
	virtual bool IsWarpingIn() const;
	virtual bool IsWarpingSomethingOut() const;

	// Slot 161 (+0x284). 0x41BEE0 is vtable-only: xor al, al.
	virtual bool IsUnitFactory() const { return false; }

	// Slot 171 (+0x2AC): the turret weapon exists and has a type.
	// BuildingClass also counts a firing garrison.
	virtual bool IsArmed() const;

	// Slot 172 (+0x2B0), YRpp's name. Pure: the body (0x70C620, vtable-only)
	// compares the object's cell with the tactical view through code that
	// is not converted.
	virtual bool vt_entry_2B0() const = 0;

	// Slot 176 (+0x2C0): the threat this object poses: the type's
	// ThreatPosed; a garrisoned building's occupants times [General]
	// ThreatPerOccupant, or the ThreatPosed of the unit in a bunker; 0
	// without a type. No class overrides it.
	virtual int GetThreatValue() const;

	// Slot 185 (+0x2E4): the weapon to use against `target`. Pure: the body
	// (0x6F3330, 1,254 bytes) is not converted.
	virtual int SelectWeapon(AbstractClass * target) const = 0;

	// Slot 186 (+0x2E8): which weapon the type's NavalTargeting picks
	// against `target` (0 primary, 1 secondary, -1 none), from whether the
	// target is Underwater, Organic, Unnatural, its SpeedType and (for
	// Underwater_Never) whether it is cloaked; -1 for a non-techno.
	virtual int SelectNavalTargeting(AbstractClass * target) const;

	// Slot 189 (+0x2F4). 0x459DB0 is vtable-only: copies the CellStruct at
	// 0x89C818, storage nothing initializes, so (0, 0). FootClass keeps a
	// real one.
	virtual CellStruct * GetLastFlightMapCoords(CellStruct * result) const;

	// Slot 190 (+0x2F8). 0x459DC0 is vtable-only: ret 4 (nothing kept).
	virtual void SetLastFlightMapCoords(CellStruct cell) { (void)cell; }

	// Slot 204 (+0x330). 0x41BF30 answers false; InfantryClass answers its
	// type's Engineer.
	virtual bool IsEngineer() const;

	// Slot 206 (+0x338): the nearest ore cell within `range`. Pure: the body
	// (0x70F8F0) has no pseudocode and is not written.
	virtual CellStruct * ScanForTiberium(CellStruct * result, int range, int unknown) const = 0;

	// Slot 242 (+0x3C8). Pure: TechnoClass's body (0x6FCDB0) is not
	// converted.
	virtual void SetTarget(AbstractClass * target) = 0;

	// Slot 244 (+0x3D0): drops destination, target and archive target and
	// forces the Guard mission.
	virtual void Guard();

	// Slot 253 (+0x3F4): the weapon the turret shows: the current weapon on
	// a multi-turret type, otherwise weapon 0. No class overrides it.
	virtual WeaponStruct * GetTurretWeapon();

	// Slot 254 (+0x3F8): weapon slot `index` of this object: the elite
	// weapon of an elite when the type has one there, else the normal one;
	// -1 gives null.
	virtual WeaponStruct * GetWeapon(int index);

	// Slot 256 (+0x400). 0x41BFB0 answers false; BuildingClass overrides it.
	virtual bool CanOccupyFire() const;

	// Slot 258 (+0x408). 0x41BFD0 is vtable-only: xor eax, eax.
	virtual int GetOccupantCount() const { return 0; }

	// Slot 268 (+0x430): not phasing in (slot 118 negated). No class
	// overrides it.
	virtual bool IsNotWarpingIn() const;

	// Slot 279 (+0x45C). Pure: the body (0x7036C0) has no pseudocode and is
	// not written.
	virtual void Uncloak(bool playSound) = 0;

	// Slot 288 (+0x480). TechnoClass's own body (0x709A30) does nothing;
	// FootClass and BuildingClass override it.
	virtual void SetDestination(AbstractClass * destination, bool unknown);

	// Slot 289 (+0x484). Pure: the body (0x709A40) lets the temporal
	// weapon's target go (TemporalClass::LetGo, converted) and, unless the
	// mega mission resumes, steps the planning waypoints through
	// TryNextPlanningTokenNode (0x6385C0), which is not converted.
	virtual bool EnterIdleMode(bool initial, bool unused) = 0;

	// Slot 295 (+0x49C). Pure: the body (0x70CCF0, vtable-only) calls
	// RadarClass::RefreshCrd, not converted.
	virtual void RadarTrackingFlash() = 0;

	// Slot 308 (+0x4D0). 0x70F110 answers false; FootClass overrides it.
	virtual bool RefreshMegaMission();

	// Slot 227 (+0x38C): the type's Speed, 0 without a type. No class
	// overrides it.
	virtual int GetDefaultSpeed() const;

	void SetArchiveTarget(AbstractClass * target);

	// Starts the reload timer when ammunition is missing: EmptyReload when
	// the magazine is empty and the type has one, otherwise Reload plus
	// ReloadIncrement times the square of the ammo count in PipWrap units
	// (one unit when PipWrap is 0).
	void StartReloading();

	// (?) The type's HasMultipleTurrets; Ghidra's FUN_0070DC60, named by
	// behavior.
	bool HasMultipleTurrets() const;

	// (?) Accessors for PlanningToken, named by behavior; YRpp names only the
	// field. Used by the waypoint-planning code at 0x6385C0 / 0x6386E0.
	PlanningTokenClass * GetPlanningToken() const;
	void SetPlanningToken(PlanningTokenClass * token);

	// Whether a veteran or elite ability applies: veterans have the type's
	// VeteranAbilities, elites both lists. The ability index is not checked.
	bool HasAbility(int ability) const;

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

	// Puts on a disguise (the target is only tested for null here; YRpp
	// declares a DWORD result the pseudocode does not show) and flashes the
	// radar tracking.
	void DisguiseAs(AbstractClass * target);

	// A passenger left an open-topped transport: it is no longer marked as
	// riding one. Reads nothing of `this`.
	void ExitedOpenTopped(TechnoClass * passenger) const;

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

	// Items and Count of the DynamicVectorClass<TechnoClass*>
	// TechnoClass::Array at 0x8B3DC0 (MERGE when the vector exists).
	static TechnoClass ** ArrayItems;  // 0x8B3DC4
	static int ArrayCount;             // 0x8B3DD0

	PassengersClass Passengers;              // +0x114
	TechnoClass * Transporter = nullptr;     // +0x11C  the transport carrying this object
	int CurrentWeaponNumber = 0;             // +0x138
	int CurrentGattlingStage = 0;            // +0x140
	int GattlingValue = 0;                   // +0x144
	VeterancyStruct Veterancy{};             // +0x150
	CDTimerClass TargetingTimer;             // +0x180
	CDTimerClass IronCurtainTimer;           // +0x18C
	CDTimerClass IronTintTimer;              // +0x198
	int IronTintStage = 0;                   // +0x1A4
	CDTimerClass AirstrikeTintTimer;         // +0x1B4
	int AirstrikeTintStage = 0;              // +0x1C0
	int ForceShielded = 0;                   // +0x1C4  0 or 1 (an int in the executable): under a force shield, not the iron curtain
	bool Deactivated = false;                // +0x1C8
	TechnoClass * DrainingMe = nullptr;      // +0x1D0
	bool Disguised = false;                  // +0x1D8
	int DisguiseCreationFrame = 0;           // +0x1DC
	CDTimerClass ReloadTimer;                // +0x1FC
	Point2D RadarPosition{};                 // +0x208
	AbstractClass * ArchiveTarget = nullptr; // +0x218
	HouseClass * Owner = nullptr;            // +0x21C
	int CloakState = 0;                      // +0x220  YRpp CloakState: 0 uncloaked, 1 cloaking, 2 cloaked, 3 uncloaking
	StageClass CloakProgress;                // +0x224
	bool BeingWarpedOut = false;             // +0x270  being warped out by a chrono legionnaire
	bool WarpingOut = false;                 // +0x271  phasing in after a chrono jump
	TemporalClass * TemporalImUsing = nullptr;     // +0x274  this object's temporal weapon at work
	TemporalClass * TemporalTargetingMe = nullptr; // +0x278  the temporal weapon warping this object
	bool Uncrushable = false;                // +0x2A4  DeployedCrushable logic sets it
	AbstractClass * Target = nullptr;        // +0x2B4
	AbstractClass * LastTarget = nullptr;    // +0x2B8
	CaptureManagerClass * CaptureManager = nullptr; // +0x2BC
	TechnoClass * MindControlledBy = nullptr;       // +0x2C0
	bool MindControlledByAUnit = false;             // +0x2C4
	HouseClass * MindControlledByHouse = nullptr;   // +0x2CC
	HouseClass * OriginallyOwnedByHouse = nullptr;  // +0x2E0
	TechnoClass * BunkerLinkedItem = nullptr;       // +0x2E4  the bunker this unit is in, or the unit in this bunker
	int Ammo = 0;                                   // +0x2FC
	bool IsTether = false;                          // +0x418  tethered to a radio link (docking, loading)
	bool IsAlternativeTether = false;               // +0x419
	bool IsCrashing = false;                        // +0x425
	bool WasCrashingAlready = false;                // +0x426
	bool IsBeingManipulated = false;                // +0x427  by a locomotor (magnetron)
	TechnoClass * BeingManipulatedBy = nullptr;     // +0x428
	HouseClass * ChronoWarpedByHouse = nullptr;     // +0x42C
	PlanningTokenClass * PlanningToken = nullptr;   // +0x514
};
