#include "unittype/unittypeclass.h"

DynamicVectorClass<UnitTypeClass *> UnitTypeClass::Array;

#include "game/initialvalues.h"
#include "rules/rulesclass.h"

// gamemd 0x747590 UnitTypeClass::vt_entry_78(CoordStruct *) const
CoordStruct * UnitTypeClass::vt_entry_78(CoordStruct * result) const
{
	// MaxDimension minus a quarter of it, the quarter rounded toward zero
	// (the sign-biased sar of a signed division by 4), capped at 60.
	int size = MaxDimension;
	size -= size / 4;
	if (size > 59) {
		size = 60;
	}
	*result = CoordStruct{size, size, size};
	return result;
}

// gamemd 0x7475D0 UnitTypeClass::Dimension2(CoordStruct *) const
CoordStruct * UnitTypeClass::Dimension2(CoordStruct * result) const
{
	*result = CoordStruct{0x100, 0x100, InitialValues::g_b1d138 * 2};
	return result;
}

// gamemd 0x747F20 UnitTypeClass::GetRepairStep() const
int UnitTypeClass::GetRepairStep() const
{
	return RulesClass::Instance->RepairStep;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for UnitTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0890 VectorClass<UnitTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F08E0 DynamicVectorClass<UnitTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<UnitTypeClass *>::~VectorClass();
// gamemd 0x4EDD20 VectorClass<UnitTypeClass *>::operator==(VectorClass<UnitTypeClass *> const &) const
template bool VectorClass<UnitTypeClass *>::operator==(VectorClass<UnitTypeClass *> const &) const;
// gamemd 0x4EDD60 VectorClass<UnitTypeClass *>::SetCapacity(int, UnitTypeClass * *)
template bool VectorClass<UnitTypeClass *>::SetCapacity(int, UnitTypeClass * *);
// gamemd 0x4EDEA0 DynamicVectorClass<UnitTypeClass *>::SetCapacity(int, UnitTypeClass * *)
template bool DynamicVectorClass<UnitTypeClass *>::SetCapacity(int, UnitTypeClass * *);
// gamemd 0x4EDE10 VectorClass<UnitTypeClass *>::Clear()
template void VectorClass<UnitTypeClass *>::Clear();
// gamemd 0x4E8E40 DynamicVectorClass<UnitTypeClass *>::Clear()
template void DynamicVectorClass<UnitTypeClass *>::Clear();
// gamemd 0x4EDE40 VectorClass<UnitTypeClass *>::FindItemIndex(UnitTypeClass * const &) const
template int VectorClass<UnitTypeClass *>::FindItemIndex(UnitTypeClass * const &) const;
// gamemd 0x4EDF50 DynamicVectorClass<UnitTypeClass *>::FindItemIndex(UnitTypeClass * const &) const
template int DynamicVectorClass<UnitTypeClass *>::FindItemIndex(UnitTypeClass * const &) const;
// gamemd 0x4EDE80 VectorClass<UnitTypeClass *>::GetItemIndex(UnitTypeClass * const *) const
// gamemd 0x4E8E70 VectorClass<UnitTypeClass *>::GetItemIndex(UnitTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<UnitTypeClass *>::GetItemIndex(UnitTypeClass * const *) const;
// gamemd 0x4E8E90 VectorClass<UnitTypeClass *>::GetItem(int) const
template UnitTypeClass * VectorClass<UnitTypeClass *>::GetItem(int) const;

// The vector functions the executable holds for UnitTypeClass const *: each is
// a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x512B30 VectorClass<UnitTypeClass const *>::~VectorClass() (deleting)
// gamemd 0x5131F0 DynamicVectorClass<UnitTypeClass const *>::~DynamicVectorClass() (deleting)
// gamemd 0x512A40 TypeList<UnitTypeClass const *>::~TypeList() (deleting)
template VectorClass<UnitTypeClass const *>::~VectorClass();
// gamemd 0x513010 VectorClass<UnitTypeClass const *>::operator==(VectorClass<UnitTypeClass const *> const &) const
template bool VectorClass<UnitTypeClass const *>::operator==(VectorClass<UnitTypeClass const *> const &) const;
// gamemd 0x513130 VectorClass<UnitTypeClass const *>::FindItemIndex(UnitTypeClass const * const &) const
template int VectorClass<UnitTypeClass const *>::FindItemIndex(UnitTypeClass const * const &) const;
// gamemd 0x513170 VectorClass<UnitTypeClass const *>::GetItemIndex(UnitTypeClass const * const *) const
// gamemd 0x512930 VectorClass<UnitTypeClass const *>::GetItemIndex(UnitTypeClass const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<UnitTypeClass const *>::GetItemIndex(UnitTypeClass const * const *) const;
// gamemd 0x512950 VectorClass<UnitTypeClass const *>::GetItem(int) const
template UnitTypeClass const * VectorClass<UnitTypeClass const *>::GetItem(int) const;

#include "runtime/gamenew.h"
#include "unit/unitclass.h"

// gamemd 0x747560 UnitTypeClass::CreateObject(HouseClass *)
ObjectClass * UnitTypeClass::CreateObject(HouseClass * owner)
{
	return GameNew<UnitClass>(this, owner); // operator new(0x8E8), 0x7353C0
}
