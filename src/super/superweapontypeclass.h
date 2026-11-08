#pragma once

#include "abstracttype/abstracttypeclass.h"

// A superweapon's rules ([SuperWeaponTypes] in rulesmd.ini): an
// AbstractTypeClass followed by the superweapon keys. Only the fields the
// converted methods read are declared; names from YRpp's
// SuperWeaponTypeClass.h. Converted method: gamemd 0x6CEEB0. The INI
// constructor is not converted yet (MERGE); the default constructor is the
// loading path (see AbstractTypeClass()).
class SuperWeaponTypeClass : public AbstractTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::SuperWeaponType; }

	// Items and Count of the DynamicVectorClass<SuperWeaponTypeClass*>
	// SuperWeaponTypeClass::Array at 0xA8E330 (MERGE when the vector exists).
	static SuperWeaponTypeClass ** ArrayItems;  // 0xA8E334
	static int ArrayCount;                      // 0xA8E340

	// The first type in the array whose Action is `action`, or null.
	static SuperWeaponTypeClass * FindFirstOfAction(int action);

	int RechargeTime = 0;             // +0xB0 in frames
	int Action = 0;                   // +0xBC YRpp Action: the mouse action its targeting uses
	bool UseChargeDrain = false;      // +0xE5
	int FlashSidebarTabFrames = 0;    // +0xE8 -1 forever, 0 never
};
