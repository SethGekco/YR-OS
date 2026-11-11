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
// (0x71AE50).
class TemporalClass : public AbstractClass
{
public:
	// Slot 6 (+0x18): AbstractClass's part (Internal_Save) and its answer,
	// nothing else. (No class of the chain packs fields of its own yet:
	// MERGE.)
	long Save(IStream * stream, int clearDirty) override;

	// Slot 13 (+0x34): only the base's words.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x71B190 TemporalClass::Size() const
	int Size() const override { return 0x50; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long GetClassID(ClassID * id) const override;

	// Every temporal weapon: the DynamicVectorClass<TemporalClass*> at
	// 0xB0EC60.
	static DynamicVectorClass<TemporalClass *> Array;

	// A weapon for `owner`, with no target, its life timer started on the
	// current frame with nothing left, appended to Array.
	explicit TemporalClass(TechnoClass * owner);

	// The loading path and the tests.
	TemporalClass() = default;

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

	// Detach without the owner's idle mode: the target is released when
	// there is one, and each neighbour forgets this weapon and detaches
	// itself (which does send its own owner idle).
	void JustLetGo();

	// Whether a temporal weapon may erase `target`: its type is Warpable,
	// it is not iron-curtained, and it is not a vehicle standing in the
	// weapons factory it is in radio contact with (a unit being built).
	bool CanWarpTarget(TechnoClass * target);

	// The warp dealt per step: the owner's selected weapon's Damage,
	// recorded in WarpPerStep, plus that of the weapons before it in the
	// chain (`helperCount` counts the recursion, which stops at 51).
	int GetWarpPerStep(int helperCount = 0);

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
