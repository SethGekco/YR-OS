#pragma once

// One action of a trigger type. Names from YRpp's TActionClass.h; only the
// fields the converted code reads are declared. Converted from gamemd
// 0x6E3B60 / 0x6E3EE0.
// MERGE: the AbstractClass base (0x24 bytes) belongs to the
// 0x401000-0x5fffff conversion.
class TActionClass
{
public:
	// Action kinds the converted code names (YRpp TriggerAction).
	enum : int
	{
		AllowWin = 0x0F,
	};

	// How an action kind's arguments are parsed (team, trigger, waypoint,
	// number, ...): a small code per kind, 0 for kinds the table does not
	// list. YRpp: GetMode.
	static int GetMode(int actionKind);

	// A flag word per kind: 2 for the handful of kinds the table lists, else
	// 0. YRpp: GetFlags.
	static int GetFlags(int actionKind);

	TActionClass * NextAction;  // +0x28
	int ActionKind;             // +0x2C YRpp TriggerAction
};
