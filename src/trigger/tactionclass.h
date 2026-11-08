#pragma once

#include "abstract/abstractclass.h"

// One action of a trigger type: an AbstractClass (0x24 bytes) followed by
// the chain link and the action's kind and arguments. Names from YRpp's
// TActionClass.h; only the fields the converted code reads are declared.
// Converted from gamemd 0x6E3B60 / 0x6E3EE0. The constructor (0x6DD000)
// and destructor are not converted yet; TriggerTypeClass::RemoveAction
// deletes an action through the virtual destructor.
class TActionClass : public AbstractClass
{
public:
	// Vtable-only in the executable; AbstractType::Action is 47.
	AbstractType WhatAmI() const override { return static_cast<AbstractType>(47); }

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

	TActionClass * NextAction = nullptr;  // +0x28
	int ActionKind = 0;                   // +0x2C YRpp TriggerAction
};
