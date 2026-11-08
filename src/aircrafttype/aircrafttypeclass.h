#pragma once

#include "runtime/vectorclass.h"
#include "types/technotypeclass.h"

// An aircraft type ([AircraftTypes] in rulesmd.ini, YRpp
// AircraftTypeClass.h): a TechnoTypeClass followed by the flight keys. Only
// the array is declared (MERGE: the fields and the INI constructor); the
// default constructor is the loading path (see AbstractTypeClass()).
class AircraftTypeClass : public TechnoTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::AircraftType; }

	// All aircraft types: the DynamicVectorClass<AircraftTypeClass*> at
	// 0xA8B218.
	static DynamicVectorClass<AircraftTypeClass *> Array;
};
