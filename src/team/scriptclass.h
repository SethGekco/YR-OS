#pragma once

#include "abstract/abstractclass.h"
#include "runtime/vectorclass.h"
#include "team/scripttypeclass.h"

// A team's progress through its script: an AbstractClass (0x24 bytes)
// followed by the type and the step, 0x30 bytes in all. Names from YRpp's
// ScriptClass.h. Converted from gamemd 0x691500 / 0x691540 / 0x691590 /
// 0x6915A0 / 0x6915B0 / 0x6913C0 / 0x691EC0.
class ScriptClass : public AbstractClass
{
public:
	// gamemd 0x691EC0 ScriptClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Script; }

	// Every live script: the DynamicVectorClass<ScriptClass*> at 0x8872B0.
	static DynamicVectorClass<ScriptClass *> Array;

	// A script of `type` on no step (mission -1), appended to Array.
	explicit ScriptClass(ScriptTypeClass * type);

	// The loading path and the tests.
	ScriptClass() = default;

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

	ScriptTypeClass * Type = nullptr;  // +0x24
	int unknown_28 = 0;                // +0x28  (?) cleared by the constructor, read by nothing converted
	int CurrentMission = 0;            // +0x2C
};
