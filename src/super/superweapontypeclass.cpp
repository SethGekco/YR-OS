#include "super/superweapontypeclass.h"

#include "types/technotypeclass.h"

SuperWeaponTypeClass ** SuperWeaponTypeClass::ArrayItems = nullptr;
int SuperWeaponTypeClass::ArrayCount = 0;

// gamemd 0x6CEEB0 SuperWeaponTypeClass::FindFirstOfAction(int action)
// __fastcall static: the action arrives in ECX.
SuperWeaponTypeClass * SuperWeaponTypeClass::FindFirstOfAction(int action)
{
	for (int i = 0; i < ArrayCount; ++i) {
		if (ArrayItems[i]->Action == action) {
			return ArrayItems[i];
		}
	}
	return nullptr;
}

// gamemd 0x6CE7C0 SuperWeaponTypeClass::GetClassID(ClassID *) const
long SuperWeaponTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x0CF2BCE7, 0x11D236E4, 0x6000D8B8, 0xED09C808.
	*id = ClassID{0x0CF2BCE7, 0x36E4, 0x11D2, {0xB8, 0xD8, 0x00, 0x60, 0x08, 0xC8, 0x09, 0xED}};
	return 0;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for SuperWeaponTypeClass *: each
// is a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0D90 VectorClass<SuperWeaponTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0DE0 DynamicVectorClass<SuperWeaponTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<SuperWeaponTypeClass *>::~VectorClass();
// gamemd 0x4EF020 VectorClass<SuperWeaponTypeClass *>::operator==(VectorClass<SuperWeaponTypeClass *> const &) const
template bool VectorClass<SuperWeaponTypeClass *>::operator==(VectorClass<SuperWeaponTypeClass *> const &) const;
// gamemd 0x4EF060 VectorClass<SuperWeaponTypeClass *>::SetCapacity(int, SuperWeaponTypeClass * *)
template bool VectorClass<SuperWeaponTypeClass *>::SetCapacity(int, SuperWeaponTypeClass * *);
// gamemd 0x4EF1A0 DynamicVectorClass<SuperWeaponTypeClass *>::SetCapacity(int, SuperWeaponTypeClass * *)
template bool DynamicVectorClass<SuperWeaponTypeClass *>::SetCapacity(int, SuperWeaponTypeClass * *);
// gamemd 0x4EF110 VectorClass<SuperWeaponTypeClass *>::Clear()
template void VectorClass<SuperWeaponTypeClass *>::Clear();
// gamemd 0x4E9140 DynamicVectorClass<SuperWeaponTypeClass *>::Clear()
template void DynamicVectorClass<SuperWeaponTypeClass *>::Clear();
// gamemd 0x4EF140 VectorClass<SuperWeaponTypeClass *>::FindItemIndex(SuperWeaponTypeClass * const &) const
template int VectorClass<SuperWeaponTypeClass *>::FindItemIndex(SuperWeaponTypeClass * const &) const;
// gamemd 0x4EF250 DynamicVectorClass<SuperWeaponTypeClass *>::FindItemIndex(SuperWeaponTypeClass * const &) const
template int DynamicVectorClass<SuperWeaponTypeClass *>::FindItemIndex(SuperWeaponTypeClass * const &) const;
// gamemd 0x4EF180 VectorClass<SuperWeaponTypeClass *>::GetItemIndex(SuperWeaponTypeClass * const *) const
// gamemd 0x4E9170 VectorClass<SuperWeaponTypeClass *>::GetItemIndex(SuperWeaponTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<SuperWeaponTypeClass *>::GetItemIndex(SuperWeaponTypeClass * const *) const;
// gamemd 0x4E9190 VectorClass<SuperWeaponTypeClass *>::GetItem(int) const
template SuperWeaponTypeClass * VectorClass<SuperWeaponTypeClass *>::GetItem(int) const;

// gamemd 0x6CE8D0 SuperWeaponTypeClass::Save(IStream *, BOOL)
long SuperWeaponTypeClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}
