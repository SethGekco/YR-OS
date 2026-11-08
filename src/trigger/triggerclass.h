#pragma once

#include "runtime/timer.h"

class HouseClass;
class TriggerTypeClass;

// A live map trigger. Names from YRpp's TriggerClass.h; only the fields the
// converted methods touch are declared. Converted from gamemd 0x726400 /
// 0x726910. Destroy (0x726720) waits for the DynamicVectorClass growth.
// MERGE: the AbstractClass base (0x24 bytes) belongs to the
// 0x401000-0x5fffff conversion.
class TriggerClass
{
public:
	// (?) The trigger's owning house; used by actions whose house argument is
	// 8997 ("the trigger's house"). Named by behavior.
	HouseClass * GetHouse() const;

	// Restarts the timer for every ElapsedTime and RandomDelay event of the
	// type (value in seconds, 15 frames each; a random delay picks 0..value
	// on top of half the value) and clears those events' occurred bits.
	void ResetTimers();

	TriggerTypeClass * Type;     // +0x24
	TriggerClass * NextTrigger;  // +0x28
	HouseClass * House;          // +0x2C
	bool Destroyed;              // +0x30
	CDTimerClass Timer;          // +0x34
	unsigned OccuredEvents;      // +0x40 one bit per event, in chain order
};
