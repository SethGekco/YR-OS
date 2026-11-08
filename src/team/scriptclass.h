#pragma once

#include "team/scripttypeclass.h"

// A team's progress through its script. Names from YRpp's ScriptClass.h.
// Converted from gamemd 0x691500 / 0x691540 / 0x691590 / 0x6915A0 /
// 0x6915B0.
// MERGE: the AbstractClass base (0x24 bytes) belongs to the
// 0x401000-0x5fffff conversion; only the fields the converted methods read
// are declared.
class ScriptClass
{
public:
	// The action the script is on; {-1, 0} when it has none. The mission
	// index is not range-checked against the type's 50 actions.
	void GetCurrentAction(ScriptActionNode * buffer) const;

	// The action after the current one; {-1, 0} when the script ends there.
	void GetNextAction(ScriptActionNode * buffer) const;

	// Steps to the next action and reports whether it exists. Compared as
	// unsigned, so a mission of -1 steps to 0 and a negative count is
	// "has one".
	bool HasNextMission();

	// Both return true (the original returns 1).
	bool ClearMission();
	bool SetMission(int mission);

	ScriptTypeClass * Type;  // +0x24
	int CurrentMission;      // +0x2C
};
