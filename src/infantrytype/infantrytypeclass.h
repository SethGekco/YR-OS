#pragma once

#include "runtime/vectorclass.h"
#include "types/technotypeclass.h"

// One sequence of an infantry type's art (YRpp SubSequenceStruct), 0x24
// bytes: where its frames start in the shape, how many there are per
// facing, and its sounds.
struct SubSequenceStruct
{
	int StartFrame = 0;       // +0x00
	int CountFrames = 0;      // +0x04
	int FacingMultiplier = 0; // +0x08
	int Facing = 0;           // +0x0C  YRpp SequenceFacing
	int SoundCount = 0;       // +0x10
	int Sound1StartFrame = 0; // +0x14
	int Sound1Index = 0;      // +0x18
	int Sound2StartFrame = 0; // +0x1C
	int Sound2Index = 0;      // +0x20
};
static_assert(sizeof(SubSequenceStruct) == 0x24);

// The 42 sequences of an infantry type, indexed by Sequence (YRpp
// SequenceStruct).
struct SequenceStruct
{
	SubSequenceStruct Sequences[42];
};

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
	WeaponStruct OccupyWeapon{};      // +0xE04  what the soldier fires out of a garrisoned building
	WeaponStruct EliteOccupyWeapon{}; // +0xE20  and when elite
	SequenceStruct * Sequence = nullptr; // +0xE3C  the art's sequences (InfantryClass::PlayAnim)
	int EnterWaterSound = 0;   // +0xEA4  VocClass index, played when an amphibious infantry starts to swim
	int LeaveWaterSound = 0;   // +0xEA8  and when it is back on land
	bool Cyborg = false;       // +0xEAC  survives a killing hit once, legless (ObjectClass::ReceiveDamage)
	bool Occupier = false;     // +0xEB4  may garrison a building (BuildingClass::CanBeOccupiedBy)
	bool Assaulter = false;    // +0xEB5  may storm a garrisoned building
	bool Fearless = false;     // +0xEBC  never panics
	bool Crawls = false;       // +0xEBD  may go prone (the Down sequence)
	bool Infiltrate = false;   // +0xEBE  walks into the buildings it is sent at
	bool Engineer = false;     // +0xEC3  InfantryClass::IsEngineer reads it
	bool Agent = false;        // +0xEC4  a spy: infiltrates Spyable buildings rather than Capturable ones
	bool VehicleThief = false; // +0xEC6  hijacks vehicles; one inside a vehicle still counts toward the BuildLimit (HouseClass::CanBuild)
	bool Deployer = false;     // +0xEC8  may deploy (InfantryClass::IsDeployed)
};
