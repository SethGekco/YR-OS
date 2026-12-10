#pragma once

#include "abstract/abstractclass.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"

class HouseClass;
class TechnoClass;

// One mind-controlled unit and whose it was (YRpp CaptureManagerClass.h).
struct ControlNode
{
	TechnoClass * Unit = nullptr;          // +0x00
	HouseClass * OriginalOwner = nullptr;  // +0x04
	CDTimerClass LinkDrawTimer;            // +0x08
};

// Mind control bookkeeping of one controller (YRpp CaptureManagerClass.h).
// Only the members the converted functions touch are declared, with their
// original offsets (the AbstractClass base takes the first 0x24 bytes).
class CaptureManagerClass : public AbstractClass
{
public:
	// Every capture manager: the DynamicVectorClass<CaptureManagerClass*> at
	// 0x89E0F0. The constructor appends to it.
	static DynamicVectorClass<CaptureManagerClass *> Array;

	// A manager for `owner` that may hold `maxNodes` units (any number with
	// `infinite`), controlling nothing yet; appended to Array.
	CaptureManagerClass(TechnoClass * owner, int maxNodes, bool infinite);

	// A manager for no one that may hold one unit, controlling nothing,
	// appended to Array: the class factory's constructor, which a saved
	// game's objects are made with before Load.
	CaptureManagerClass();

	// Slot 8: leaves Array; the node list's storage goes (when its own),
	// the nodes themselves do not.
	~CaptureManagerClass() override;

	// (?) What the executable's no-init constructor (0x471950) does:
	// AbstractClass's (0x4101C0), then ControlNodes made an empty list as
	// DynamicVectorClass's constructor makes one (what it held forgotten,
	// nothing freed; a growth of 10) and the four vtable words.
	// The C++ object is made by its own constructor first.
	void ConstructNoInit();

	// Slots 5 and 6 (+0x14, +0x18), IPersistStream: the base's image, then
	// the node count and each node's original owner and unit as saved
	// pointers. Load makes the nodes anew (their link timers restarted and
	// run out) and has every pointer swizzled.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Takes `target` over (a techno CanCapture allows): a one-unit
	// controller first frees what it holds; the target changes hands to
	// the owner's house (false when it refuses), a node remembers its
	// house, its link is drawn for [General] MindControlAttackLineFrames,
	// it stops (Guard) unless it is selling, being built or a deploying
	// simple deployer, DecideUnitFate runs, and the ControlledAnimationType
	// ring is put over it.
	bool CaptureUnit(AbstractClass * target);

	// Lets `unit` go: its ring animation goes, the type's MindClearedSound
	// (else the rules' one) plays where it is, it goes back to its
	// original house, DecideUnitFate runs, and its node is deleted. Every
	// node of the unit is freed; false only for null.
	bool FreeUnit(TechnoClass * unit);

	// Frees every controlled unit, from the last node to the first.
	void FreeAll();

	// (?) Deletes the nodes of `unit` without freeing it (the unit keeps
	// its house). Always true. Named by behavior.
	bool ForgetUnit(TechnoClass * unit);

	// (?) The first house of the Civilian side becomes the original owner
	// of `unit`'s nodes; false when there is no such house. Named by
	// behavior.
	bool SetOriginalOwnerToCivilian(TechnoClass * unit);

	// What a computer player does with a unit it just took or let go (YRpp's
	// name): leaves its team, ends a temporal hold, drops its passengers'
	// targets, then, for a house no human controls, rolls the [AI]
	// AICapture* tables by money, power and health for team, grinder, bio
	// reactor, hunt or nothing (a team's MindControlDecision overrides).
	// In detail: nothing for null; a foot leaves its team (LiberateMember),
	// a temporal weapon holding a target lets go, an OpenTopped type's
	// passengers drop their targets; a unit of a human house stays as it
	// is. Otherwise the table is AICaptureLowMoney when the controller's
	// house has less money than AICaptureLowMoneyMark, else
	// AICaptureLowPower below full power, else AICaptureNormal at
	// AICaptureWoundedMark of its strength or more and AICaptureWounded
	// below; a roll of 1 to 100 picks the choice whose running sum first
	// reaches it (choices 1 to 6; the table running out ends everything).
	// A foot controller's team with a MindControlDecision overrides the
	// choice. 1: into the controller's team (AddMemberForced; not for a
	// unit of another house), 2: EnterGrinder, 3: EnterBioReactor, 5:
	// nothing; when the step fails, and for any other choice, the unit
	// queues Hunt.
	void DecideUnitFate(TechnoClass * unit);

	// One frame of an infinite controller's overload (YRpp's name):
	// nothing without InfiniteMindControl. OverloadPipState counts down to
	// 0; while OverloadDamageDelay runs it counts down and that is all.
	// Then the step is the first index of [CombatDamage] OverloadCount
	// whose value is at least the number of controlled units (the last one
	// at most; index 0 when the first already is): OverloadFrames of it
	// becomes the delay, and with no OverloadDamage of it (0 or less) the
	// death sound is re-armed (OverloadDeathSoundPlayed cleared). With
	// damage: the pip shows for 10 frames, the owner takes the damage
	// (slot 91, C4Warhead, from nobody), the first time the rules'
	// MasterMindOverloadDeathSound plays at the owner, and five
	// DefaultSparkSystem particle systems start at the owner raised by
	// 100 leptons, each moved by two scenario random numbers from -200 to
	// 200 (the first for Y, the second for X). From step 1 on a live owner
	// starts rocking sideways (RockingSidewaysPerFrame 0.015 at step 1,
	// 0.03 beyond, negated when a random number from 0 to 100 is below
	// 50).
	void HandleOverload();

	// Draws the links to the controlled units: each one that is selected,
	// or whose link timer still runs, or all of them while the controller
	// is selected; from the controller's FLH of weapon -1 - (index % 5) to
	// the unit raised by its type's LeptonMindControlOffset, in the house's
	// colour.
	void DrawLinks();

	// gamemd 0x4729B0 CaptureManagerClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::CaptureManager; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x50).
	// gamemd 0x4729A0 CaptureManagerClass::Size() const
	int Size() const override { return 0x50; }

	// Slot 13 (+0x34): the base's values, then the id of the owner when
	// there is one.
	void ComputeCRC(CRCEngine & crc) const override;

	// Not game functions: the image Internal_Save / Internal_Load move (see
	// AbstractClass::Pack_Image).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Whether an infinite controller holds more than its nominal maximum;
	// `pipState` then receives whether the overload pip is showing.
	bool IsOverloading(bool * pipState) const;

	// Whether the controller has reached its limit (never with infinite
	// control).
	bool CannotControlAnyMore() const;

	// Whether at least one unit is controlled.
	bool IsControllingSomething() const;

	// (?) Whether the manager holds one node at most (MaxControlNodes is
	// 1). No caller in the executable.
	bool IsSingleControl() const;

	// How many units are controlled.
	int GetControlledCount() const;

	// The house `unit` belonged to before capture, or null when it is not
	// controlled here.
	HouseClass * GetOriginalOwner(TechnoClass const * unit) const;

	// Whether `target` may be taken over: another house's, not immune, not
	// a bunkered vehicle, not controlled already, not iron-curtained, with
	// room here (or infinite control, or a maximum of exactly one), and not
	// being sold or built.
	bool CanCapture(TechnoClass * target) const;

	// Whether the mind-control links are drawn: the owner, its transport or
	// a controlled unit is selected, or a node's link timer still runs.
	bool NeedsToDrawLinks() const;

	DynamicVectorClass<ControlNode *> ControlNodes; // +0x24
	int MaxControlNodes = 0;                        // +0x3C
	bool InfiniteMindControl = false;               // +0x40
	bool OverloadDeathSoundPlayed = false;          // +0x41
	int OverloadPipState = 0;                       // +0x44
	TechnoClass * Owner = nullptr;                  // +0x48
	int OverloadDamageDelay = 0;                    // +0x4C
};
