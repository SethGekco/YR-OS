#include "animtype/animtypeclass.h"

#include "platform/stricmp.h"
#include "types/technotypeclass.h"  // ClassID

AnimTypeClass ** AnimTypeClass::ArrayItems = nullptr;
int AnimTypeClass::ArrayCount = 0;

// gamemd 0x427CB0 AnimTypeClass::FindIndex(char const *)
int AnimTypeClass::FindIndex(char const * id)
{
	if (id != nullptr) {
		for (int i = 0; i < ArrayCount; ++i) {
			if (Platform_Stricmp(ArrayItems[i]->ID, id) == 0) {
				return i;
			}
		}
	}
	return -1;
}

// gamemd 0x428990 AnimTypeClass::GetClassID(ClassID *) const
long AnimTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xAE8B33DA, 0x11D2061C, 0x6000A4AC, 0xB55B0508.
	*id = ClassID{0xAE8B33DA, 0x061C, 0x11D2, {0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}
