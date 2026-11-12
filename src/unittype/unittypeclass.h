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
	// gamemd 0x748170 UnitTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::UnitType; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0xE78). The name hides
	// TechnoTypeClass's Size field (the room a passenger takes): through a
	// UnitTypeClass that field is spelled TechnoTypeClass::Size.
	// gamemd 0x748160 UnitTypeClass::Size() const
	int Size() const override { return 0xE78; }

	// Slot 35 (+0x8C): a new vehicle of this type for `owner` (operator
	// new and the UnitClass constructor 0x7353C0); null when the
	// allocation fails. While UnitClass is still abstract here nothing is
	// made (GameNew, runtime/gamenew.h).
	ObjectClass * CreateObject(HouseClass * owner) override;

	// Slot 16 (+0x40): mov eax, [ecx+0xDF8].
	// gamemd 0x748180 UnitTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// Slot 30 (+0x78), YRpp vt_entry_78: the type's extent in pixels for
	// redrawing: three quarters of MaxDimension each way, at most 60.
	CoordStruct * vt_entry_78(CoordStruct * result) const override;

	// Slot 31 (+0x7C): one cell wide and long, two levels high, the level
	// height read from the class's own copy (0xB1D138).
	CoordStruct * Dimension2(CoordStruct * result) const override;

	// Slot 45 (+0xB4): the same body as TechnoTypeClass's, [General]
	// RepairStep.
	int GetRepairStep() const override;

	// Slots 40 and 41 (+0xA0, +0xA4): the class's own vtable entries are
	// five-byte jumps to TechnoTypeClass's bodies (0x711E80, 0x711E90).
	// gamemd 0x7473C0 UnitTypeClass::CanUseWaypoint() const (?)
	bool CanUseWaypoint() const override { return TechnoTypeClass::CanUseWaypoint(); }
	// gamemd 0x7473D0 UnitTypeClass::CanAttackMove() const (?)
	bool CanAttackMove() const override { return TechnoTypeClass::CanAttackMove(); }

	int ArrayIndex = -1; // +0xDF8  index in UnitTypeClass::Array
	bool Harvester = false; // +0xE0E
	bool Weeder = false; // +0xE0F
	bool DeployToFire = false; // +0xE12  the unit fires only deployed
	bool IsSimpleDeployer = false; // +0xE13
	bool NonVehicle = false; // +0xE1B
	bool SmallVisceroid = false; // +0xE18
	bool LargeVisceroid = false; // +0xE19
	int FiringSyncFrame[2] = {}; // +0xE40  YRpp FiringSyncFrame0 / FiringSyncFrame1: the frame the first two shots of a burst fire on (-1: any)

	// All vehicle types: the DynamicVectorClass<UnitTypeClass*> at 0xA83CE0.
	static DynamicVectorClass<UnitTypeClass *> Array;
};
