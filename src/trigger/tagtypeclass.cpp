#include "trigger/tagtypeclass.h"

#include "platform/stricmp.h"

TagTypeClass ** TagTypeClass::ArrayItems = nullptr;
int TagTypeClass::ArrayCount = 0;

// gamemd 0x6E5E70 TagTypeClass::FindByNameOrID(char const *)
TagTypeClass * TagTypeClass::FindByNameOrID(char const * name)
{
	if (name != nullptr) {
		for (int i = 0; i < ArrayCount; ++i) {
			TagTypeClass * type = ArrayItems[i];
			// _stricmp(type->ID, name), then the same against Name.
			if (Platform_Stricmp(type->ID, name) == 0 || Platform_Stricmp(type->Name, name) == 0) {
				return type;
			}
		}
	}
	return nullptr;
}
