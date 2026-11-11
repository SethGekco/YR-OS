#include "infantrytype/infantrytypeclass.h"

DynamicVectorClass<InfantryTypeClass *> InfantryTypeClass::Array;

// gamemd 0x523C20 InfantryTypeClass::GetFoundationData(bool) const
CellStruct * InfantryTypeClass::GetFoundationData(bool includeBib) const
{
	(void)includeBib;
	static CellStruct data[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
	return data;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for InfantryTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F09D0 VectorClass<InfantryTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0A20 DynamicVectorClass<InfantryTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<InfantryTypeClass *>::~VectorClass();
// gamemd 0x4EE1E0 VectorClass<InfantryTypeClass *>::operator==(VectorClass<InfantryTypeClass *> const &) const
template bool VectorClass<InfantryTypeClass *>::operator==(VectorClass<InfantryTypeClass *> const &) const;
// gamemd 0x4EE220 VectorClass<InfantryTypeClass *>::SetCapacity(int, InfantryTypeClass * *)
template bool VectorClass<InfantryTypeClass *>::SetCapacity(int, InfantryTypeClass * *);
// gamemd 0x4EE360 DynamicVectorClass<InfantryTypeClass *>::SetCapacity(int, InfantryTypeClass * *)
template bool DynamicVectorClass<InfantryTypeClass *>::SetCapacity(int, InfantryTypeClass * *);
// gamemd 0x4EE2D0 VectorClass<InfantryTypeClass *>::Clear()
template void VectorClass<InfantryTypeClass *>::Clear();
// gamemd 0x4E8F00 DynamicVectorClass<InfantryTypeClass *>::Clear()
template void DynamicVectorClass<InfantryTypeClass *>::Clear();
// gamemd 0x4EE300 VectorClass<InfantryTypeClass *>::FindItemIndex(InfantryTypeClass * const &) const
template int VectorClass<InfantryTypeClass *>::FindItemIndex(InfantryTypeClass * const &) const;
// gamemd 0x4EE410 DynamicVectorClass<InfantryTypeClass *>::FindItemIndex(InfantryTypeClass * const &) const
template int DynamicVectorClass<InfantryTypeClass *>::FindItemIndex(InfantryTypeClass * const &) const;
// gamemd 0x4EE340 VectorClass<InfantryTypeClass *>::GetItemIndex(InfantryTypeClass * const *) const
// gamemd 0x4E8F30 VectorClass<InfantryTypeClass *>::GetItemIndex(InfantryTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<InfantryTypeClass *>::GetItemIndex(InfantryTypeClass * const *) const;
// gamemd 0x4E8F50 VectorClass<InfantryTypeClass *>::GetItem(int) const
template InfantryTypeClass * VectorClass<InfantryTypeClass *>::GetItem(int) const;

// The vector functions the executable holds for InfantryTypeClass const *:
// each is a template body of runtime/vectorclass.h again (tools/vectors.py
// compared its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x512AE0 VectorClass<InfantryTypeClass const *>::~VectorClass() (deleting)
// gamemd 0x512E20 DynamicVectorClass<InfantryTypeClass const *>::~DynamicVectorClass() (deleting)
// gamemd 0x5129F0 TypeList<InfantryTypeClass const *>::~TypeList() (deleting)
template VectorClass<InfantryTypeClass const *>::~VectorClass();
// gamemd 0x512C40 VectorClass<InfantryTypeClass const *>::operator==(VectorClass<InfantryTypeClass const *> const &) const
template bool VectorClass<InfantryTypeClass const *>::operator==(VectorClass<InfantryTypeClass const *> const &) const;
// gamemd 0x512D60 VectorClass<InfantryTypeClass const *>::FindItemIndex(InfantryTypeClass const * const &) const
template int VectorClass<InfantryTypeClass const *>::FindItemIndex(InfantryTypeClass const * const &) const;
// gamemd 0x512DA0 VectorClass<InfantryTypeClass const *>::GetItemIndex(InfantryTypeClass const * const *) const
// gamemd 0x5128D0 VectorClass<InfantryTypeClass const *>::GetItemIndex(InfantryTypeClass const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<InfantryTypeClass const *>::GetItemIndex(InfantryTypeClass const * const *) const;
// gamemd 0x5128F0 VectorClass<InfantryTypeClass const *>::GetItem(int) const
template InfantryTypeClass const * VectorClass<InfantryTypeClass const *>::GetItem(int) const;
