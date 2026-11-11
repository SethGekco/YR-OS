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

#include "runtime/vectorclass.h"

// The vector functions the executable holds for TaskForceClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0390 VectorClass<TaskForceClass *>::~VectorClass() (deleting)
// gamemd 0x4F03E0 DynamicVectorClass<TaskForceClass *>::~DynamicVectorClass() (deleting)
template VectorClass<TaskForceClass *>::~VectorClass();
// gamemd 0x4ECA20 VectorClass<TaskForceClass *>::operator==(VectorClass<TaskForceClass *> const &) const
template bool VectorClass<TaskForceClass *>::operator==(VectorClass<TaskForceClass *> const &) const;
// gamemd 0x4ECA60 VectorClass<TaskForceClass *>::SetCapacity(int, TaskForceClass * *)
template bool VectorClass<TaskForceClass *>::SetCapacity(int, TaskForceClass * *);
// gamemd 0x4ECBA0 DynamicVectorClass<TaskForceClass *>::SetCapacity(int, TaskForceClass * *)
template bool DynamicVectorClass<TaskForceClass *>::SetCapacity(int, TaskForceClass * *);
// gamemd 0x4ECB10 VectorClass<TaskForceClass *>::Clear()
template void VectorClass<TaskForceClass *>::Clear();
// gamemd 0x4E8B40 DynamicVectorClass<TaskForceClass *>::Clear()
template void DynamicVectorClass<TaskForceClass *>::Clear();
// gamemd 0x4ECB40 VectorClass<TaskForceClass *>::FindItemIndex(TaskForceClass * const &) const
template int VectorClass<TaskForceClass *>::FindItemIndex(TaskForceClass * const &) const;
// gamemd 0x4ECC50 DynamicVectorClass<TaskForceClass *>::FindItemIndex(TaskForceClass * const &) const
template int DynamicVectorClass<TaskForceClass *>::FindItemIndex(TaskForceClass * const &) const;
// gamemd 0x4ECB80 VectorClass<TaskForceClass *>::GetItemIndex(TaskForceClass * const *) const
// gamemd 0x4E8B70 VectorClass<TaskForceClass *>::GetItemIndex(TaskForceClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<TaskForceClass *>::GetItemIndex(TaskForceClass * const *) const;
// gamemd 0x4E8B90 VectorClass<TaskForceClass *>::GetItem(int) const
template TaskForceClass * VectorClass<TaskForceClass *>::GetItem(int) const;

// gamemd 0x6E8680 TaskForceClass::Save(IStream *, BOOL)
long TaskForceClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}

#include "runtime/crc.h"

// gamemd 0x6E8750 TaskForceClass::ComputeCRC(CRCEngine &) const
void TaskForceClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0
	crc(Group);        // +0x98
	crc(CountEntries); // +0x9C
}
