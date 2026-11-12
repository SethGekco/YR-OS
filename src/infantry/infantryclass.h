#pragma once

#include "foot/footclass.h"

class InfantryTypeClass;

// A soldier (YRpp InfantryClass.h): a FootClass (0x6C0 bytes) followed by
// the infantry state. Only the type is declared (MERGE: InfantryClass vtable
// and fields; the vtable at 0x7EB058 has 343 slots, two of its own). A slot
// whose body is not converted is pure here (docs/PLAN.md, wave 4a).
// The animation sequences of an infantry (YRpp Sequence).
enum class Sequence : int
{
	Nothing = -1,
	Ready = 0,
	Guard = 1,
	Prone = 2,
	Walk = 3,
	FireUp = 4,
	Down = 5,
	Crawl = 6,
	Up = 7,
	FireProne = 8,
	Idle1 = 9,
	Idle2 = 10,
	Die1 = 11,
	Die2 = 12,
	Die3 = 13,
	Die4 = 14,
	Die5 = 15,
	Tread = 16,
	Swim = 17,
	WetIdle1 = 18,
	WetIdle2 = 19,
	WetDie1 = 20,
	WetDie2 = 21,
	WetAttack = 22,
	Hover = 23,
	Fly = 24,
	Tumble = 25,
	FireFly = 26,
	Deploy = 27,
	Deployed = 28,
	DeployedFire = 29,
	DeployedIdle = 30,
	Undeploy = 31,
	Cheer = 32,
	Paradrop = 33,
	AirDeathStart = 34,
	AirDeathFalling = 35,
	AirDeathFinish = 36,
	Panic = 37,
	Shovel = 38,
	Carry = 39,
	SecondaryFire = 40,
	SecondaryProne = 41,
};

class InfantryClass : public FootClass
{
public:
	// Whether the sequence playing is one of the deaths: Die1..Die5,
	// WetDie1, WetDie2 or the three AirDeath ones. Named by behavior.
	bool IsDying() const;

	// gamemd 0x523340 InfantryClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Infantry; }

	// Slot 12 (+0x30): the object's size in the executable (0x6F0).
	// gamemd 0x5232F0 InfantryClass::Size() const
	int Size() const override { return 0x6F0; }

	// Slot 61 (+0xF4): clears this infantry's sub-cell bit (CellClass::
	// OccupationBitOfPosition) from the cell under `coords`: the ground's
	// bits below the bridge height over the ground, else the bridge's;
	// when none of the three outer positions (bits 2..4) is left, the
	// cell forgets the infantry's owner. The byte-sized stores of the
	// original touch only the low byte of the flags.
	void UnmarkAllOccupationBits(CoordStruct const & coords) override;

	// Slot 85 (+0x154). Pure: InfantryClass's body (0x522600) damages the
	// infantry through ReceiveDamage (slot 91), not converted.
	void IronCurtain(int duration, HouseClass * source, bool forceShield) override = 0;

	// Slot 204 (+0x330): the type's Engineer flag.
	bool IsEngineer() const override;

	// Slot 34 (+0x88): the type.
	ObjectTypeClass * GetType() const override;

	// Slot 36 (+0x90). Pure: InfantryClass's body (0x51F2C0) is not
	// converted.
	WideChar const * GetUIName() const override = 0;

	// Slot 128 (+0x200). Pure: 0x521B60 is not converted.
	bool ReadyToNextMission() const override = 0;

	// Slot 242 (+0x3C8). For a new target a living infantry stops firing
	// and goes back to its rest sequence (PlayAnim, slot 342: Deployed
	// when it plays one of the four deployed sequences, Prone when
	// Crawling, else Ready), and the rocker link (DirectRockerLinkedUnit)
	// is cut on both sides. Then, unless it is deployed with a type that
	// does not DeployFire: the next step of the path is dropped,
	// TechnoClass's body takes the target, and an Infiltrate type with no
	// destination is sent into a building it may enter (SetDestination,
	// slot 288, with true): an Agent into a Spyable one, anyone else into
	// a Capturable one. unknown_bool_68E is cleared at the end. A
	// deployed infantry that does not DeployFire keeps its target.
	void SetTarget(AbstractClass * target) override;

	// Slot 341 (+0x554), the first of InfantryClass's own (YRpp
	// IsDeployed): a Deployer type playing Deploy, Deployed, DeployedFire
	// or DeployedIdle.
	virtual bool IsDeployed() const;

	// Slot 342 (+0x558), the second (YRpp PlayAnim): starts sequence
	// `index` and answers whether it did. Not for no sequence (-1), one
	// the type's art has no frames for, anything while a paradrop is
	// still falling, or Down for a type that does not crawl. The sequence
	// asked for is replaced on the way: Walk by Carry for a slave whose
	// load is full; the swimming sequences for an amphibious type
	// (MovementZone 3) on water or beach and off a bridge (Walk and Crawl
	// by Swim, Prone and Ready by Tread, Idle1/2 by WetIdle1/2, Die1/2 by
	// WetDie1/2, FireUp and FireProne by WetAttack), with the type's
	// LeaveWaterSound or EnterWaterSound played when that state changed
	// since the last call; Ready by Hover in the air (off a bridge, a
	// type with Hover frames); Walk by Panic with 200 or more frames of
	// panic left. Nothing happens when the result is the sequence already
	// playing, or when the one playing may not be interrupted
	// (SequenceControls) and `force` is off. Deploy and Undeploy play the
	// type's DeploySound / UndeploySound. Then the animation is restarted
	// at the sequence's rate (the idle, hover and cheer sequences scale
	// theirs by the game speed setting) from frame 0, or with
	// `randomStartFrame` from a random frame of the sequence (the
	// scenario's generator); an infantry with no health left stops its
	// locomotor (slot 320); Down sets Crawling, Up and Deploy clear it.
	// The sequence index is not checked against the 42 there are.
	virtual bool PlayAnim(Sequence index, bool force, bool randomStartFrame);

	// Slot 54 (+0xD8): an infantry put at the ground's height is first
	// moved to a free sub-position of its cell (FindInfantrySubposition;
	// the position's own spot whatever stands there while a scenario is
	// being set up or the cell lies outside the usable map) and stays in
	// limbo when the cell has none; then FootClass's Unlimbo. A type
	// without Sight is not marked as discovered by the player; at or
	// below bridge height over the ground it takes its sub-cell bit (slot
	// 60); the water state (unknown_int_6E8) becomes 2, neither land nor
	// water, so the next PlayAnim plays no splash.
	bool Unlimbo(CoordStruct const & coords, DirType facing) override;

	// Slot 53 (+0xD4): the locomotor stops the movement animation
	// (ILocomotion slot 43), the water state (unknown_int_6E8) becomes 2,
	// the infantry stops crawling and its sequence is Ready; then
	// FootClass's body. Deliberate change: without a locomotor the
	// executable raises E_POINTER; here the call is skipped.
	bool Limbo() override;

	// Slot 320 (+0x500): back to the rest sequence (Deployed while one of
	// the four deployed sequences plays, Prone when Crawling, else Ready;
	// through PlayAnim, not forced), then whether the cell it stands on
	// could be entered now (slot 107 with the facing it looks in, the
	// cell's level and `alt` on) is kept in unknown_bool_6DC, and
	// FootClass's body stops the locomotor.
	void StopMoving() override;

	// Slot 322 (+0x508): FootClass's chrono warp in another order. The
	// same five refusals; then the old locomotor lets go of its cells,
	// the soldier lets go of its sub-cell (both at the coordinates as
	// given), is frozen, heads for the cell and its locomotor is sent
	// there at once; only then is the teleport locomotor made, the bridge
	// head's height added, the piggy-back begun, the soldier immobilized
	// with the raised coordinates as its destination, and the teleport
	// locomotor lets go of the cells too. No clearing of the destination
	// in between.
	bool ChronoWarpTo(CoordStruct coords) override;

	// FootClass slots (YRpp's names), nothing in FootClass's own bodies.
	//
	// Slot 284 (+0x470): the disguise goes, except for a PermaDisguise
	// type, which falls back to the disguise it was born with: Disguised
	// stays set, DisguisedAsHouse is the owner and Disguise the rules'
	// disguise infantry of the owner's side (0 AlliedDisguise, 1
	// SovietDisguise, else ThirdDisguise).
	void ClearDisguise() override;

	// Slot 325 (+0x514), GoBerzerk: sets PermanentBerzerk.
	void GoBerzerk() override;
	// Slot 326 (+0x518), Panic: a type that is not Fearless, unless the
	// soldier has ability 13 (TechnoClass::HasAbility), panics for 300
	// frames (PanicDurationLeft).
	void Panic() override;
	// Slot 327 (+0x51C), UnPanic: the panic of a type that is not
	// Fearless ends (PanicDurationLeft 0).
	void UnPanic() override;
	// Slot 328 (+0x520), PlayIdleAnim: plays Idle2 for number 1 and Idle1
	// for any other (PlayAnim, slot 342, not forced).
	void PlayIdleAnim(int number) override;
	// Slot 338 (+0x548), vt_entry_548: a soldier playing Walk, Crawl or
	// Swim plays nothing from now on (SequenceAnim -1).
	void vt_entry_548() override;
	// Slot 339 (+0x54C), vt_entry_54C: when unknown_bool_6E4 is set it is
	// cleared and the Deploy sequence started (PlayAnim, not forced).
	void vt_entry_54C() override;

	// (?) Whether one of the four deployed sequences plays (Deploy,
	// Deployed, DeployedFire, DeployedIdle), whatever the type. Named by
	// behavior.
	bool IsInDeploySequence() const;

	// (?) The type's Deployer flag. Named by behavior.
	bool IsDeployer() const;

	// (?) Sends the soldier harvesting: mission Harvest is queued (slot
	// 122, not started at once) unless it is the current one (the field,
	// not the slot); the second queues Guard unconditionally; the third
	// answers whether the current mission (slot 97) is Harvest. Named by
	// behavior.
	void QueueHarvest();
	void QueueGuard();
	bool IsHarvesting() const;

	// (?) What PlayAnim knows about each sequence (four bytes each at
	// 0x7EAF7C): whether one that is playing may be replaced without
	// `force`, and the frames per step. Named by behavior; the two bytes
	// between are not read by converted code.
	struct SequenceControl
	{
		bool Interrupt;          // +0x00
		unsigned char unknown_1; // +0x01
		unsigned char unknown_2; // +0x02
		unsigned char Rate;      // +0x03
	};
	static SequenceControl const SequenceControls[42]; // 0x7EAF7C

	// Slot 9 (+0x24): TechnoClass's body, then the owner counts the
	// soldier (HouseClass::AddTracking). With a type: a soldier whose type
	// is in the owning country's VeteranInfantry list starts veteran, and
	// so does a Trainable one of a house whose barracks a spy entered
	// (BarracksInfiltrated); Health and EstimatedHealth take the type's
	// Strength, Ammo the type's InitialAmmo (its Ammo when that is -1),
	// and Cloakable the type's.
	void Init() override;

	// Slot 91 (+0x16C). Pure: InfantryClass's body (0x517FA0) is not
	// converted.
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override = 0;

	InfantryTypeClass * Type = nullptr;  // +0x6C0
	Sequence SequenceAnim = Sequence::Ready; // +0x6C4  the sequence playing
	int PanicDurationLeft = 0;           // +0x6D4  frames of panic left (compared signed)
	bool PermanentBerzerk = false;       // +0x6D8  set by GoBerzerk
	bool Technician = false;             // +0x6D9  a technician (HouseClass::AddTracking does not count it)
	bool Crawling = false;               // +0x6DB
	bool unknown_bool_6DC = false;       // +0x6DC  YRpp's name: StopMoving found its own cell blocked
	bool unknown_bool_6E4 = false;       // +0x6E4  (?) vt_entry_54C starts the Deploy sequence when it is set
	int unknown_int_6E8 = 0;             // +0x6E8  YRpp's name: 1 while an amphibious infantry was last seen on land, 0 in the water
};
