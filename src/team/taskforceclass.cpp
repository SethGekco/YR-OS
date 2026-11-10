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

// gamemd 0x6E8710 TaskForceClass::GetClassID(ClassID *) const
long TaskForceClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x61DE341E, 0x11D20774, 0x6000A5AC, 0xB55B0508.
	*id = ClassID{0x61DE341E, 0x0774, 0x11D2, {0xAC, 0xA5, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}
