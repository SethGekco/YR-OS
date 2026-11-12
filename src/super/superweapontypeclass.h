#pragma once

#include "abstracttype/abstracttypeclass.h"

struct IStream;

class BuildingTypeClass;

// A superweapon's rules ([SuperWeaponTypes] in rulesmd.ini): an
// AbstractTypeClass followed by the superweapon keys. Only the fields the
// converted methods read are declared; names from YRpp's
// SuperWeaponTypeClass.h. Converted method: gamemd 0x6CEEB0. The INI
// constructor is not converted yet (MERGE); the default constructor is the
// loading path (see AbstractTypeClass()).
class SuperWeaponTypeClass : public AbstractTypeClass
{
public:
	// Slot 6 (+0x18): AbstractClass's part (Internal_Save); any answer
	// that is not a failure becomes 0 (S_OK). (No class of the chain
	// packs fields of its own yet: MERGE.)
	long Save(IStream * stream, int clearDirty) override;

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x6CE900 SuperWeaponTypeClass::Size() const
	int Size() const override { return 0x100; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long GetClassID(ClassID * id) const override;

	// gamemd 0x6CE8F0 SuperWeaponTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::SuperWeaponType; }

	// Slot 16 (+0x40).
	// gamemd 0x6CEA10 SuperWeaponTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// Items and Count of the DynamicVectorClass<SuperWeaponTypeClass*>
	// SuperWeaponTypeClass::Array at 0xA8E330 (MERGE when the vector exists).
	static SuperWeaponTypeClass ** ArrayItems;  // 0xA8E334
	static int ArrayCount;                      // 0xA8E340

	// The first type in the array whose Action is `action`, or null.
	static SuperWeaponTypeClass * FindFirstOfAction(int action);

	int ArrayIndex = -1;              // +0x98
	int RechargeTime = 0;             // +0xB0 in frames
	int Type = 0;                     // +0xB4 YRpp SuperWeaponType: which effect the weapon has
	int Action = 0;                   // +0xBC YRpp Action: the mouse action its targeting uses
	BuildingTypeClass * AuxBuilding = nullptr; // +0xC8 the building the weapon needs besides its own
	bool UseChargeDrain = false;      // +0xE5
	bool IsPowered = true;            // +0xE6 the weapon needs power (the constructor's 1)
	bool DisableableFromShell = false; // +0xE7 the "superweapons" game option may switch it off
	int FlashSidebarTabFrames = 0;    // +0xE8 -1 forever, 0 never
	bool PreClick = false;            // +0xED the weapon is aimed in two clicks (chronosphere)
	bool ShowTimer = false;           // +0xF4 the weapon's countdown shows on screen
	bool ManualControl = false;       // +0xF5 a charge-drain weapon the player switches on and off
};
