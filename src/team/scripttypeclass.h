#pragma once

// One step of a team script. Names from YRpp's ScriptTypeClass.h.
struct ScriptActionNode
{
	int Action;    // +0x00
	int Argument;  // +0x04
};

// A team script as read from the INI. Only the action table and its count
// are declared.
// MERGE: the AbstractTypeClass base (0x98 bytes) belongs to the
// 0x401000-0x5fffff conversion.
class ScriptTypeClass
{
public:
	int ActionsCount;                    // +0xA0 actions in use (at most 50)
	ScriptActionNode ScriptActions[50];  // +0xA4
};
