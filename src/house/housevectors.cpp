// The vector members the executable has of its own for HouseClass's two
// 8-byte element types, AngerStruct and ScoutStruct (house/houseclass.h).
#include "house/houseclass.h"

#include "runtime/vectorbuilt.h"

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
