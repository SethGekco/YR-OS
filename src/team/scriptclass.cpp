#include "team/scriptclass.h"

// gamemd 0x691500 ScriptClass::GetCurrentAction(ScriptActionNode * buffer) const
void ScriptClass::GetCurrentAction(ScriptActionNode * buffer) const
{
	int mission = CurrentMission;
	if (mission == -1) {
		buffer->Action = -1;
		buffer->Argument = 0;
		return;
	}
	// Unchecked index, as in the original.
	*buffer = Type->ScriptActions[mission];
}

// gamemd 0x691540 ScriptClass::GetNextAction(ScriptActionNode * buffer) const
void ScriptClass::GetNextAction(ScriptActionNode * buffer) const
{
	int next = CurrentMission + 1;
	if (Type->ActionsCount <= next) {
		buffer->Action = -1;
		buffer->Argument = 0;
		return;
	}
	// A negative CurrentMission below -1 indexes before the table in the
	// original; nothing checks it.
	*buffer = Type->ScriptActions[next];
}

// gamemd 0x691590 ScriptClass::ClearMission()
bool ScriptClass::ClearMission()
{
	CurrentMission = -1;
	return true;
}

// gamemd 0x6915A0 ScriptClass::SetMission(int mission)
bool ScriptClass::SetMission(int mission)
{
	CurrentMission = mission;
	return true;
}

// gamemd 0x6915B0 ScriptClass::HasNextMission()
bool ScriptClass::HasNextMission()
{
	// Quirk: advances the mission as a side effect, and compares unsigned.
	unsigned next = static_cast<unsigned>(CurrentMission) + 1;
	CurrentMission = static_cast<int>(next);
	return next < static_cast<unsigned>(Type->ActionsCount);
}

DynamicVectorClass<ScriptClass *> ScriptClass::Array;

// gamemd 0x6913C0 ScriptClass::ScriptClass(ScriptTypeClass*)
ScriptClass::ScriptClass(ScriptTypeClass * type)
	: AbstractClass()
	, Type(type)
{
	unknown_28 = 0;
	CurrentMission = -1;
	// The original stores the four vtable pointers and appends to Array
	// with DynamicVectorClass::AddItem inlined.
	Array.AddItem(this);
}
