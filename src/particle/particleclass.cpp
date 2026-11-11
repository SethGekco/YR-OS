#include "particle/particleclass.h"

// gamemd 0x62D930 ParticleClass::GetClassID(CLSID *) const
long ParticleClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords at 0x7E9700: 0E272DCC, 11D19C0F, A00009B7, D1AFDD24.
	*id = ClassID{0x0E272DCCu, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return 0;
}

// gamemd 0x62D6F0 ParticleClass::Mark(MarkType)
bool ParticleClass::Mark(MarkType mark)
{
	return ObjectClass::Mark(mark) != false; // 0x5F5850; test al, al; setne al
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for ParticleClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4EF800 VectorClass<ParticleClass *>::~VectorClass() (deleting)
// gamemd 0x4EF850 DynamicVectorClass<ParticleClass *>::~DynamicVectorClass() (deleting)
template VectorClass<ParticleClass *>::~VectorClass();
// gamemd 0x4E9DE0 VectorClass<ParticleClass *>::operator==(VectorClass<ParticleClass *> const &) const
template bool VectorClass<ParticleClass *>::operator==(VectorClass<ParticleClass *> const &) const;
// gamemd 0x4E9E20 VectorClass<ParticleClass *>::SetCapacity(int, ParticleClass * *)
template bool VectorClass<ParticleClass *>::SetCapacity(int, ParticleClass * *);
// gamemd 0x4E9F60 DynamicVectorClass<ParticleClass *>::SetCapacity(int, ParticleClass * *)
template bool DynamicVectorClass<ParticleClass *>::SetCapacity(int, ParticleClass * *);
// gamemd 0x4E9ED0 VectorClass<ParticleClass *>::Clear()
template void VectorClass<ParticleClass *>::Clear();
// gamemd 0x4E8470 DynamicVectorClass<ParticleClass *>::Clear()
template void DynamicVectorClass<ParticleClass *>::Clear();
// gamemd 0x4E9F00 VectorClass<ParticleClass *>::FindItemIndex(ParticleClass * const &) const
template int VectorClass<ParticleClass *>::FindItemIndex(ParticleClass * const &) const;
// gamemd 0x4EA010 DynamicVectorClass<ParticleClass *>::FindItemIndex(ParticleClass * const &) const
template int DynamicVectorClass<ParticleClass *>::FindItemIndex(ParticleClass * const &) const;
// gamemd 0x4E9F40 VectorClass<ParticleClass *>::GetItemIndex(ParticleClass * const *) const
// gamemd 0x4E84A0 VectorClass<ParticleClass *>::GetItemIndex(ParticleClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ParticleClass *>::GetItemIndex(ParticleClass * const *) const;
// gamemd 0x4E84C0 VectorClass<ParticleClass *>::GetItem(int) const
template ParticleClass * VectorClass<ParticleClass *>::GetItem(int) const;
