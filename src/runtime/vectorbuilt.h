#pragma once

#include "runtime/vectorclass.h"

#include <new>

// SetCapacity as the executable has it for element types with a
// constructor (AngerStruct, ScoutStruct, ZoneConnectionClass, ...): every
// element of the new storage is built (T{}) before the old items are
// copied over, and a caller's buffer is built over as well. The template
// bodies of runtime/vectorclass.h (converted from instantiations over
// 4-byte scalars) leave new storage raw. An element type's own
// specialization of the vector member forwards here and carries the
// marker.

template<class T>
T * Vector_NewBuiltBlock(int capacity, T * items)
{
	T * block = items;
	if (items == nullptr) {
		block = static_cast<T *>(::operator new(static_cast<std::size_t>(capacity) * sizeof(T), std::nothrow));
	}
	if (block != nullptr) {
		for (int i = 0; i < capacity; ++i) {
			new (&block[i]) T{};
		}
	}
	return block;
}

// VectorClass<T>::SetCapacity.
template<class T>
bool Vector_SetCapacityBuilt(VectorClass<T> & vector, int capacity, T * items)
{
	if (capacity == 0) {
		vector.Clear(); // through the vtable
		return true;
	}
	vector.IsInitialized = false;
	T * const block = Vector_NewBuiltBlock(capacity, items);
	vector.IsInitialized = true;
	if (block == nullptr) {
		return false;
	}
	if (vector.Items != nullptr) {
		int const kept = (capacity < vector.Capacity) ? capacity : vector.Capacity;
		for (int i = 0; i < kept; ++i) {
			block[i] = vector.Items[i];
		}
		if (vector.IsAllocated) {
			::operator delete(vector.Items);
			vector.Items = nullptr;
		}
	}
	vector.Items = block;
	vector.Capacity = capacity;
	vector.IsAllocated = (items == nullptr);
	return true;
}

// DynamicVectorClass<T>::SetCapacity: the same, and the Count is cut to
// the new capacity.
template<class T>
bool DynamicVector_SetCapacityBuilt(DynamicVectorClass<T> & vector, int capacity, T * items)
{
	if (capacity == 0) {
		vector.Clear(); // through the vtable
	} else {
		vector.IsInitialized = false;
		T * const block = Vector_NewBuiltBlock(capacity, items);
		vector.IsInitialized = true;
		if (block == nullptr) {
			return false;
		}
		if (vector.Items != nullptr) {
			int const kept = (capacity < vector.Capacity) ? capacity : vector.Capacity;
			for (int i = 0; i < kept; ++i) {
				block[i] = vector.Items[i];
			}
			if (vector.IsAllocated) {
				::operator delete(vector.Items);
				vector.Items = nullptr;
			}
		}
		vector.Items = block;
		vector.Capacity = capacity;
		vector.IsAllocated = (items == nullptr);
	}
	if (vector.Capacity < vector.Count) {
		vector.Count = vector.Capacity;
	}
	return true;
}
