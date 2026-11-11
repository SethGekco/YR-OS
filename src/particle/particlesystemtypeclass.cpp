#include "particle/particlesystemtypeclass.h"

// gamemd 0x6447A0 ParticleSystemTypeClass::GetClassID(CLSID *) const
long ParticleSystemTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords at 0x7E96D0: 703E044A, 11D20FB1, 60007281, B55B0508.
	*id = ClassID{0x703E044Au, 0x0FB1, 0x11D2, {0x81, 0x72, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for ParticleSystemTypeClass *:
// each is a template body of runtime/vectorclass.h again (tools/vectors.py
// compared its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0CF0 VectorClass<ParticleSystemTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0D40 DynamicVectorClass<ParticleSystemTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<ParticleSystemTypeClass *>::~VectorClass();
// gamemd 0x4EEDC0 VectorClass<ParticleSystemTypeClass *>::operator==(VectorClass<ParticleSystemTypeClass *> const &) const
template bool VectorClass<ParticleSystemTypeClass *>::operator==(VectorClass<ParticleSystemTypeClass *> const &) const;
// gamemd 0x4EEE00 VectorClass<ParticleSystemTypeClass *>::SetCapacity(int, ParticleSystemTypeClass * *)
template bool VectorClass<ParticleSystemTypeClass *>::SetCapacity(int, ParticleSystemTypeClass * *);
// gamemd 0x4EEF40 DynamicVectorClass<ParticleSystemTypeClass *>::SetCapacity(int, ParticleSystemTypeClass * *)
template bool DynamicVectorClass<ParticleSystemTypeClass *>::SetCapacity(int, ParticleSystemTypeClass * *);
// gamemd 0x4EEEB0 VectorClass<ParticleSystemTypeClass *>::Clear()
template void VectorClass<ParticleSystemTypeClass *>::Clear();
// gamemd 0x4E90E0 DynamicVectorClass<ParticleSystemTypeClass *>::Clear()
template void DynamicVectorClass<ParticleSystemTypeClass *>::Clear();
// gamemd 0x4EEEE0 VectorClass<ParticleSystemTypeClass *>::FindItemIndex(ParticleSystemTypeClass * const &) const
template int VectorClass<ParticleSystemTypeClass *>::FindItemIndex(ParticleSystemTypeClass * const &) const;
// gamemd 0x4EEFF0 DynamicVectorClass<ParticleSystemTypeClass *>::FindItemIndex(ParticleSystemTypeClass * const &) const
template int DynamicVectorClass<ParticleSystemTypeClass *>::FindItemIndex(ParticleSystemTypeClass * const &) const;
// gamemd 0x4EEF20 VectorClass<ParticleSystemTypeClass *>::GetItemIndex(ParticleSystemTypeClass * const *) const
// gamemd 0x4E9110 VectorClass<ParticleSystemTypeClass *>::GetItemIndex(ParticleSystemTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ParticleSystemTypeClass *>::GetItemIndex(ParticleSystemTypeClass * const *) const;
// gamemd 0x4E9130 VectorClass<ParticleSystemTypeClass *>::GetItem(int) const
template ParticleSystemTypeClass * VectorClass<ParticleSystemTypeClass *>::GetItem(int) const;

// The vector functions the executable holds for ParticleSystemTypeClass const
// *: each is a template body of runtime/vectorclass.h again (tools/vectors.py
// compared its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x45A9C0 VectorClass<ParticleSystemTypeClass const *>::~VectorClass() (deleting)
// gamemd 0x45AA10 DynamicVectorClass<ParticleSystemTypeClass const *>::~DynamicVectorClass() (deleting)
// gamemd 0x717B70 TypeList<ParticleSystemTypeClass const *>::~TypeList() (deleting)
template VectorClass<ParticleSystemTypeClass const *>::~VectorClass();
// gamemd 0x45A180 VectorClass<ParticleSystemTypeClass const *>::operator==(VectorClass<ParticleSystemTypeClass const *> const &) const
template bool VectorClass<ParticleSystemTypeClass const *>::operator==(VectorClass<ParticleSystemTypeClass const *> const &) const;
// gamemd 0x45A1C0 VectorClass<ParticleSystemTypeClass const *>::SetCapacity(int, ParticleSystemTypeClass const * *)
template bool VectorClass<ParticleSystemTypeClass const *>::SetCapacity(int, ParticleSystemTypeClass const * *);
// gamemd 0x45A300 DynamicVectorClass<ParticleSystemTypeClass const *>::SetCapacity(int, ParticleSystemTypeClass const * *)
template bool DynamicVectorClass<ParticleSystemTypeClass const *>::SetCapacity(int, ParticleSystemTypeClass const * *);
// gamemd 0x459F90 DynamicVectorClass<ParticleSystemTypeClass const *>::Clear()
template void DynamicVectorClass<ParticleSystemTypeClass const *>::Clear();
// gamemd 0x45A2A0 VectorClass<ParticleSystemTypeClass const *>::FindItemIndex(ParticleSystemTypeClass const * const &) const
template int VectorClass<ParticleSystemTypeClass const *>::FindItemIndex(ParticleSystemTypeClass const * const &) const;
// gamemd 0x45A3B0 DynamicVectorClass<ParticleSystemTypeClass const *>::FindItemIndex(ParticleSystemTypeClass const * const &) const
template int DynamicVectorClass<ParticleSystemTypeClass const *>::FindItemIndex(ParticleSystemTypeClass const * const &) const;
// gamemd 0x45A2E0 VectorClass<ParticleSystemTypeClass const *>::GetItemIndex(ParticleSystemTypeClass const * const *) const
// gamemd 0x459FC0 VectorClass<ParticleSystemTypeClass const *>::GetItemIndex(ParticleSystemTypeClass const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ParticleSystemTypeClass const *>::GetItemIndex(ParticleSystemTypeClass const * const *) const;
// gamemd 0x459FE0 VectorClass<ParticleSystemTypeClass const *>::GetItem(int) const
template ParticleSystemTypeClass const * VectorClass<ParticleSystemTypeClass const *>::GetItem(int) const;
