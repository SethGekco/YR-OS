#pragma once

#include "abstract/abstractclass.h"

// One event of a trigger type: an AbstractClass (0x24 bytes) followed by
// the chain link, the kind and its argument. Names from YRpp's
// TEventClass.h; only the fields the converted methods read are declared.
// Converted from gamemd 0x71F680 / 0x71F950 / 0x71F9C0. The constructor
// (0x71E6A0) and destructor are not converted yet; TriggerTypeClass::
// RemoveEvent deletes an event through the virtual destructor.
class TEventClass : public AbstractClass
{
public:
	// Vtable-only in the executable; AbstractType::Event is 48.
	AbstractType WhatAmI() const override { return static_cast<AbstractType>(48); }

	// Event kinds the converted code names (YRpp TriggerEvent).
	enum : int
	{
		ElapsedTime = 0x0D,
		ZoneEntryBy = 0x18,
		CrossesHorizontalLine = 0x19,
		CrossesVerticalLine = 0x1A,
		GlobalSet = 0x1B,
		GlobalCleared = 0x1C,
		LocalSet = 0x24,
		LocalCleared = 0x25,
		RandomDelay = 0x33,
	};

	// What an event kind attaches to, as a bit set (YRpp TriggerAttachType):
	// 1 cell, 2 object, 4 map, 8 house, 0x10 logic/global. Kinds outside the
	// tables give 0.
	static unsigned GetAttachType(int eventKind);

	// Two kind-dependent flags the repeating-trigger check reads (YRpp names;
	// what they mean is not known).
	bool GetStateA() const;
	bool GetStateB() const;

	TEventClass * NextEvent = nullptr;  // +0x28
	int EventKind = 0;                  // +0x2C YRpp TriggerEvent
	int Value = 0;                      // +0x34 the kind's argument (variable, frames, ...)
};
