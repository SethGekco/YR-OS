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
	// gamemd 0x41CFB0 AircraftTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::AircraftType; }

	// Slot 16 (+0x40).
	// gamemd 0x41CFD0 AircraftTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// Slot 36 (+0x90): one cell and the terminator, a static of this class's
	// own (0x889F20 in the executable, made on the first call).
	CellStruct * GetFoundationData(bool includeBib) const override;

	int ArrayIndex = -1; // +0xDF8

	// All aircraft types: the DynamicVectorClass<AircraftTypeClass*> at
	// 0xA8B218.
	static DynamicVectorClass<AircraftTypeClass *> Array;
};
