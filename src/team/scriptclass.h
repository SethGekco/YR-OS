#pragma once

#include "team/scripttypeclass.h"

// A team's progress through its script. Names from YRpp's ScriptClass.h.
// MERGE: the AbstractClass base (0x24 bytes) belongs to the
// 0x401000-0x5fffff conversion; only the fields the converted method reads
// are declared.
class ScriptClass
{
public:
	// The action the script is on; {-1, 0} when it has none. The mission
	// index is not range-checked against the type's 50 actions.
	void GetCurrentAction(ScriptActionNode * buffer) const;

	ScriptTypeClass * Type;  // +0x24
	int CurrentMission;      // +0x2C
};
