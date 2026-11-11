#include "housetype/housetypeclass.h"

#include "platform/com.h"
#include "text/stricmp.h"
#include "types/technotypeclass.h"

HouseTypeClass ** HouseTypeClass::ArrayItems = nullptr;
int HouseTypeClass::ArrayCount = 0;

// gamemd 0x5117D0 HouseTypeClass::FindIndexOfName(const char*)
int HouseTypeClass::FindIndexOfName(char const * name)
{
	// "<random>" is tested first, before the null check (a null name would
	// fault there in the original).
	if (name != nullptr && Game_stricmp(name, "<random>") == 0) {
		return -2;
	}
	if (name != nullptr) {
		for (int index = 0; index < ArrayCount; ++index) {
			HouseTypeClass const * type = ArrayItems[index];
			if (Game_stricmp(type->Name, name) == 0 || Game_stricmp(type->ID, name) == 0) {
				return type->ArrayIndex;
			}
		}
	}
	return -1;
}

// The second address is the entry of the interface at +0x04 (`this` moved
// back four bytes, then a jump).
// gamemd 0x5125A0 HouseTypeClass::QueryInterface(REFIID, void **)
// gamemd 0x5139E0 HouseTypeClass::QueryInterface(REFIID, void **)
long HouseTypeClass::QueryInterface(ClassID const & interfaceId, void ** out)
{
	// The ids at 0x7F7C90, 0x7F7C70, 0x7F7C80 and 0x7E9AE0.
	static ClassID const IUnknownId{0x00000000u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
	static ClassID const IPersistId{0x0000010Cu, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
	static ClassID const IPersistStreamId{0x00000109u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
	static ClassID const IRTTITypeInfoId{0x170DAC82u, 0x12E4, 0x11D2, {0x81, 0x75, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};

	if (out == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	*out = nullptr;
	// All four are compared, in this order, each as four dwords; the first
	// three answer the object, the fourth the interface at +0x04 (the same
	// object here).
	if (Platform_SameId(interfaceId, IUnknownId)) {
		*out = this;
	}
	if (Platform_SameId(interfaceId, IPersistId)) {
		*out = this;
	}
	if (Platform_SameId(interfaceId, IPersistStreamId)) {
		*out = this;
	}
	if (Platform_SameId(interfaceId, IRTTITypeInfoId)) {
		*out = this;
	}
	if (*out == nullptr) {
		return static_cast<long>(0x80004002u); // E_NOINTERFACE
	}
	AddRef(); // through the vtable
	return 0; // S_OK
}

// gamemd 0x512640 HouseTypeClass::GetClassID(CLSID *) const
long HouseTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 1DD43928, 11D2046B, 6000A4AC, B55B0508.
	*id = ClassID{0x1DD43928u, 0x046B, 0x11D2, {0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x512570 HouseTypeClass::GetSizeMax(ULARGE_INTEGER *) const
long HouseTypeClass::GetSizeMax(unsigned long long * size) const
{
	if (size == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	*size = 0x1B4; // the constant, not Size() + 4 worked out
	return 0;
}

// w7b vector instantiations. The executable holds these members of the
// vector templates as functions of their own next to HouseTypeClass; each
// is, instruction for instruction after renaming, the template body
// converted in runtime/vectorclass.h (SetCapacity 0x40B9A0 / 0x477E10,
// Clear 0x477D20 / 0x40B640, FindItemIndex 0x40BB90, the constructor
// 0x477BE0), compared mechanically on the pseudocode.
class AircraftTypeClass;
class InfantryTypeClass;
class UnitTypeClass;
// gamemd 0x513420 VectorClass<AircraftTypeClass const *>::SetCapacity(int, AircraftTypeClass const * *)
template bool VectorClass<AircraftTypeClass const *>::SetCapacity(int, AircraftTypeClass const * *);
// gamemd 0x5134D0 VectorClass<AircraftTypeClass const *>::Clear()
template void VectorClass<AircraftTypeClass const *>::Clear();
// gamemd 0x513610 DynamicVectorClass<AircraftTypeClass const *>::SetCapacity(int, AircraftTypeClass const * *)
template bool DynamicVectorClass<AircraftTypeClass const *>::SetCapacity(int, AircraftTypeClass const * *);
// gamemd 0x512990 DynamicVectorClass<AircraftTypeClass const *>::Clear()
template void DynamicVectorClass<AircraftTypeClass const *>::Clear();
// gamemd 0x513710 DynamicVectorClass<AircraftTypeClass const *>::FindItemIndex(AircraftTypeClass const * const &) const
template int DynamicVectorClass<AircraftTypeClass const *>::FindItemIndex(AircraftTypeClass const * const &) const;
// gamemd 0x512C80 VectorClass<InfantryTypeClass const *>::SetCapacity(int, InfantryTypeClass const * *)
template bool VectorClass<InfantryTypeClass const *>::SetCapacity(int, InfantryTypeClass const * *);
// gamemd 0x512D30 VectorClass<InfantryTypeClass const *>::Clear()
template void VectorClass<InfantryTypeClass const *>::Clear();
// gamemd 0x512E70 DynamicVectorClass<InfantryTypeClass const *>::SetCapacity(int, InfantryTypeClass const * *)
template bool DynamicVectorClass<InfantryTypeClass const *>::SetCapacity(int, InfantryTypeClass const * *);
// gamemd 0x5128A0 DynamicVectorClass<InfantryTypeClass const *>::Clear()
template void DynamicVectorClass<InfantryTypeClass const *>::Clear();
// gamemd 0x512F70 DynamicVectorClass<InfantryTypeClass const *>::FindItemIndex(InfantryTypeClass const * const &) const
template int DynamicVectorClass<InfantryTypeClass const *>::FindItemIndex(InfantryTypeClass const * const &) const;
// gamemd 0x513050 VectorClass<UnitTypeClass const *>::SetCapacity(int, UnitTypeClass const * *)
template bool VectorClass<UnitTypeClass const *>::SetCapacity(int, UnitTypeClass const * *);
// gamemd 0x513100 VectorClass<UnitTypeClass const *>::Clear()
template void VectorClass<UnitTypeClass const *>::Clear();
// gamemd 0x513240 DynamicVectorClass<UnitTypeClass const *>::SetCapacity(int, UnitTypeClass const * *)
template bool DynamicVectorClass<UnitTypeClass const *>::SetCapacity(int, UnitTypeClass const * *);
// gamemd 0x512900 DynamicVectorClass<UnitTypeClass const *>::Clear()
template void DynamicVectorClass<UnitTypeClass const *>::Clear();
// gamemd 0x513340 DynamicVectorClass<UnitTypeClass const *>::FindItemIndex(UnitTypeClass const * const &) const
template int DynamicVectorClass<UnitTypeClass const *>::FindItemIndex(UnitTypeClass const * const &) const;

#include "runtime/vectorclass.h"

// The vector functions the executable holds for HouseTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F02F0 VectorClass<HouseTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0340 DynamicVectorClass<HouseTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<HouseTypeClass *>::~VectorClass();
// gamemd 0x4EC7C0 VectorClass<HouseTypeClass *>::operator==(VectorClass<HouseTypeClass *> const &) const
template bool VectorClass<HouseTypeClass *>::operator==(VectorClass<HouseTypeClass *> const &) const;
// gamemd 0x4EC800 VectorClass<HouseTypeClass *>::SetCapacity(int, HouseTypeClass * *)
template bool VectorClass<HouseTypeClass *>::SetCapacity(int, HouseTypeClass * *);
// gamemd 0x4EC940 DynamicVectorClass<HouseTypeClass *>::SetCapacity(int, HouseTypeClass * *)
template bool DynamicVectorClass<HouseTypeClass *>::SetCapacity(int, HouseTypeClass * *);
// gamemd 0x4EC8B0 VectorClass<HouseTypeClass *>::Clear()
template void VectorClass<HouseTypeClass *>::Clear();
// gamemd 0x4E8AE0 DynamicVectorClass<HouseTypeClass *>::Clear()
template void DynamicVectorClass<HouseTypeClass *>::Clear();
// gamemd 0x4EC8E0 VectorClass<HouseTypeClass *>::FindItemIndex(HouseTypeClass * const &) const
template int VectorClass<HouseTypeClass *>::FindItemIndex(HouseTypeClass * const &) const;
// gamemd 0x4EC9F0 DynamicVectorClass<HouseTypeClass *>::FindItemIndex(HouseTypeClass * const &) const
template int DynamicVectorClass<HouseTypeClass *>::FindItemIndex(HouseTypeClass * const &) const;
// gamemd 0x4EC920 VectorClass<HouseTypeClass *>::GetItemIndex(HouseTypeClass * const *) const
// gamemd 0x4E8B10 VectorClass<HouseTypeClass *>::GetItemIndex(HouseTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<HouseTypeClass *>::GetItemIndex(HouseTypeClass * const *) const;
// gamemd 0x4E8B30 VectorClass<HouseTypeClass *>::GetItem(int) const
template HouseTypeClass * VectorClass<HouseTypeClass *>::GetItem(int) const;
