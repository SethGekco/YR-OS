#pragma once

#include "runtime/timer.h"
#include "runtime/vectorclass.h"
#include "techno/technoclass.h"

enum class FacingType : char;
class AbstractClass;
class BuildingClass;
class BuildingTypeClass;
class LocomotionClass;
class ParasiteClass;
class TeamClass;

// A game object that moves: units, infantry, aircraft (YRpp FootClass.h),
// a TechnoClass (0x520 bytes) followed by the movement state, 0x6C0 bytes
// in all. Only the fields the converted functions touch are declared, with
// their original offsets. The vtable (0x7E8C94, 341 slots) adds 32 to
// TechnoClass's 309; the slots declared are those converted or frontier
// code calls. A slot whose body is not converted is pure here (docs/PLAN.md,
// wave 4a).
class FootClass : public TechnoClass
{
public:
	// Slot 47 (+0xBC): a foot in a tunnel (TubeIndex 0 or more) is on no
	// bridge; otherwise ObjectClass's answer.
	bool IsOnBridge(TechnoClass * docker) const override;

	// Slot 48 (+0xC0).
	// gamemd 0x41C070 FootClass::IsStandingStill() const
	bool IsStandingStill() const override { return FrozenStill; }

	// Slot 126 (+0x1F8): when TechnoClass brings the suspended mission (and
	// the last target) back, LastDestination is the destination again
	// (SetDestination, slot 288, with true).
	bool Mission_Revert() override;

	// Slots 189 and 190 (+0x2F4, +0x2F8): the field at +0x560.
	// gamemd 0x41C150 FootClass::GetLastFlightMapCoords(CellStruct *) const
	CellStruct * GetLastFlightMapCoords(CellStruct * result) const override
	{
		*result = LastFlightMapCoords;
		return result;
	}
	// gamemd 0x41C160 FootClass::SetLastFlightMapCoords(CellStruct)
	void SetLastFlightMapCoords(CellStruct cell) override { LastFlightMapCoords = cell; }

	// Slot 30 (+0x78), also the Unit and Infantry vtables' entry: the
	// layer the locomotor says the object is in (ILocomotion slot 29).
	// Ground without a locomotor, where the original raises a COM error.
	Layer InWhichLayer() const override;

	// Slot 73 (+0x124), shared with the Unit, Infantry and Aircraft
	// vtables: Change does nothing and answers true; otherwise TechnoClass's
	// Mark decides, and an object in the ground layer is then taken out of
	// its cell's object chain (Up) or put into it (Down, ChangeRedraw)
	// through MapClass::RemoveContentAt / AddContentAt.
	bool Mark(MarkType mark) override;

	// Slot 78 (+0x138): never while a magnetron holds it; otherwise
	// ObjectClass's answer.
	bool CanBeSelected() const override;

	// Slot 287 (+0x47C), YRpp TechnoClass::vt_entry_47C: stores the word
	// AbortMotion clears (YRpp unknown_5A0). MERGE: TechnoClass does not
	// declare the slot yet, so this is a plain method.
	// gamemd 0x4D94A0 FootClass::vt_entry_47C(AbstractClass *) (?)
	void vt_entry_47C(AbstractClass * value) override { unknown_5A0 = value; }

	// Slot 316 (+0x4F0), YRpp vt_entry_4F0: the position to aim at, a copy
	// of GetTargetCoords (slot 41).
	virtual CoordStruct * vt_entry_4F0(CoordStruct * result);

	// Slot 85 (+0x154). Pure: FootClass's body (0x4DEAE0) damages an
	// Organic type through ReceiveDamage (slot 91) and ejects a parasite
	// (ParasiteClass::ExitUnit, 0x62A4A0), neither converted.
	void IronCurtain(int duration, HouseClass * source, bool forceShield) override = 0;

	// Slot 101 (+0x194). Pure: FootClass's body (0x4D8FB0, 678 bytes) is
	// not converted.
	RadioCommand ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data) override = 0;

	// Slot 232 (+0x3A0). Pure: FootClass's body (0x4D5660, 44 bytes; also
	// Unit, Infantry and Aircraft's entry) calls TechnoClass's (0x6FCD40),
	// which is not converted.
	void Stun() override = 0;

	// Slot 247 (+0x3DC). Pure: FootClass's body (0x4DEBB0, 434 bytes; also
	// Unit, Infantry and Aircraft's entry) needs TagClass::RaiseEvent
	// (0x6E53A0), not converted.
	bool Crash(ObjectClass * killer) override = 0;

	// Slots 55 and 62 (+0xDC, +0xF8). Pure: FootClass's bodies (0x4D9720,
	// 0x4DE5D0; also Unit, Infantry and Aircraft's entries) are not
	// converted.
	void Disappear(bool permanently) override = 0;
	void UnInit() override = 0;

	// Slot 288 (+0x480). Pure: FootClass's body (0x4D94B0, 612 bytes) is not
	// converted.
	void SetDestination(AbstractClass * destination, bool unknown) override = 0;

	// Slot 292 (+0x490). Pure: FootClass's body (0x4DF510, 726 bytes; also
	// Unit, Infantry and Aircraft's entry) is not converted.
	bool ForceCreate(CoordStruct & coord, unsigned unknown) override = 0;

	// Slot 309 (+0x4D4): a gunner boarded. Nothing here.
	// gamemd 0x4DE750 FootClass::ReceiveGunner(FootClass *)
	virtual void ReceiveGunner(FootClass * gunner) { (void)gunner; }

	// Slot 310 (+0x4D8): a gunner left. Nothing here.
	// gamemd 0x4DE760 FootClass::RemoveGunner(FootClass *)
	virtual void RemoveGunner(FootClass * gunner) { (void)gunner; }

	// Slot 313 (+0x4E4). YRpp: CanDeployNow.
	// gamemd 0x41C060 FootClass::CanDeployNow() const
	virtual bool CanDeployNow() const { return false; }

	// Slot 317 (+0x4F4), YRpp's name: a hunting foot forgets its target and
	// destination (named by behavior: it ends a hunt).
	virtual void vt_entry_4F4();

	// Slot 318 (+0x4F8), YRpp's name.
	// gamemd 0x41C080 FootClass::vt_entry_4F8() const
	virtual bool vt_entry_4F8() const { return false; }

	// Slot 319 (+0x4FC): tells the locomotor to head for `coords`; whether
	// it is then moving.
	virtual bool MoveTo(CoordStruct const * coords);

	// Slot 320 (+0x500): tells the locomotor to stop.
	virtual void StopMoving();

	// Slots 325..328 (+0x514..+0x520). Nothing here; InfantryClass
	// overrides them.
	// gamemd 0x41C0F0 FootClass::GoBerzerk()
	virtual void GoBerzerk() {}
	// gamemd 0x41C100 FootClass::Panic()
	virtual void Panic() {}
	// gamemd 0x41C110 FootClass::UnPanic()
	virtual void UnPanic() {}
	// gamemd 0x41C120 FootClass::PlayIdleAnim(int)
	virtual void PlayIdleAnim(int animNumber) { (void)animNumber; }

	// Slot 329 (+0x524), YRpp's name.
	// gamemd 0x4D9C00 FootClass::vt_entry_524() const
	virtual int vt_entry_524() const { return 0; }

	// Slot 331 (+0x52C). Pure: FootClass's body (0x4DEE80) is not converted.
	virtual BuildingClass * FindCloserDockBuilding(BuildingTypeClass * type, int unknown2, int unknown3, int * distance) const = 0;

	// Slot 332 (+0x530): FindCloserDockBuilding with no distance to beat.
	virtual BuildingClass * FindNearestDockBuilding(BuildingTypeClass * type, int unknown2, int unknown3) const;

	// Slot 333 (+0x534). FootClass's body is `ret 8`: nothing crushed. The
	// register that carries the answer is left as it was; false here.
	// gamemd 0x41C130 FootClass::TryCrushCell(CellStruct const &, bool)
	virtual bool TryCrushCell(CellStruct const & cell, bool warn) { (void)cell; (void)warn; return false; }

	// Slot 334 (+0x538): the type's Speed (slot 227) times the owner
	// country's speed multiplier for the type times SpeedMultiplier,
	// truncated; times [General] VeteranSpeed for a FASTER veteran,
	// truncated; times SpeedPercentage, truncated; halved (toward zero)
	// for a vehicle carrying a flag. Converted from the disassembly: the
	// pseudocode drops the x87 arithmetic.
	virtual int GetCurrentSpeed() const;

	// Slot 336 (+0x540), YRpp's name: ret 4.
	// gamemd 0x41C140 FootClass::vt_entry_540(int)
	virtual void vt_entry_540(int unknown) { (void)unknown; }

	// Slot 337 (+0x544): SpeedPercentage clamped to [0, 1] (a NaN gives 0).
	virtual void SetSpeedPercentage(double percentage);

	// Slots 338 and 339 (+0x548, +0x54C), YRpp's names: bare returns.
	// gamemd 0x4DBA30 FootClass::vt_entry_548()
	virtual void vt_entry_548() {}
	// gamemd 0x4DBA40 FootClass::vt_entry_54C()
	virtual void vt_entry_54C() {}

	// Slots of ObjectClass's and TechnoClass's vtables that
	// src/object/objectclass.h and src/techno/technoclass.h do not declare
	// yet; plain methods here (MERGE).
	//
	// Slots 49 and 50 (+0xC4, +0xC8): the Disguised flag, whoever asks.
	// gamemd 0x41C010 FootClass::IsDisguised() const
	bool IsDisguised() const override { return Disguised; }
	// gamemd 0x41C020 FootClass::IsDisguisedAs(HouseClass *) const
	bool IsDisguisedAs(HouseClass * target) const override { (void)target; return Disguised; }
	// Slot 107 (+0x1AC): what the locomotor says of entering `destination`
	// (its Can_Enter_Cell), but only when `alt` is set; 0 otherwise.
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override;
	// Slot 164 (+0x290): in a team.
	// gamemd 0x41C050 FootClass::BelongsToATeam() const
	bool BelongsToATeam() const { return Team != nullptr; }
	// Slot 188 (+0x2F0): the locomotor's Z gradient, Ground (2) without one.
	int GetZGradient() const;
	// Slot 224 (+0x380): the paralysis timer still runs.
	bool IsParalyzed() const override;
	// Slot 284 (+0x470).
	// gamemd 0x41C030 FootClass::ClearDisguise()
	void ClearDisguise() { Disguised = false; }
	// Slot 298 (+0x4A8): no mega mission, no destination or target for it.
	void ClearMegaMissionData() override;
	// Slots 299..302 (+0x4AC..+0x4B8).
	bool HaveMegaMission() const override;
	bool HaveAttackMoveTarget() const override;
	Mission GetMegaMission() const override;
	// The mega destination's position, else the mega target's, else
	// (-1, -1, -1).
	CoordStruct * GetAttackMoveCoords(CoordStruct * result) const override;
	// Slot 305 (+0x4C4).
	bool MegaMissionIsAttackMove() const override;
	// Slot 306 (+0x4C8): resumes the mega mission: Move to the mega
	// destination, or Attack on the mega target; with neither, clears it.
	bool ContinueMegaMission() override;
	// Slot 308 (+0x4D0): an attack-move that lost its fight target (or
	// whose foot fell back to Guard) continues; otherwise it is cleared.
	bool RefreshMegaMission() override;

	// Whether `house` may take this object into a new team: it is the
	// owner's, the object is on the map, in no team, on a mission teams may
	// recruit from (MissionClass::IsRecruitableMission) and marked
	// recruitable (RecruitableA).
	bool CanBeRecruited(HouseClass const * house) const;

	// Drops the destination and the word before it (?); the locomotor is
	// not told.
	void AbortMotion();

	// Empties the queue of destinations.
	void ClearNavigationList();

	// Whether another jumpjet occupies this object's cell. (The name is
	// YRpp's; the answer is true when the cell is taken, quirk kept.)
	bool Jumpjet_LocationClear() const;

	// Records `cell` as the cell this jumpjet occupies, first releasing the
	// old cell's Jumpjet slot when it points here (unless the new cell is
	// the no-cell value).
	void Jumpjet_OccupyCell(CellStruct cell);

	// Takes the first passenger out; when the type has a Gunner and no
	// passenger is left, the gunner is removed (through the vtable).
	FootClass * RemoveFirstPassenger();

	// Appends `target` to the destinations to visit (itself as the target
	// with a queue already started marks the queue as looping instead);
	// then an idle guard that is not inside a weapons factory enters idle
	// mode.
	void QueueNavigationList(AbstractClass * target);

	// With no destination, looks for ore within `range` cells: true when
	// the foot already stands on the cell found; otherwise the cell (when
	// one was found) becomes the destination and the answer is false.
	bool MoveToTiberium(int range, bool unknown);

	CellStruct LastMapCoords{};             // +0x55C  the cell the foot last occupied (its threat is taken off that cell)
	CellStruct LastFlightMapCoords{};       // +0x560  the cell the aircraft tracker last saw
	CellStruct CurrentJumpjetMapCoords{};   // +0x564  the cell this jumpjet occupies
	double SpeedPercentage = 0.0;           // +0x578
	double SpeedMultiplier = 0.0;           // +0x580
	AbstractClass * unknown_5A0 = nullptr;      // +0x5A0  YRpp: unknown_5A0
	AbstractClass * Destination = nullptr;      // +0x5A4
	AbstractClass * LastDestination = nullptr;  // +0x5A8
	DynamicVectorClass<AbstractClass *> NavQueue; // +0x5AC  the destinations to visit in turn
	Mission MegaMission = Mission::None;    // +0x5C4  AttackMove or None
	AbstractClass * MegaDestination = nullptr; // +0x5C8  the attack-move's cell
	AbstractClass * MegaTarget = nullptr;   // +0x5CC  the attack-move's object
	bool AttackMoveTargetHeld = false;      // +0x5D1  YRpp: HaveAttackMoveTarget (renamed for the slot of that name): fighting on the way
	TeamClass * Team = nullptr;             // +0x5D4
	FootClass * NextTeamMember = nullptr;   // +0x5D8  the team's members are a list threaded through them
	LocomotionClass * Locomotor = nullptr;  // +0x674  YRpp: ILocomotionPtr
	signed char TubeIndex = -1;             // +0x684  the tunnel the foot is in; -1 (the constructor's value, 0x4D338F) for none
	bool IsScanLimited = false;             // +0x688
	bool IsInitiated = false;               // +0x689  a fully joined member of its team
	FootClass * ParasiteEatingMe = nullptr; // +0x694  the terror drone or squid inside this object
	ParasiteClass * ParasiteImUsing = nullptr; // +0x69C  this object's own parasite half
	CDTimerClass ParalysisTimer;            // +0x6A0  for a squid's victim
	bool IsAttackedByLocomotor = false;     // +0x6AD  held by a magnetron
	bool IsLetGoByLocomotor = false;        // +0x6AE  dropped by a magnetron: falling, landing or on the ground
	bool unknown_bool_6AF = false;          // +0x6AF  YRpp's name
	bool NavQueueLoops = false;             // +0x6B1  YRpp: unknown_bool_6B1; set when the queue is told to end at the foot itself
	bool FrozenStill = false;               // +0x6B6  frozen in place (magnetron, warping)
	bool unknown_bool_6B8 = false;          // +0x6B8  YRpp's name; TeamClass::LiberateMember sets it
};

// (?) The cell value Jumpjet_OccupyCell treats as "no cell", and the one
// ScanForTiberium answers when it finds nothing (MoveToTiberium): a
// CellStruct global at 0x8B3D88 in uninitialized storage, so (0, 0) until
// the function at 0x4DD890 (not converted) writes it. Named by behavior.
extern CellStruct Jumpjet_NoCell;
