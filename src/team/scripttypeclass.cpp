#include "team/scripttypeclass.h"

#include "text/stricmp.h"

DynamicVectorClass<ScriptTypeClass *> ScriptTypeClass::Array;

// gamemd 0x6916B0 ScriptTypeClass::ScriptTypeClass(const char*)
ScriptTypeClass::ScriptTypeClass(char const * id)
	: AbstractTypeClass(id)
{
	IsGlobal = false;
	ActionsCount = 0;
	// The original stores the four vtable pointers, appends to Array
	// (DynamicVectorClass::AddItem inlined) and takes the index the search
	// of Array finds, -1 when the append failed.
	Array.AddItem(this);
	ArrayIndex = Array.FindItemIndex(this);
}

// gamemd 0x691C00 ScriptTypeClass::FindOrAllocate(const char*)
ScriptTypeClass * ScriptTypeClass::FindOrAllocate(char const * id)
{
	// The runtime's _stricmp (0x7C8D20) against "<none>" (0x817474) and
	// "none" (0x817694), then against every ID; the constructor is inlined
	// in the original.
	if (Game_stricmp(id, "<none>") == 0 || Game_stricmp(id, "none") == 0) {
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) {
		if (Game_stricmp(Array.Items[i]->ID, id) == 0) {
			return Array.Items[i];
		}
	}
	// Out of memory answers null in the original; new throws here.
	return new ScriptTypeClass(id);
}
