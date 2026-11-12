#include "aircrafttype/aircrafttypeclass.h"

#include "platform/stricmp.h"
#include "types/technotypeclass.h"  // ClassID

DynamicVectorClass<AircraftTypeClass *> AircraftTypeClass::Array;

// gamemd 0x41CAA0 AircraftTypeClass::FindIndex(char const *)
int AircraftTypeClass::FindIndex(char const * name)
{
	if (name != nullptr) {
		for (int i = 0; i < Array.Count; ++i) { // 0xA8B228
			if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // +0x24; 0x7C8D20
				return i;
			}
		}
	}
	return -1;
}

// gamemd 0x41CB70 AircraftTypeClass::GetFoundationData(bool) const
CellStruct * AircraftTypeClass::GetFoundationData(bool includeBib) const
{
	(void)includeBib;
	static CellStruct data[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
	return data;
}

// gamemd 0x41CEB0 AircraftTypeClass::GetClassID(ClassID *) const
long AircraftTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xAE8B33D9, 0x11D2061C, 0x6000A4AC, 0xB55B0508.
	*id = ClassID{0xAE8B33D9, 0x061C, 0x11D2, {0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for AircraftTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F07F0 VectorClass<AircraftTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0840 DynamicVectorClass<AircraftTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<AircraftTypeClass *>::~VectorClass();
// gamemd 0x4EDAC0 VectorClass<AircraftTypeClass *>::operator==(VectorClass<AircraftTypeClass *> const &) const
template bool VectorClass<AircraftTypeClass *>::operator==(VectorClass<AircraftTypeClass *> const &) const;
// gamemd 0x4EDB00 VectorClass<AircraftTypeClass *>::SetCapacity(int, AircraftTypeClass * *)
template bool VectorClass<AircraftTypeClass *>::SetCapacity(int, AircraftTypeClass * *);
// gamemd 0x4EDC40 DynamicVectorClass<AircraftTypeClass *>::SetCapacity(int, AircraftTypeClass * *)
template bool DynamicVectorClass<AircraftTypeClass *>::SetCapacity(int, AircraftTypeClass * *);
// gamemd 0x4EDBB0 VectorClass<AircraftTypeClass *>::Clear()
template void VectorClass<AircraftTypeClass *>::Clear();
// gamemd 0x4E8DE0 DynamicVectorClass<AircraftTypeClass *>::Clear()
template void DynamicVectorClass<AircraftTypeClass *>::Clear();
// gamemd 0x4EDBE0 VectorClass<AircraftTypeClass *>::FindItemIndex(AircraftTypeClass * const &) const
template int VectorClass<AircraftTypeClass *>::FindItemIndex(AircraftTypeClass * const &) const;
// gamemd 0x4EDCF0 DynamicVectorClass<AircraftTypeClass *>::FindItemIndex(AircraftTypeClass * const &) const
template int DynamicVectorClass<AircraftTypeClass *>::FindItemIndex(AircraftTypeClass * const &) const;
// gamemd 0x4EDC20 VectorClass<AircraftTypeClass *>::GetItemIndex(AircraftTypeClass * const *) const
// gamemd 0x4E8E10 VectorClass<AircraftTypeClass *>::GetItemIndex(AircraftTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<AircraftTypeClass *>::GetItemIndex(AircraftTypeClass * const *) const;
// gamemd 0x4E8E30 VectorClass<AircraftTypeClass *>::GetItem(int) const
template AircraftTypeClass * VectorClass<AircraftTypeClass *>::GetItem(int) const;

// The vector functions the executable holds for AircraftTypeClass const *:
// each is a template body of runtime/vectorclass.h again (tools/vectors.py
// compared its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x512B80 VectorClass<AircraftTypeClass const *>::~VectorClass() (deleting)
// gamemd 0x5135C0 DynamicVectorClass<AircraftTypeClass const *>::~DynamicVectorClass() (deleting)
// gamemd 0x512A90 TypeList<AircraftTypeClass const *>::~TypeList() (deleting)
template VectorClass<AircraftTypeClass const *>::~VectorClass();
// gamemd 0x5133E0 VectorClass<AircraftTypeClass const *>::operator==(VectorClass<AircraftTypeClass const *> const &) const
template bool VectorClass<AircraftTypeClass const *>::operator==(VectorClass<AircraftTypeClass const *> const &) const;
// gamemd 0x513500 VectorClass<AircraftTypeClass const *>::FindItemIndex(AircraftTypeClass const * const &) const
template int VectorClass<AircraftTypeClass const *>::FindItemIndex(AircraftTypeClass const * const &) const;
// gamemd 0x513540 VectorClass<AircraftTypeClass const *>::GetItemIndex(AircraftTypeClass const * const *) const
// gamemd 0x5129C0 VectorClass<AircraftTypeClass const *>::GetItemIndex(AircraftTypeClass const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<AircraftTypeClass const *>::GetItemIndex(AircraftTypeClass const * const *) const;
// gamemd 0x5129E0 VectorClass<AircraftTypeClass const *>::GetItem(int) const
template AircraftTypeClass const * VectorClass<AircraftTypeClass const *>::GetItem(int) const;
