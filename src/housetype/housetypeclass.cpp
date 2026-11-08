#include "housetype/housetypeclass.h"

#include "text/stricmp.h"

HouseTypeClass ** HouseTypeClass::ArrayItems = nullptr;
int HouseTypeClass::ArrayCount = 0;

// gamemd 0x5117D0 HouseTypeClass::FindIndexOfName(const char*)
int HouseTypeClass::FindIndexOfName(char const * name)
{
	// "<random>" is tested first, before the null check (a null name would
	// fault there in the original).
	if (name != nullptr && Game_stricmp(name, "<random>") == 0) {
		return -2;
	}
	if (name != nullptr) {
		for (int index = 0; index < ArrayCount; ++index) {
			HouseTypeClass const * type = ArrayItems[index];
			if (Game_stricmp(type->Name, name) == 0 || Game_stricmp(type->ID, name) == 0) {
				return type->ArrayIndex;
			}
		}
	}
	return -1;
}
