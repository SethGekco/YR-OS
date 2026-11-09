#pragma once

#include "abstracttype/abstracttypeclass.h"
#include "runtime/vectorclass.h"

// One step of a team script. Names from YRpp's ScriptTypeClass.h.
struct ScriptActionNode
{
	int Action;    // +0x00
	int Argument;  // +0x04
};

// A team script as read from the INI: an AbstractTypeClass followed by the
// action table. Only the table and its count are declared. The INI
// constructor is not converted yet (MERGE); the default constructor is the
// loading path (see AbstractTypeClass()).
class ScriptTypeClass : public AbstractTypeClass
{
public:
	// gamemd 0x691F70 ScriptTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::ScriptType; }

	// Slot 16 (+0x40).
	// gamemd 0x691F90 ScriptTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// Every script type: the DynamicVectorClass<ScriptTypeClass*> at
	// 0x8B41C8.
	static DynamicVectorClass<ScriptTypeClass *> Array;

	// A script named `id` with no actions, appended to Array (its
	// ArrayIndex found by searching it).
	explicit ScriptTypeClass(char const * id);

	// The loading path (see AbstractTypeClass()).
	ScriptTypeClass() = default;

	// The type whose ID is `id` ignoring case, or a new one; null for the
	// names "none" and "<none>".
	static ScriptTypeClass * FindOrAllocate(char const * id);

	int ArrayIndex = -1;                      // +0x98
	bool IsGlobal = false;                    // +0x9C
	int ActionsCount = 0;                     // +0xA0 actions in use (at most 50)
	ScriptActionNode ScriptActions[50] = {};  // +0xA4
};
