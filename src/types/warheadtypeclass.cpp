#include "types/warheadtypeclass.h"

#include "types/technotypeclass.h"

WarheadTypeClass ** WarheadTypeClass::ArrayItems = nullptr;
int WarheadTypeClass::ArrayCount = 0;

// gamemd 0x75E080 WarheadTypeClass::GetClassID(ClassID *) const
long WarheadTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xA8C54DA4, 0x11D20F7B, 0x60007281, 0xB55B0508.
	*id = ClassID{0xA8C54DA4, 0x0F7B, 0x11D2, {0x81, 0x72, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for WarheadTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x40F8A0 VectorClass<WarheadTypeClass *>::~VectorClass() (deleting)
// gamemd 0x40F8F0 DynamicVectorClass<WarheadTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<WarheadTypeClass *>::~VectorClass();
// gamemd 0x40F640 VectorClass<WarheadTypeClass *>::operator==(VectorClass<WarheadTypeClass *> const &) const
template bool VectorClass<WarheadTypeClass *>::operator==(VectorClass<WarheadTypeClass *> const &) const;
// gamemd 0x40F680 VectorClass<WarheadTypeClass *>::SetCapacity(int, WarheadTypeClass * *)
template bool VectorClass<WarheadTypeClass *>::SetCapacity(int, WarheadTypeClass * *);
// gamemd 0x40F7C0 DynamicVectorClass<WarheadTypeClass *>::SetCapacity(int, WarheadTypeClass * *)
template bool DynamicVectorClass<WarheadTypeClass *>::SetCapacity(int, WarheadTypeClass * *);
// gamemd 0x40F730 VectorClass<WarheadTypeClass *>::Clear()
template void VectorClass<WarheadTypeClass *>::Clear();
// gamemd 0x40F5E0 DynamicVectorClass<WarheadTypeClass *>::Clear()
template void DynamicVectorClass<WarheadTypeClass *>::Clear();
// gamemd 0x40F760 VectorClass<WarheadTypeClass *>::FindItemIndex(WarheadTypeClass * const &) const
template int VectorClass<WarheadTypeClass *>::FindItemIndex(WarheadTypeClass * const &) const;
// gamemd 0x40F870 DynamicVectorClass<WarheadTypeClass *>::FindItemIndex(WarheadTypeClass * const &) const
template int DynamicVectorClass<WarheadTypeClass *>::FindItemIndex(WarheadTypeClass * const &) const;
// gamemd 0x40F7A0 VectorClass<WarheadTypeClass *>::GetItemIndex(WarheadTypeClass * const *) const
// gamemd 0x40F610 VectorClass<WarheadTypeClass *>::GetItemIndex(WarheadTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<WarheadTypeClass *>::GetItemIndex(WarheadTypeClass * const *) const;
// gamemd 0x40F630 VectorClass<WarheadTypeClass *>::GetItem(int) const
template WarheadTypeClass * VectorClass<WarheadTypeClass *>::GetItem(int) const;
