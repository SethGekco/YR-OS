#include "team/scripttypeclass.h"

#include "team/teamtypeclass.h"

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

// gamemd 0x691D50 ScriptTypeClass::GetClassID(ClassID *) const
long ScriptTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x42F3A647, 0x11D20789, 0x6000A5AC, 0xB55B0508.
	*id = ClassID{0x42F3A647, 0x0789, 0x11D2, {0xAC, 0xA5, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x691E30 ScriptTypeClass::PointerExpired(AbstractClass *, bool)
// The dead type's index is looked up at the first action 18 only, by a
// forward scan of the array, and the function returns as soon as the scan
// fails (the later actions are then left alone).
void ScriptTypeClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	if (object == nullptr || object->WhatAmI() != AbstractType::TeamType) {
		return;
	}
	int index = -1;
	for (int i = 0; i < ActionsCount; ++i) {
		ScriptActionNode & node = ScriptActions[i];
		if (node.Action != 18) {
			continue;
		}
		if (index == -1) {
			int const count = TeamTypeClass::Array.Count;
			int found = 0;
			for (;; ++found) {
				if (found >= count) {
					return;
				}
				if (TeamTypeClass::Array.Items[found] == object) {
					break;
				}
			}
			index = found;
		}
		if (node.Argument > index) {
			--node.Argument;
		} else if (node.Argument == index) {
			node.Argument = 0;
		}
	}
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for ScriptTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F04D0 VectorClass<ScriptTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0520 DynamicVectorClass<ScriptTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<ScriptTypeClass *>::~VectorClass();
// gamemd 0x4ECEE0 VectorClass<ScriptTypeClass *>::operator==(VectorClass<ScriptTypeClass *> const &) const
template bool VectorClass<ScriptTypeClass *>::operator==(VectorClass<ScriptTypeClass *> const &) const;
// gamemd 0x4ECF20 VectorClass<ScriptTypeClass *>::SetCapacity(int, ScriptTypeClass * *)
template bool VectorClass<ScriptTypeClass *>::SetCapacity(int, ScriptTypeClass * *);
// gamemd 0x4ED060 DynamicVectorClass<ScriptTypeClass *>::SetCapacity(int, ScriptTypeClass * *)
template bool DynamicVectorClass<ScriptTypeClass *>::SetCapacity(int, ScriptTypeClass * *);
// gamemd 0x4ECFD0 VectorClass<ScriptTypeClass *>::Clear()
template void VectorClass<ScriptTypeClass *>::Clear();
// gamemd 0x4E8C00 DynamicVectorClass<ScriptTypeClass *>::Clear()
template void DynamicVectorClass<ScriptTypeClass *>::Clear();
// gamemd 0x4ED000 VectorClass<ScriptTypeClass *>::FindItemIndex(ScriptTypeClass * const &) const
template int VectorClass<ScriptTypeClass *>::FindItemIndex(ScriptTypeClass * const &) const;
// gamemd 0x4ED110 DynamicVectorClass<ScriptTypeClass *>::FindItemIndex(ScriptTypeClass * const &) const
template int DynamicVectorClass<ScriptTypeClass *>::FindItemIndex(ScriptTypeClass * const &) const;
// gamemd 0x4ED040 VectorClass<ScriptTypeClass *>::GetItemIndex(ScriptTypeClass * const *) const
// gamemd 0x4E8C30 VectorClass<ScriptTypeClass *>::GetItemIndex(ScriptTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ScriptTypeClass *>::GetItemIndex(ScriptTypeClass * const *) const;
// gamemd 0x4E8C50 VectorClass<ScriptTypeClass *>::GetItem(int) const
template ScriptTypeClass * VectorClass<ScriptTypeClass *>::GetItem(int) const;

// gamemd 0x691DE0 ScriptTypeClass::Save(IStream *, BOOL)
long ScriptTypeClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}

#include "runtime/crc.h"

// gamemd 0x691E00 ScriptTypeClass::ComputeCRC(CRCEngine &) const
void ScriptTypeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0
	crc(ActionsCount); // +0xA0
}
