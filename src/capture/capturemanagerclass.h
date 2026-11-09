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

	// The loading path (no registration; the executable inlines it).
	CaptureManagerClass() = default;

	// gamemd 0x4729B0 CaptureManagerClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::CaptureManager; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x50).
	// gamemd 0x4729A0 CaptureManagerClass::Size() const
	int Size() const override { return 0x50; }

	// Slot 13 (+0x34): the base's values, then the id of the owner when
	// there is one.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long GetClassID(ClassID * id) const override;

	// Whether an infinite controller holds more than its nominal maximum;
	// `pipState` then receives whether the overload pip is showing.
	bool IsOverloading(bool * pipState) const;

	// Whether the controller has reached its limit (never with infinite
	// control).
	bool CannotControlAnyMore() const;

	// Whether at least one unit is controlled.
	bool IsControllingSomething() const;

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
