#include "ionblast/ionblastclass.h"

DynamicVectorClass<IonBlastClass *> IonBlastClass::Array;

// gamemd 0x53CB10 IonBlastClass::IonBlastClass(CoordStruct)
IonBlastClass::IonBlastClass(CoordStruct location)
{
	Location = location;
	Lifetime = 0;
	DisableIonBeam = 0;
	Array.AddItem(this); // inlined in the original
}

// gamemd 0x53CB90 IonBlastClass::~IonBlastClass()
IonBlastClass::~IonBlastClass()
{
	// The removal is inlined (FindItemIndex through the vtable).
	int const index = Array.FindItemIndex(this);
	if (index != -1 && index < Array.Count) {
		--Array.Count;
		for (int k = index; k < Array.Count; ++k) {
			Array.Items[k] = Array.Items[k + 1];
		}
	}
}

// w7b vector instantiations. The executable holds these members of the
// vector templates as functions of their own next to IonBlastClass; each
// is, instruction for instruction after renaming, the template body
// converted in runtime/vectorclass.h (SetCapacity 0x40B9A0 / 0x477E10,
// Clear 0x477D20 / 0x40B640, FindItemIndex 0x40BB90, the constructor
// 0x477BE0), compared mechanically on the pseudocode.
// gamemd 0x53DAE0 VectorClass<IonBlastClass *>::SetCapacity(int, IonBlastClass * *)
template bool VectorClass<IonBlastClass *>::SetCapacity(int, IonBlastClass * *);
// gamemd 0x53DB90 VectorClass<IonBlastClass *>::Clear()
template void VectorClass<IonBlastClass *>::Clear();
// gamemd 0x53DC20 DynamicVectorClass<IonBlastClass *>::SetCapacity(int, IonBlastClass * *)
template bool DynamicVectorClass<IonBlastClass *>::SetCapacity(int, IonBlastClass * *);
// gamemd 0x53DA40 DynamicVectorClass<IonBlastClass *>::Clear()
template void DynamicVectorClass<IonBlastClass *>::Clear();
// gamemd 0x53DCD0 DynamicVectorClass<IonBlastClass *>::FindItemIndex(IonBlastClass * const &) const
template int DynamicVectorClass<IonBlastClass *>::FindItemIndex(IonBlastClass * const &) const;

#include "runtime/vectorclass.h"

// The vector functions the executable holds for IonBlastClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x53DD00 VectorClass<IonBlastClass *>::~VectorClass() (deleting)
// gamemd 0x53DD50 DynamicVectorClass<IonBlastClass *>::~DynamicVectorClass() (deleting)
template VectorClass<IonBlastClass *>::~VectorClass();
// gamemd 0x53DAA0 VectorClass<IonBlastClass *>::operator==(VectorClass<IonBlastClass *> const &) const
template bool VectorClass<IonBlastClass *>::operator==(VectorClass<IonBlastClass *> const &) const;
// gamemd 0x53DBC0 VectorClass<IonBlastClass *>::FindItemIndex(IonBlastClass * const &) const
template int VectorClass<IonBlastClass *>::FindItemIndex(IonBlastClass * const &) const;
// gamemd 0x53DC00 VectorClass<IonBlastClass *>::GetItemIndex(IonBlastClass * const *) const
// gamemd 0x53DA70 VectorClass<IonBlastClass *>::GetItemIndex(IonBlastClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<IonBlastClass *>::GetItemIndex(IonBlastClass * const *) const;
// gamemd 0x53DA90 VectorClass<IonBlastClass *>::GetItem(int) const
template IonBlastClass * VectorClass<IonBlastClass *>::GetItem(int) const;
