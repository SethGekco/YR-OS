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

	// 0x523340: mov eax, 0xF.
	AbstractType WhatAmI() const override { return AbstractType::Infantry; }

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

	// Slot 34 (+0x88). 0x51FAF0 is vtable-only: mov eax, [ecx+0x6C0].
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

	// Slot 342 (+0x558), the second (YRpp PlayAnim): starts a sequence.
	// Pure: the body (0x51D6F0, 1,013 bytes) needs VocClass::PlayAt
	// (0x7509E0).
	virtual bool PlayAnim(Sequence index, bool force, bool randomStartFrame) = 0;

	InfantryTypeClass * Type = nullptr;  // +0x6C0
	Sequence SequenceAnim = Sequence::Ready; // +0x6C4  the sequence playing
	bool Crawling = false;               // +0x6DB
};
