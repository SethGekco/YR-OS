#pragma once

#include "abstract/abstractclass.h"

class TeamTypeClass;

// A live team of units following a script: an AbstractClass (0x24 bytes)
// followed by its type. Only the field TeamTypeClass::FindFirstInstance
// reads is declared; names from YRpp's TeamClass.h. The constructor and
// destructor are not converted yet; the default constructor here is the
// loading path.
class TeamClass : public AbstractClass
{
public:
	// Vtable-only in the executable; AbstractType::Team is 34.
	AbstractType WhatAmI() const override { return static_cast<AbstractType>(34); }

	// Items and Count of the DynamicVectorClass<TeamClass*> TeamClass::Array
	// at 0x8B40E8 (MERGE when the vector exists).
	static TeamClass ** ArrayItems;  // 0x8B40EC
	static int ArrayCount;           // 0x8B40F8

	TeamTypeClass * Type = nullptr;  // +0x24
};
