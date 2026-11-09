#pragma once

#include "foot/footclass.h"

class InfantryTypeClass;

// A soldier (YRpp InfantryClass.h): a FootClass (0x6C0 bytes) followed by
// the infantry state. Only the type is declared (MERGE: InfantryClass vtable
// and fields; the vtable at 0x7EB058 has 343 slots, two of its own). A slot
// whose body is not converted is pure here (docs/PLAN.md, wave 4a).
class InfantryClass : public FootClass
{
public:
	// 0x523340: mov eax, 0xF.
	AbstractType WhatAmI() const override { return AbstractType::Infantry; }

	// Slot 61 (+0xF4): clears this infantry's sub-cell bit (CellClass::
	// OccupationBitOfPosition) from the cell under `coords`: the ground's
	// bits below the bridge height over the ground, else the bridge's;
	// when none of the three outer positions (bits 2..4) is left, the
	// cell forgets the infantry's owner. The byte-sized stores of the
	// original touch only the low byte of the flags.
	void UnmarkAllOccupationBits(CoordStruct const & coords) override;

	// Slot 85 (+0x154). Pure: InfantryClass's body (0x522600) damages the
	// infantry through ReceiveDamage (slot 91), not converted.
	void IronCurtain(int duration, HouseClass * source, bool forceShield) override = 0;

	// Slot 204 (+0x330): the type's Engineer flag.
	bool IsEngineer() const override;

	// Slot 34 (+0x88). 0x51FAF0 is vtable-only: mov eax, [ecx+0x6C0].
	ObjectTypeClass * GetType() const override;

	// Slot 36 (+0x90). Pure: InfantryClass's body (0x51F2C0) is not
	// converted.
	WideChar const * GetUIName() const override = 0;

	// Slot 128 (+0x200). Pure: 0x521B60 is not converted.
	bool ReadyToNextMission() const override = 0;

	InfantryTypeClass * Type = nullptr;  // +0x6C0
};
