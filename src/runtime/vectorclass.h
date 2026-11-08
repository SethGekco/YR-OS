#pragma once

#include <cstddef>
#include <new>

// The game's array containers (names from YRpp ArrayClasses.h). Only the
// members the converted functions touch are declared; the virtual functions
// of the original (SetCapacity, Clear, ...) are not yet (MERGE when they
// are converted).

template<class T>
class VectorClass
{
public:
	VectorClass(int capacity = 0, T * items = nullptr);
	// Slot 0 of the vtable. The original frees `Items` when IsAllocated; that
	// destructor is not converted here.
	virtual ~VectorClass() = default;

	T * Items;          // +0x04
	int Capacity;       // +0x08
	bool IsInitialized; // +0x0C
	bool IsAllocated;   // +0x0D
};

template<class T>
class DynamicVectorClass : public VectorClass<T>
{
public:
	// Removes the item at `index`, closing the gap. False when out of range.
	bool RemoveItem(int index);

	int Count = 0;              // +0x10
	int CapacityIncrement = 10; // +0x14
};

// Two instantiations of the same constructor exist in the executable, for
// two word-sized element types.
// gamemd 0x42FCB0 VectorClass<T>::VectorClass(int, T *)
// gamemd 0x477BE0 VectorClass<T>::VectorClass(int, T *)
template<class T>
VectorClass<T>::VectorClass(int capacity, T * items)
	: Items(nullptr)
	, Capacity(capacity)
	, IsInitialized(true)
	, IsAllocated(false)
{
	if (capacity != 0) {
		if (items != nullptr) {
			Items = items;
		} else {
			// The original asks its allocator for capacity * 4 raw bytes (no
			// element constructors) and records the block as owned even when
			// the allocator returned null.
			Items = static_cast<T *>(::operator new(static_cast<std::size_t>(capacity) * sizeof(T), std::nothrow));
			IsAllocated = true;
		}
	}
}

// gamemd 0x45ADD0 DynamicVectorClass<T>::RemoveItem(int)
template<class T>
bool DynamicVectorClass<T>::RemoveItem(int index)
{
	// Only the upper bound is checked: a negative index passes and the loop
	// below would then write before the array, in the original as well.
	if (this->Count <= index) {
		return false;
	}
	--this->Count;
	for (int i = index + 1; i <= this->Count; ++i) {
		this->Items[i - 1] = this->Items[i];
	}
	return true;
}
