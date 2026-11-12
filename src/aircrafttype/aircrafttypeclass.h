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

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0xE10).
	// gamemd 0x41CFC0 AircraftTypeClass::Size() const
	int Size() const override { return 0xE10; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long GetClassID(ClassID * id) const override;

	// Slot 16 (+0x40).
	// gamemd 0x41CFD0 AircraftTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// Slot 32 (+0x80): aircraft are not placed through their type (xor al,
	// al; ret 8).
	// gamemd 0x41CBE0 AircraftTypeClass::SpawnAtMapCoords(CellStruct *, HouseClass *)
	bool SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner) override { (void)mapCoords; (void)owner; return false; }

	// Slot 36 (+0x90): one cell and the terminator, a static of this class's
	// own (0x889F20 in the executable, made on the first call).
	CellStruct * GetFoundationData(bool includeBib) const override;

	// The index in Array of the type whose ID is `name` (compared without
	// case), or -1; a null name answers -1.
	static int FindIndex(char const * name);

	int ArrayIndex = -1; // +0xDF8
	bool Landable = false; // +0xE0A
	// AirportBound=: the aircraft needs a free dock on an airport, so the
	// house counts its docks against the aircraft it has and is making
	// (HouseClass::IsAtBuildLimit (?), 0x50B370's caller).
	bool AirportBound = false; // +0xE0D

	// All aircraft types: the DynamicVectorClass<AircraftTypeClass*> at
	// 0xA8B218.
	static DynamicVectorClass<AircraftTypeClass *> Array;
};
