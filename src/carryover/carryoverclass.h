#pragma once

#include "abstract/abstractclass.h"
#include "core/basicstructures.h"
#include "runtime/linkclass.h"

class TechnoClass;

// (?) What is kept of a soldier, vehicle or building to make it again
// later (the class name is the executable's RTTI, vtable 0x7E4C04): its
// kind, its type's index, its cell, its health and its owner's country.
// A LinkClass node, 0x20 bytes. YRpp has no declaration; the field names
// are chosen by behavior.
class CarryoverClass : public LinkClass
{
public:
	// The node unlinked, no kind, the cell (0, 0), health 0, owner -1; with
	// a techno, its kind (slot 11, WhatAmI), its type's index (slot 33,
	// GetTechnoType, then slot 16 of the type) for a vehicle, a building
	// or a soldier only, its owner's country (Owner->Type->ArrayIndex,
	// +0x21C, +0x34, +0xB8), its health (+0x6C) and its cell (slot 110,
	// GetMapCoords).
	explicit CarryoverClass(TechnoClass * techno);

	// The executable's own destructor is LinkClass's, called directly.
	~CarryoverClass() override;

	// (?) Makes the techno again: a soldier, a building or a vehicle of the
	// kept type (InfantryTypeClass::Array, BuildingTypeClass::Array,
	// UnitTypeClass::Array at TypeIndex, unchecked) for the house of the
	// kept country (HouseClass::FindByCountryIndex), with the kept health,
	// unlimboed at the centre of the kept cell at height 0, facing 0. A
	// soldier is put down with ScenarioInit cleared and then set back to
	// whether it was nonzero. Other kinds make nothing. Always false.
	// Named by behavior; Ghidra made no function here (the ledger does not
	// list 0x4737F0).
	bool Create() const;

	CarryoverClass(CarryoverClass const &) = delete;
	CarryoverClass & operator=(CarryoverClass const &) = delete;

	AbstractType Kind = AbstractType::None; // +0x0C
	// +0x10. The constructor stores it only for the three kinds Create
	// makes; the executable leaves the word as the allocation had it
	// otherwise. 0 here.
	int TypeIndex = 0;
	CellStruct Cell{};                      // +0x14
	int Strength = 0;                       // +0x18
	int Country = -1;                       // +0x1C  HouseTypeClass::ArrayIndex of the owner
};

static_assert(sizeof(void *) != 4 || sizeof(CarryoverClass) == 0x20);
