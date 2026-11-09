#include "housetype/housetypeclass.h"

#include "text/stricmp.h"
#include "types/technotypeclass.h"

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

// gamemd 0x512640 HouseTypeClass::GetClassID(CLSID *) const
long HouseTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 1DD43928, 11D2046B, 6000A4AC, B55B0508.
	*id = ClassID{0x1DD43928u, 0x046B, 0x11D2, {0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x512570 HouseTypeClass::GetSizeMax(ULARGE_INTEGER *) const
long HouseTypeClass::GetSizeMax(unsigned long long * size) const
{
	if (size == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	*size = 0x1B4; // the constant, not Size() + 4 worked out
	return 0;
}
