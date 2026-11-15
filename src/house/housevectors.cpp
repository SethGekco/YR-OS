// The vector members the executable has of its own for HouseClass's two
// 8-byte element types, AngerStruct and ScoutStruct (house/houseclass.h).
#include "house/houseclass.h"

#include "runtime/vectorbuilt.h"

// The (capacity, items) constructor: the template's, with every element
// of the storage built as zeroes (both fields; ScoutStruct's flag as one
// byte), the caller's buffer as well as a new block. A new block is counted
// as owned even when the allocator returned null.

// gamemd 0x5106E0 VectorClass<AngerStruct>::VectorClass(int, AngerStruct *)
template<>
VectorClass<AngerStruct>::VectorClass(int capacity, AngerStruct * items)
	: Items(nullptr)
	, Capacity(capacity)
	, IsInitialized(true)
	, IsAllocated(false)
{
	if (capacity != 0) {
		Items = Vector_NewBuiltBlock(capacity, items);
		IsAllocated = (items == nullptr);
	}
}

// gamemd 0x510780 VectorClass<ScoutStruct>::VectorClass(int, ScoutStruct *)
template<>
VectorClass<ScoutStruct>::VectorClass(int capacity, ScoutStruct * items)
	: Items(nullptr)
	, Capacity(capacity)
	, IsInitialized(true)
	, IsAllocated(false)
{
	if (capacity != 0) {
		Items = Vector_NewBuiltBlock(capacity, items);
		IsAllocated = (items == nullptr);
	}
}

// SetCapacity: every element of the new storage is built as zeroes first
// (runtime/vectorbuilt.h).

// gamemd 0x50EEE0 VectorClass<AngerStruct>::SetCapacity(int, AngerStruct *)
template<>
bool VectorClass<AngerStruct>::SetCapacity(int capacity, AngerStruct * items)
{
	return Vector_SetCapacityBuilt(*this, capacity, items);
}

// gamemd 0x50F070 DynamicVectorClass<AngerStruct>::SetCapacity(int, AngerStruct *)
template<>
bool DynamicVectorClass<AngerStruct>::SetCapacity(int capacity, AngerStruct * items)
{
	return DynamicVector_SetCapacityBuilt(*this, capacity, items);
}

// gamemd 0x50F210 VectorClass<ScoutStruct>::SetCapacity(int, ScoutStruct *)
template<>
bool VectorClass<ScoutStruct>::SetCapacity(int capacity, ScoutStruct * items)
{
	return Vector_SetCapacityBuilt(*this, capacity, items);
}

// gamemd 0x50F3A0 DynamicVectorClass<ScoutStruct>::SetCapacity(int, ScoutStruct *)
template<>
bool DynamicVectorClass<ScoutStruct>::SetCapacity(int capacity, ScoutStruct * items)
{
	return DynamicVector_SetCapacityBuilt(*this, capacity, items);
}

// The template's bodies with the structs' own copies and comparisons (both
// fields of each; ScoutStruct's flag as one byte).
// gamemd 0x50E5B0 VectorClass<AngerStruct>::GetItem(int) const
template AngerStruct VectorClass<AngerStruct>::GetItem(int) const;
// gamemd 0x50EE80 VectorClass<AngerStruct>::operator==(VectorClass<AngerStruct> const &) const
template bool VectorClass<AngerStruct>::operator==(VectorClass<AngerStruct> const &) const;
// gamemd 0x50F000 VectorClass<AngerStruct>::FindItemIndex(AngerStruct const &) const
template int VectorClass<AngerStruct>::FindItemIndex(AngerStruct const &) const;
// gamemd 0x50F170 DynamicVectorClass<AngerStruct>::FindItemIndex(AngerStruct const &) const
template int DynamicVectorClass<AngerStruct>::FindItemIndex(AngerStruct const &) const;
// gamemd 0x50E620 VectorClass<ScoutStruct>::GetItem(int) const
template ScoutStruct VectorClass<ScoutStruct>::GetItem(int) const;
// gamemd 0x50F1B0 VectorClass<ScoutStruct>::operator==(VectorClass<ScoutStruct> const &) const
template bool VectorClass<ScoutStruct>::operator==(VectorClass<ScoutStruct> const &) const;
// gamemd 0x50F330 VectorClass<ScoutStruct>::FindItemIndex(ScoutStruct const &) const
template int VectorClass<ScoutStruct>::FindItemIndex(ScoutStruct const &) const;
// gamemd 0x50F4A0 DynamicVectorClass<ScoutStruct>::FindItemIndex(ScoutStruct const &) const
template int DynamicVectorClass<ScoutStruct>::FindItemIndex(ScoutStruct const &) const;

// The house's connection points (HouseClass's constructor; vtable 0x7E5D08):
// the template's body of runtime/vectorclass.h again.
// gamemd 0x5105F0 VectorClass<IConnectionPoint *>::VectorClass(int, IConnectionPoint * *)
template VectorClass<IConnectionPoint *>::VectorClass(int, IConnectionPoint * *);
