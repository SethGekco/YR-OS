#include "animtype/animtypeclass.h"

#include "platform/stricmp.h"
#include "types/technotypeclass.h"  // ClassID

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

// gamemd 0x428990 AnimTypeClass::GetClassID(ClassID *) const
long AnimTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xAE8B33DA, 0x11D2061C, 0x6000A4AC, 0xB55B0508.
	*id = ClassID{0xAE8B33DA, 0x061C, 0x11D2, {0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for AnimTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0930 VectorClass<AnimTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0980 DynamicVectorClass<AnimTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<AnimTypeClass *>::~VectorClass();
// gamemd 0x4EDF80 VectorClass<AnimTypeClass *>::operator==(VectorClass<AnimTypeClass *> const &) const
template bool VectorClass<AnimTypeClass *>::operator==(VectorClass<AnimTypeClass *> const &) const;
// gamemd 0x4EDFC0 VectorClass<AnimTypeClass *>::SetCapacity(int, AnimTypeClass * *)
template bool VectorClass<AnimTypeClass *>::SetCapacity(int, AnimTypeClass * *);
// gamemd 0x4EE100 DynamicVectorClass<AnimTypeClass *>::SetCapacity(int, AnimTypeClass * *)
template bool DynamicVectorClass<AnimTypeClass *>::SetCapacity(int, AnimTypeClass * *);
// gamemd 0x4EE070 VectorClass<AnimTypeClass *>::Clear()
template void VectorClass<AnimTypeClass *>::Clear();
// gamemd 0x4E8EA0 DynamicVectorClass<AnimTypeClass *>::Clear()
template void DynamicVectorClass<AnimTypeClass *>::Clear();
// gamemd 0x4EE0A0 VectorClass<AnimTypeClass *>::FindItemIndex(AnimTypeClass * const &) const
template int VectorClass<AnimTypeClass *>::FindItemIndex(AnimTypeClass * const &) const;
// gamemd 0x4EE1B0 DynamicVectorClass<AnimTypeClass *>::FindItemIndex(AnimTypeClass * const &) const
template int DynamicVectorClass<AnimTypeClass *>::FindItemIndex(AnimTypeClass * const &) const;
// gamemd 0x4EE0E0 VectorClass<AnimTypeClass *>::GetItemIndex(AnimTypeClass * const *) const
// gamemd 0x4E8ED0 VectorClass<AnimTypeClass *>::GetItemIndex(AnimTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<AnimTypeClass *>::GetItemIndex(AnimTypeClass * const *) const;
// gamemd 0x4E8EF0 VectorClass<AnimTypeClass *>::GetItem(int) const
template AnimTypeClass * VectorClass<AnimTypeClass *>::GetItem(int) const;

// The vector functions the executable holds for AnimTypeClass const *: each is
// a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x525010 VectorClass<AnimTypeClass const *>::~VectorClass() (deleting)
// gamemd 0x5252B0 DynamicVectorClass<AnimTypeClass const *>::~DynamicVectorClass() (deleting)
// gamemd 0x524FC0 TypeList<AnimTypeClass const *>::~TypeList() (deleting)
template VectorClass<AnimTypeClass const *>::~VectorClass();
// gamemd 0x5250D0 VectorClass<AnimTypeClass const *>::operator==(VectorClass<AnimTypeClass const *> const &) const
template bool VectorClass<AnimTypeClass const *>::operator==(VectorClass<AnimTypeClass const *> const &) const;
// gamemd 0x525110 VectorClass<AnimTypeClass const *>::SetCapacity(int, AnimTypeClass const * *)
template bool VectorClass<AnimTypeClass const *>::SetCapacity(int, AnimTypeClass const * *);
// gamemd 0x525300 DynamicVectorClass<AnimTypeClass const *>::SetCapacity(int, AnimTypeClass const * *)
template bool DynamicVectorClass<AnimTypeClass const *>::SetCapacity(int, AnimTypeClass const * *);
// gamemd 0x524ED0 DynamicVectorClass<AnimTypeClass const *>::Clear()
template void DynamicVectorClass<AnimTypeClass const *>::Clear();
// gamemd 0x5251F0 VectorClass<AnimTypeClass const *>::FindItemIndex(AnimTypeClass const * const &) const
template int VectorClass<AnimTypeClass const *>::FindItemIndex(AnimTypeClass const * const &) const;
// gamemd 0x525400 DynamicVectorClass<AnimTypeClass const *>::FindItemIndex(AnimTypeClass const * const &) const
template int DynamicVectorClass<AnimTypeClass const *>::FindItemIndex(AnimTypeClass const * const &) const;
// gamemd 0x525230 VectorClass<AnimTypeClass const *>::GetItemIndex(AnimTypeClass const * const *) const
// gamemd 0x524F00 VectorClass<AnimTypeClass const *>::GetItemIndex(AnimTypeClass const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<AnimTypeClass const *>::GetItemIndex(AnimTypeClass const * const *) const;
// gamemd 0x524FB0 VectorClass<AnimTypeClass const *>::GetItem(int) const
template AnimTypeClass const * VectorClass<AnimTypeClass const *>::GetItem(int) const;
