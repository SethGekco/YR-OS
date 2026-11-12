// VERIFIES 0x588F50 (VectorClass<PassabilityType>::GetItem(int) const)
// VERIFIES 0x589EB0 (VectorClass<PassabilityType>::operator==(VectorClass<PassabilityType> const &) const)
// VERIFIES 0x589EF0 (VectorClass<PassabilityType>::SetCapacity(int, PassabilityType *))
// VERIFIES 0x589FA0 (VectorClass<PassabilityType>::Clear())
// VERIFIES 0x589FD0 (VectorClass<PassabilityType>::FindItemIndex(PassabilityType const &) const)
// VERIFIES 0x58A010 (VectorClass<PassabilityType>::GetItemIndex(PassabilityType const *) const)
// VERIFIES 0x58AA90 (VectorClass<PassabilityType>::~VectorClass(), deleting)
// VERIFIES 0x588F00 (DynamicVectorClass<PassabilityType>::Clear())
// VERIFIES 0x588F30 (VectorClass<PassabilityType>::GetItemIndex(PassabilityType const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x58A030 (DynamicVectorClass<PassabilityType>::SetCapacity(int, PassabilityType *))
// VERIFIES 0x58A0E0 (DynamicVectorClass<PassabilityType>::FindItemIndex(PassabilityType const &) const)
// VERIFIES 0x58AAE0 (DynamicVectorClass<PassabilityType>::~DynamicVectorClass(), deleting)
// VERIFIES 0x58A7B0 (VectorClass<HashObject<unsigned int, unsigned int>>::Clear())
// VERIFIES 0x58A820 (VectorClass<HashObject<unsigned int, unsigned int>>::GetItemIndex(HashObject<unsigned int, unsigned int> const *) const)
// VERIFIES 0x58AB30 (VectorClass<HashObject<unsigned int, unsigned int>>::~VectorClass(), deleting)
// VERIFIES 0x588F60 (DynamicVectorClass<HashObject<unsigned int, unsigned int>>::Clear())
// VERIFIES 0x588F90 (VectorClass<HashObject<unsigned int, unsigned int>>::GetItemIndex(HashObject<unsigned int, unsigned int> const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x58A9F0 (VectorClass<HashObject<unsigned int, SubzoneConnectionStruct>>::Clear())
// VERIFIES 0x58AA60 (VectorClass<HashObject<unsigned int, SubzoneConnectionStruct>>::GetItemIndex(HashObject<unsigned int, SubzoneConnectionStruct> const *) const)
// VERIFIES 0x58AB80 (VectorClass<HashObject<unsigned int, SubzoneConnectionStruct>>::~VectorClass(), deleting)
// VERIFIES 0x588FD0 (DynamicVectorClass<HashObject<unsigned int, SubzoneConnectionStruct>>::Clear())
// VERIFIES 0x589000 (VectorClass<HashObject<unsigned int, SubzoneConnectionStruct>>::GetItemIndex(HashObject<unsigned int, SubzoneConnectionStruct> const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x588CC0 (VectorClass<SubzoneConnectionStruct>::GetItemIndex(SubzoneConnectionStruct const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x5890B0 (DynamicVectorClass<SubzoneConnectionStruct>::~DynamicVectorClass(), deleting)
// VERIFIES 0x589A30 (VectorClass<SubzoneTrackingStruct>::GetItemIndex(SubzoneTrackingStruct const *) const)
// VERIFIES 0x588DE0 (VectorClass<SubzoneTrackingStruct>::GetItemIndex(SubzoneTrackingStruct const *) const, the DynamicVectorClass vtable copy)
//
// The map's vector functions claimed in wave 12b (middle range), by
// tools/vectors.py's showing: each is the template body of
// runtime/vectorclass.h again (ledger/vectors.tsv names the converted
// instantiation its normalized pseudocode equals). The checks are the
// shared ones of w9v_vectors.h, by hand from the template bodies; the
// comment above each call lists the addresses it pins.
#include "w9v_vectors.h"

#include "map/mapclass.h"
#include "runtime/hashtable.h"

int main()
{
	using namespace w9v;

	// 0x588F50, 0x589EB0, 0x589EF0, 0x589FA0, 0x589FD0, 0x58A010, 0x58AA90
	TestVector<PassabilityType>("PassabilityType");
	// 0x588F00, 0x588F30, 0x58A030, 0x58A0E0, 0x58AAE0
	TestDynamic<PassabilityType>("PassabilityType");

	// 0x58A7B0, 0x58A820, 0x58AB30
	TestVectorStorage<HashObject<unsigned, unsigned>>("HashObject<unsigned int, unsigned int>");
	// 0x588F60, 0x588F90 (and 0x58AB30 through the derived class)
	TestDynamicStorage<HashObject<unsigned, unsigned>>("HashObject<unsigned int, unsigned int>");

	// 0x58A9F0, 0x58AA60, 0x58AB80
	TestVectorStorage<HashObject<unsigned, SubzoneConnectionStruct>>("HashObject<unsigned int, SubzoneConnectionStruct>");
	// 0x588FD0, 0x589000 (and 0x58AB80 through the derived class)
	TestDynamicStorage<HashObject<unsigned, SubzoneConnectionStruct>>("HashObject<unsigned int, SubzoneConnectionStruct>");

	// 0x588CC0, 0x5890B0
	TestDynamicStorage<SubzoneConnectionStruct>("SubzoneConnectionStruct");

	// 0x589A30, 0x588DE0: the distance from the first item (the executable
	// divides by the element's 0x24 bytes); 0 when the vector is not
	// initialized.
	{
		DynamicVectorClass<SubzoneTrackingStruct> list;
		list.SetCapacity(4);
		VectorClass<SubzoneTrackingStruct> const & base = list;
		Check("SubzoneTrackingStruct: GetItemIndex", base.GetItemIndex(&list.Items[3]) == 3
			&& base.GetItemIndex(&list.Items[0]) == 0);
		list.IsInitialized = false;
		Check("SubzoneTrackingStruct: GetItemIndex of an uninitialized vector", base.GetItemIndex(&list.Items[3]) == 0);
		list.IsInitialized = true;
	}
	return Finish();
}
