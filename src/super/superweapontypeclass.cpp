#include "super/superweapontypeclass.h"

SuperWeaponTypeClass ** SuperWeaponTypeClass::ArrayItems = nullptr;
int SuperWeaponTypeClass::ArrayCount = 0;

// gamemd 0x6CEEB0 SuperWeaponTypeClass::FindFirstOfAction(int action)
// __fastcall static: the action arrives in ECX.
SuperWeaponTypeClass * SuperWeaponTypeClass::FindFirstOfAction(int action)
{
	for (int i = 0; i < ArrayCount; ++i) {
		if (ArrayItems[i]->Action == action) {
			return ArrayItems[i];
		}
	}
	return nullptr;
}
