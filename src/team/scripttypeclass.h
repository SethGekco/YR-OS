#pragma once

#include "abstracttype/abstracttypeclass.h"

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
	AbstractType WhatAmI() const override { return AbstractType::ScriptType; }

	int ActionsCount = 0;                     // +0xA0 actions in use (at most 50)
	ScriptActionNode ScriptActions[50] = {};  // +0xA4
};
