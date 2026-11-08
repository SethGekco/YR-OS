#include "animtype/animtypeclass.h"

#include "platform/stricmp.h"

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
