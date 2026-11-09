#pragma once

#include "runtime/vectorclass.h"
#include "types/technotypeclass.h"

// A vehicle type ([VehicleTypes] in rulesmd.ini, YRpp UnitTypeClass.h): a
// TechnoTypeClass followed by the vehicle keys. Only the array is declared
// (MERGE: the fields and the INI constructor); the default constructor is
// the loading path (see AbstractTypeClass()).
class UnitTypeClass : public TechnoTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::UnitType; }

	// Slot 16 (+0x40): mov eax, [ecx+0xDF8].
	// gamemd 0x748180 UnitTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	int ArrayIndex = -1; // +0xDF8  index in UnitTypeClass::Array

	// All vehicle types: the DynamicVectorClass<UnitTypeClass*> at 0xA83CE0.
	static DynamicVectorClass<UnitTypeClass *> Array;
};
