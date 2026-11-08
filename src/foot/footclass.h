#pragma once

#include "runtime/vectorclass.h"
#include "techno/technoclass.h"

class AbstractClass;

// A game object that moves: units, infantry, aircraft (YRpp FootClass.h),
// a TechnoClass (0x520 bytes) followed by the movement state. Only the
// fields the converted functions touch are declared, with their original
// offsets. MERGE: TechnoClass's base chain belongs to the
// 0x500000-0x7c8361 conversion; the TechnoClass virtuals stay pure.
class FootClass : public TechnoClass
{
public:
	// Drops the destination and the word before it (?); the locomotor is
	// not told.
	void AbortMotion();

	// Empties the queue of destinations.
	void ClearNavigationList();

	AbstractClass * unknown_5A0 = nullptr;      // +0x5A0  YRpp: unknown_5A0
	AbstractClass * Destination = nullptr;      // +0x5A4
	AbstractClass * LastDestination = nullptr;  // +0x5A8
	DynamicVectorClass<AbstractClass *> NavQueue; // +0x5AC  the destinations to visit in turn
};
