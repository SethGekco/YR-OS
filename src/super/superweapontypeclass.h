#pragma once

// A superweapon's rules ([SuperWeaponTypes] in rulesmd.ini). Only the fields
// the converted methods read are declared; names from YRpp's
// SuperWeaponTypeClass.h. Converted method: gamemd 0x6CEEB0.
// MERGE: the AbstractTypeClass base (0x98 bytes) belongs to the
// 0x401000-0x5fffff conversion.
class SuperWeaponTypeClass
{
public:
	// Items and Count of the DynamicVectorClass<SuperWeaponTypeClass*>
	// SuperWeaponTypeClass::Array at 0xA8E330 (MERGE when the vector exists).
	static SuperWeaponTypeClass ** ArrayItems;  // 0xA8E334
	static int ArrayCount;                      // 0xA8E340

	// The first type in the array whose Action is `action`, or null.
	static SuperWeaponTypeClass * FindFirstOfAction(int action);

	int RechargeTime;           // +0xB0 in frames
	int Action;                 // +0xBC YRpp Action: the mouse action its targeting uses
	bool UseChargeDrain;        // +0xE5
	int FlashSidebarTabFrames;  // +0xE8 -1 forever, 0 never
};
