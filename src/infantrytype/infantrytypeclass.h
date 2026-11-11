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

	// Slot 16 (+0x40): mov eax, [ecx+0xDF8].
	// gamemd 0x524D60 InfantryTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// All infantry types: the DynamicVectorClass<InfantryTypeClass*> at
	// 0xA8E348.
	static DynamicVectorClass<InfantryTypeClass *> Array;

	// Slot 36 (+0x90): one cell and the terminator, a static of this class's
	// own (0xA8F28C in the executable, made on the first call).
	CellStruct * GetFoundationData(bool includeBib) const override;

	int ArrayIndex = -1;       // +0xDF8  index in InfantryTypeClass::Array
	bool Occupier = false;     // +0xEB4  may garrison a building (BuildingClass::CanBeOccupiedBy)
	bool Assaulter = false;    // +0xEB5  may storm a garrisoned building
	bool Infiltrate = false;   // +0xEBE  walks into the buildings it is sent at
	bool Engineer = false;     // +0xEC3  InfantryClass::IsEngineer reads it
	bool Agent = false;        // +0xEC4  a spy: infiltrates Spyable buildings rather than Capturable ones
	bool VehicleThief = false; // +0xEC6  hijacks vehicles; one inside a vehicle still counts toward the BuildLimit (HouseClass::CanBuild)
	bool Deployer = false;     // +0xEC8  may deploy (InfantryClass::IsDeployed)
};
