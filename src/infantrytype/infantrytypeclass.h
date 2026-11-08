#pragma once

#include "runtime/vectorclass.h"
#include "types/technotypeclass.h"

// An infantry type ([InfantryTypes] in rulesmd.ini, YRpp
// InfantryTypeClass.h): a TechnoTypeClass followed by the infantry keys.
// Only the array is declared (MERGE: the fields and the INI constructor);
// the default constructor is the loading path (see AbstractTypeClass()).
class InfantryTypeClass : public TechnoTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::InfantryType; }

	// All infantry types: the DynamicVectorClass<InfantryTypeClass*> at
	// 0xA8E348.
	static DynamicVectorClass<InfantryTypeClass *> Array;
};
