#include "team/scriptclass.h"

#include "runtime/crc.h"
#include "types/technotypeclass.h"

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

// gamemd 0x6915D0 ScriptClass::IsOnAction() const (?)
bool ScriptClass::IsOnAction() const
{
	return static_cast<unsigned>(CurrentMission) < static_cast<unsigned>(Type->ActionsCount);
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

// gamemd 0x6915F0 ScriptClass::GetClassID(ClassID *) const
long ScriptClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x42F3A646, 0x11D20789, 0x6000A5AC, 0xB55B0508.
	*id = ClassID{0x42F3A646, 0x0789, 0x11D2, {0xAC, 0xA5, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x6914E0 ScriptClass::ComputeCRC(CRCEngine &) const
void ScriptClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
	crc(CurrentMission);
}
