#pragma once

// One event of a trigger type. Names from YRpp's TEventClass.h; only the
// fields the converted methods read are declared. Converted from gamemd
// 0x71F680 / 0x71F950 / 0x71F9C0.
// MERGE: the AbstractClass base (0x24 bytes) belongs to the
// 0x401000-0x5fffff conversion.
class TEventClass
{
public:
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

	TEventClass * NextEvent;  // +0x28
	int EventKind;            // +0x2C YRpp TriggerEvent
	int Value;                // +0x34 the kind's argument (variable, frames, ...)
};
