#include "super/superweapontypeclass.h"

#include "types/technotypeclass.h"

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

// gamemd 0x6CE7C0 SuperWeaponTypeClass::GetClassID(ClassID *) const
long SuperWeaponTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x0CF2BCE7, 0x11D236E4, 0x6000D8B8, 0xED09C808.
	*id = ClassID{0x0CF2BCE7, 0x36E4, 0x11D2, {0xB8, 0xD8, 0x00, 0x60, 0x08, 0xC8, 0x09, 0xED}};
	return 0;
}
