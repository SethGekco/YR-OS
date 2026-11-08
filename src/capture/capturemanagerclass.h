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
	AbstractType WhatAmI() const override { return AbstractType::CaptureManager; }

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

	DynamicVectorClass<ControlNode *> ControlNodes; // +0x24
	int MaxControlNodes = 0;                        // +0x3C
	bool InfiniteMindControl = false;               // +0x40
	bool OverloadDeathSoundPlayed = false;          // +0x41
	int OverloadPipState = 0;                       // +0x44
	TechnoClass * Owner = nullptr;                  // +0x48
	int OverloadDamageDelay = 0;                    // +0x4C
};
