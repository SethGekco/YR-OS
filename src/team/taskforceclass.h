#pragma once

#include "abstracttype/abstracttypeclass.h"

// The units a team is made of ([TaskForces] of a map or the AI INI): an
// AbstractTypeClass followed by the group and the member table. Only the
// field TeamTypeClass::GetGroup reads is declared; names from YRpp's
// TaskForceClass.h. The INI constructor is not converted yet (MERGE); the
// default constructor is the loading path (see AbstractTypeClass()).
class TaskForceClass : public AbstractTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::TaskForce; }

	int Group = 0;  // +0x98
};
