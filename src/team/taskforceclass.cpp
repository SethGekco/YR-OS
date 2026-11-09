#include "team/taskforceclass.h"

DynamicVectorClass<TaskForceClass *> TaskForceClass::Array;

// gamemd 0x6E7E80 TaskForceClass::TaskForceClass(const char*)
TaskForceClass::TaskForceClass(char const * id)
	: AbstractTypeClass(id)
{
	Group = -1;
	CountEntries = 0;
	IsGlobal = false;
	// The original stores the four vtable pointers, appends to Array
	// (DynamicVectorClass::AddItem inlined) and zeroes the six entries.
	Array.AddItem(this);
	for (TaskForceEntryStruct & entry : Entries) {
		entry.Amount = 0;
		entry.Type = nullptr;
	}
}
