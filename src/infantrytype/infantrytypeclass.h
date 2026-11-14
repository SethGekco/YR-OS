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
	// gamemd 0x524D40 InfantryTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::InfantryType; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0xED0).
	// gamemd 0x524D50 InfantryTypeClass::Size() const
	int Size() const override { return 0xED0; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long GetClassID(ClassID * id) const override;

	// Slot 27 (+0x6C), YRpp vt_entry_6C: `source` with its height raised to
	// the ground's (MapClass::GetZPos, asked again for the raise) when it
	// lies below it.
	CoordStruct * vt_entry_6C(CoordStruct * dest, CoordStruct * source) const override;

	// Slot 31 (+0x7C): the type's extent in leptons: 0x55 wide and long,
	// two levels high by the infantry code's own copy of the level height
	// (0xA8F2CC).
	CoordStruct * Dimension2(CoordStruct * result) const override;

	// Slots 40 and 41 (+0xA0, +0xA4): InfantryTypeClass's vtable holds jump
	// thunks (0x5247B0, 0x5247C0) to TechnoTypeClass's bodies.
	bool CanUseWaypoint() const override;
	bool CanAttackMove() const override;

	// Slot 44 (+0xB0): a repair step of a soldier costs nothing.
	// gamemd 0x5247A0 InfantryTypeClass::GetRepairStepCost() const
	int GetRepairStepCost() const override { return 0; }

	// Slot 45 (+0xB4): a soldier heals by the rules' IRepairStep.
	int GetRepairStep() const override;

	// Slot 16 (+0x40): mov eax, [ecx+0xDF8].
	// gamemd 0x524D60 InfantryTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// All infantry types: the DynamicVectorClass<InfantryTypeClass*> at
	// 0xA8E348.
	static DynamicVectorClass<InfantryTypeClass *> Array;

	// The index in Array of the type whose ID is `name` (compared without
	// case), or -1. The names "<none>" and "none" (any case) answer -1
	// before the search. Deliberate change: a null name answers -1 (the
	// original compares it unchecked).
	static int FindIndex(char const * name);

	// Slot 36 (+0x90): one cell and the terminator, a static of this class's
	// own (0xA8F28C in the executable, made on the first call).
	CellStruct * GetFoundationData(bool includeBib) const override;

	// Slot 35 (+0x8C): a new soldier of this type for `owner` (out of
	// memory: null).
	ObjectClass * CreateObject(HouseClass * owner) override;

	// Slot 32 (+0x80), YRpp SpawnAtMapCoords: a new soldier of this type
	// for `owner`, placed (Unlimbo, facing 0x40) at the free spot of the
	// cell `mapCoords` that CellClass::FindInfantrySubposition picks from
	// the cell's centre; with no free spot the soldier is deleted again.
	// False when nothing was placed.
	bool SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner) override;

	// Slot 13 (+0x34): TechnoTypeClass's values, Pip, the 0x5E8 bytes of
	// the sequences, FireUp, FireProne, the counts of VoiceComment,
	// DeadBodies and DeathAnims, then the flags Fearless .. VehicleThief.
	void ComputeCRC(CRCEngine & crc) const override;

	int ArrayIndex = -1;       // +0xDF8  index in InfantryTypeClass::Array
	int Pip = 0;               // +0xDFC  YRpp PipIndex
	WeaponStruct OccupyWeapon{};      // +0xE04  what the soldier fires out of a garrisoned building
	WeaponStruct EliteOccupyWeapon{}; // +0xE20  and when elite
	SequenceStruct * Sequence = nullptr; // +0xE3C  the art's sequences (InfantryClass::PlayAnim)
	int FireUp = 0;            // +0xE40
	int FireProne = 0;         // +0xE44
	// YRpp TypeList (a DynamicVectorClass and one more int, 0x1C bytes):
	// only the vectors are kept here.
	DynamicVectorClass<AnimTypeClass *> DeadBodies;  // +0xE50  (Count +0xE60)
	DynamicVectorClass<AnimTypeClass *> DeathAnims;  // +0xE6C  (Count +0xE7C)
	DynamicVectorClass<int> VoiceComment;            // +0xE88  (Count +0xE98)
	int EnterWaterSound = 0;   // +0xEA4  VocClass index, played when an amphibious infantry starts to swim
	int LeaveWaterSound = 0;   // +0xEA8  and when it is back on land
	bool Cyborg = false;       // +0xEAC  survives a killing hit once, legless (ObjectClass::ReceiveDamage)
	bool Occupier = false;     // +0xEB4  may garrison a building (BuildingClass::CanBeOccupiedBy)
	bool Assaulter = false;    // +0xEB5  may storm a garrisoned building
	bool Fearless = false;     // +0xEBC  never panics
	bool Crawls = false;       // +0xEBD  may go prone (the Down sequence)
	bool Infiltrate = false;   // +0xEBE  walks into the buildings it is sent at
	bool Fraidycat = false;    // +0xEBF  panics after firing (InfantryClass::Fire)
	bool TiberiumProof = false; // +0xEC0
	bool Civilian = false;     // +0xEC1  YRpp's name; [type] Civilian= (read after C4 by 0x5240A0): a civilian, flown out by an evacuating aircraft
	bool C4 = false;           // +0xEC2  YRpp's name; plants C4 on the buildings it is sent at
	bool Engineer = false;     // +0xEC3  InfantryClass::IsEngineer reads it
	bool Agent = false;        // +0xEC4  a spy: infiltrates Spyable buildings rather than Capturable ones
	bool Thief = false;        // +0xEC5  YRpp's name; steals money (InfantryClass::GreatestThreat adds threat bits 0x240)
	bool VehicleThief = false; // +0xEC6  hijacks vehicles; one inside a vehicle still counts toward the BuildLimit (HouseClass::CanBuild)
	bool Deployer = false;     // +0xEC8  may deploy (InfantryClass::IsDeployed)
	bool UseOwnName = false;   // +0xECA  YRpp's name; a unit with it as its driver is named after the infantry (UnitClass::GetUIName)
	bool JumpJetTurn = false;  // +0xECB  YRpp's name; a jumpjet soldier that turns to fire cannot fire while its locomotor moves (InfantryClass::GetFireError)
};
