#pragma once

#include "abstract/abstractclass.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"

struct IStream;

class SuperClass;
class TechnoClass;

// A temporal (chrono legionnaire) weapon at work: the firing object, its
// target, and the chain of other temporal weapons erasing the same target
// (YRpp TemporalClass.h), 0x50 bytes in the executable: an AbstractClass
// (0x24) followed by the fields below. Converted: the constructor
// (0x71A4E0), Detach (0x71ADE0), GetWarpPerStep (0x71AB10), WhatAmI
// (0x71B1A0), LetGo (0x71ABC0), JustLetGo (0x71AD40), CanWarpTarget
// (0x71AE50), Fire (0x71AF20), Update (0x71A760).
class TemporalClass : public AbstractClass
{
public:
	// Slot 5 (+0x14): AbstractClass's part (Internal_Load), a failure
	// answered as it is; then the no-init constructor in place (the
	// vtables only) and the six pointers handed to the swizzle manager:
	// Owner, Target, NextTemporal, PrevTemporal, the +0x38 pointer and
	// SourceSW. Internal_Load's answer.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass's part (Internal_Save) and its answer,
	// nothing else.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Not game functions: the fields at their offsets in the saved image
	// (see AbstractClass::Pack_Image), pointers as the saving process's
	// addresses.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 13 (+0x34): only the base's words.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x71B190 TemporalClass::Size() const
	int Size() const override { return 0x50; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Every temporal weapon: the DynamicVectorClass<TemporalClass*> at
	// 0xB0EC60.
	static DynamicVectorClass<TemporalClass *> Array;

	// A weapon for `owner`, with no target, its life timer started on the
	// current frame with nothing left, appended to Array.
	explicit TemporalClass(TechnoClass * owner);

	// The loading path and the tests. The executable's argument-free
	// constructor, the one its class factory makes a saved game's weapons
	// with, is ConstructNoInit.
	TemporalClass() = default;

	// (?) 0x71A5A0, the loading constructor: AbstractClass's no-init constructor
	// (0x4101C0), the four vtable words (the language's); nothing else is
	// written and the weapon joins no list. No caller in the executable.
	// Modelling: the members' default values are written here (the
	// executable keeps the memory's bytes). Named by behavior.
	explicit TemporalClass(NoInit tag);

	// 0x71A450, the class factory's constructor (CreateInstance 0x6C0710)
	// run over an object the C++ default constructor made (AbstractClass's
	// part, 0x410170, ran there): the life timer started now with nothing
	// left, and the weapon joins Array (a full array that cannot grow
	// leaves it out). No id is made.
	void ConstructNoInit();

	// Slot 8 (+0x20): takes the weapon out of Array (nothing when it is not
	// in it).
	~TemporalClass() override;

	// gamemd 0x71B1A0 TemporalClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Temporal; }

	// Lets the target go without a trace: it is no longer warped out or
	// targeted, the neighbours in the chain forget this weapon and detach
	// themselves in turn, and the owner enters idle mode.
	void Detach();

	// Takes this weapon out of the chain erasing its target. The last of
	// the chain (no NextTemporal) with helpers before it hands the target
	// and its WarpRemaining to the one before it; alone on the target, it
	// releases the target (no longer warped out; a building's house has
	// its tech tree and power rechecked and the building's temporal
	// state ended) and marks it changed; one in the middle or at the
	// head is unlinked from its neighbours. Target, the links, SourceSW
	// and the +0x38 pointer are cleared in every case.
	void LetGo();

	// (?) LetGo's release of a target held alone, by itself: with a
	// Target, its TemporalTargetingMe nulled and BeingWarpedOut cleared, a
	// building's house has its power and tech tree rechecked around the
	// end of its temporal state (EnableTemporal), and the target is marked
	// changed (slot 73 with Change). Target is read again for each step
	// (the building's once); nothing of this weapon changes. No caller in
	// the executable. Named by behavior.
	void ReleaseTarget();

	// (?) `techno` is going away (TechnoClass::PointerExpired asks the
	// owner's weapon): the owner itself lets its target go (LetGo, then
	// Target cleared) when there is one; the target is forgotten with
	// the links, SourceSW and the +0x38 pointer, and the owner (when
	// there is one) enters idle mode (slot 289 with false, true). Named by
	// behavior.
	void ForgetTechno(TechnoClass * techno);

	// Detach without the owner's idle mode: the target is released when
	// there is one, and each neighbour forgets this weapon and detaches
	// itself (which does send its own owner idle).
	void JustLetGo();

	// (?) 0x71ACB0, no caller: the target, when there is one, is told it
	// is no longer warped (TemporalTargetingMe null, BeingWarpedOut
	// false) and forgotten. Named by behavior.
	void ClearTarget();

	// (?) 0x71ADB0, no caller: the target, the chain links, the
	// superweapon and the word at +0x38 forgotten (nothing told), then
	// the owner, when there is one, enters idle mode (slot 289 with
	// false, true). Named by behavior.
	void Reset();

	// Whether a temporal weapon may erase `target`: its type is Warpable,
	// it is not iron-curtained, and it is not a vehicle standing in the
	// weapons factory it is in radio contact with (a unit being built).
	bool CanWarpTarget(TechnoClass * target);

	// The owner fires at `target`. The target's spawns are killed and its
	// captured units freed first (whether or not it can be warped), and the
	// owner's own temporal weapon lets its target go. Then, when the target
	// can be warped and nothing is warping the owner: the target becomes
	// this weapon's. A target nothing warps yet is this weapon's alone: its
	// WarpRemaining is the type's Strength times 10; a harvester of the
	// player's makes a radar event at its cell (kind 4) and the announcer
	// says EVA_OreMinerUnderAttack when the event is new; a building that
	// is neither Insignificant nor IsStrange tells its house it is under
	// attack. A target already warped gets this weapon in its chain in
	// front of the one at work (NextTemporal). Either way the target is
	// being warped out, a Gattling one winds down a step, a building
	// rechecks its house's power and tech tree and stops its temporal
	// state, it is marked changed, its own temporal weapon lets go and,
	// when there is a player, it is deselected.
	void Fire(TechnoClass * target);

	// The warp dealt per step: the owner's selected weapon's Damage,
	// recorded in WarpPerStep, plus that of the weapons before it in the
	// chain (`helperCount` counts the recursion, which stops at 51).
	int GetWarpPerStep(int helperCount = 0);

	// Slot 23 (+0x5C): one frame of the weapon. A helper the target names
	// as its weapon while others follow in the chain detaches. One fired
	// from an open-topped transport lets go beyond [CombatDamage]
	// OpenToppedWarpDistance cells. Otherwise the step's warp (the owner's
	// weapon's Damage, plus the helpers') comes off WarpRemaining; at 0
	// the target is erased: a WarpAway animation where it stood, the
	// owner (when Trainable) gains experience, a building loses its
	// occupants and (outside scenario set-up) its passengers, its super
	// weapon is put on hold and its bunker emptied, a unit leaves its
	// bunker; the target's slaves go free, it is destroyed (slot 238,
	// through a seam) by the owner, registered and removed, and a
	// building's house rechecks its tech tree. Then the weapon lets go of
	// everything and the owner is sent idle (twice).
	void Update() override;

	TechnoClass * Owner = nullptr;          // +0x24
	TechnoClass * Target = nullptr;         // +0x28
	CDTimerClass LifeTimer;                 // +0x2C
	void * unknown_pointer_38 = nullptr;    // +0x38  YRpp's name
	SuperClass * SourceSW = nullptr;        // +0x3C
	TemporalClass * NextTemporal = nullptr; // +0x40
	TemporalClass * PrevTemporal = nullptr; // +0x44
	int WarpRemaining = 0;                  // +0x48
	int WarpPerStep = 0;                    // +0x4C
};
