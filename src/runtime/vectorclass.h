#pragma once

#include <cstddef>
#include <new>

// The game's array containers (names from YRpp ArrayClasses.h). Only the
// members the converted functions touch are declared; the remaining virtual
// functions of the original (operator==, VectorClass's own SetCapacity, ...)
// are not yet (MERGE when they are converted). Each template function below
// is converted from one of its instantiations in the executable (the
// element types are all 4 bytes wide there).

template<class T>
class VectorClass
{
public:
	VectorClass(int capacity = 0, T * items = nullptr);

	// A copy with storage of its own (the other's whole capacity). The
	// executable has it only inlined into DynamicVectorClass's copy
	// constructor (0x4779E0).
	VectorClass(VectorClass const & other);
	// Slot 0 of the vtable. The original frees `Items` when IsAllocated; that
	// destructor is not converted here.
	virtual ~VectorClass() = default;

	// Slot 2 (+0x08). Resizes the storage to `capacity` elements, keeping
	// the ones that fit; with `items` the caller's buffer is used instead
	// of a new block. Zero clears the vector. False when the block could
	// not be had. (Slot 1, operator==, is not declared.)
	virtual bool SetCapacity(int capacity, T * items = nullptr);

	// Slot 3 (+0x0C). Frees the storage when it is owned and forgets the
	// capacity. Storage the caller supplied is kept pointed at.
	virtual void Clear();

	// Takes a copy of the other vector's storage (its whole capacity).
	VectorClass & operator=(VectorClass const & other);

	T * Items;          // +0x04
	int Capacity;       // +0x08
	bool IsInitialized; // +0x0C
	bool IsAllocated;   // +0x0D
};

template<class T>
class DynamicVectorClass : public VectorClass<T>
{
public:
	DynamicVectorClass() = default;

	// A copy with storage of its own; Count and CapacityIncrement are the
	// other's.
	DynamicVectorClass(DynamicVectorClass const & other);

	// Memberwise over VectorClass's assignment (0x478720), as before the
	// copy constructor was declared.
	DynamicVectorClass & operator=(DynamicVectorClass const & other) = default;

	// Slot 2 (+0x08). As VectorClass's, and the Count is cut to the new
	// capacity.
	bool SetCapacity(int capacity, T * items = nullptr) override;

	// Slot 3 (+0x0C).
	void Clear() override;

	// Slot 4 (+0x10). The index of the first equal item, or -1.
	virtual int FindItemIndex(T const & item) const;

	// Appends, growing by CapacityIncrement when full. False when the vector
	// is full and may not grow (storage not its own, no increment, or no
	// memory).
	bool AddItem(T const & item);

	// Removes the item at `index`, closing the gap. False when out of range.
	bool RemoveItem(int index);

	int Count = 0;              // +0x10
	int CapacityIncrement = 10; // +0x14
};

// Counts by index with their sum (YRpp ArrayClasses.h, CounterClass), 0x14
// bytes; HouseClass keeps twelve, indexed by a type's ArrayIndex. The vtable
// (0x7E5C54, 7 slots) has VectorClass<int>'s entries but for the destructor
// (0x49FCE0, not converted, as VectorClass's) and Clear.
class CounterClass : public VectorClass<int>
{
public:
	// Slot 3 (+0x0C): every count and the total back to 0; the storage is
	// kept.
	void Clear() override;

	// The count at `index`. A vector too short for it is first grown to
	// index + 10 counts, the new ones zeroed; 0 when that fails. The index
	// is not checked against 0.
	int GetItemCount(int index);

	// The sum of the counts (a bare read of +0x10). Named by behavior.
	// gamemd 0x49FB60 CounterClass::GetTotal() const (?)
	int GetTotal() const { return Total; }

	int Total = 0; // +0x10
};

// Three instantiations of the same constructor exist in the executable, for
// word-sized element types.
// gamemd 0x42FCB0 VectorClass<T>::VectorClass(int, T *)
// gamemd 0x477BE0 VectorClass<T>::VectorClass(int, T *)
// gamemd 0x40BD00 VectorClass<T>::VectorClass(int, T *)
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

// VectorClass's copy constructor as 0x4779E0 has it inlined: an empty
// vector first, then the assignment operator's body (0x478720). The Clear
// that body starts with is a direct call of VectorClass's (0x477D20), which
// finds nothing to free in the empty vector and is left out here.
template<class T>
VectorClass<T>::VectorClass(VectorClass<T> const & other)
	: Items(nullptr)
	, Capacity(0)
	, IsInitialized(true)
	, IsAllocated(false)
{
	if (this != &other) {
		Capacity = other.Capacity;
		if (Capacity != 0) {
			Items = static_cast<T *>(::operator new(static_cast<std::size_t>(Capacity) * sizeof(T), std::nothrow));
			if (Items != nullptr) {
				IsAllocated = true;
				for (int i = 0; i < Capacity; ++i) {
					Items[i] = other.Items[i];
				}
			}
			// Quirk, as in the assignment: with no memory, Capacity keeps
			// the other's value over a null, unowned Items.
		}
	}
}

// The instantiation for int (HouseClass::CanBuild copies a type's
// prerequisite list with it). Quirk kept: a vector copied from itself
// (possible only with placement new) keeps the empty storage but still
// reads its own Count and CapacityIncrement.
// gamemd 0x4779E0 DynamicVectorClass<T>::DynamicVectorClass(DynamicVectorClass<T> const &)
template<class T>
DynamicVectorClass<T>::DynamicVectorClass(DynamicVectorClass<T> const & other)
	: VectorClass<T>(other)
	, Count(other.Count)
	, CapacityIncrement(other.CapacityIncrement)
{
}

// gamemd 0x40B9A0 VectorClass<T>::SetCapacity(int, T *)
// (the instantiation behind RadioClass::RadioLinks' vtable at 0x7E180C)
template<class T>
bool VectorClass<T>::SetCapacity(int capacity, T * items)
{
	if (capacity == 0) {
		Clear(); // through the vtable
		return true;
	}
	IsInitialized = false;
	T * block = items;
	if (items == nullptr) {
		block = static_cast<T *>(::operator new(static_cast<std::size_t>(capacity) * sizeof(T), std::nothrow));
	}
	IsInitialized = true;
	if (block == nullptr) {
		return false;
	}
	if (Items != nullptr) {
		// The items that fit the new block (min of old and new capacity)
		// are copied over.
		int const kept = (capacity < Capacity) ? capacity : Capacity;
		for (int i = 0; i < kept; ++i) {
			block[i] = Items[i];
		}
		if (IsAllocated) {
			::operator delete(Items);
			Items = nullptr;
		}
	}
	Items = block;
	Capacity = capacity;
	IsAllocated = (items == nullptr);
	return true;
}

// Three instantiations of the same body exist in the executable.
// gamemd 0x477D20 VectorClass<T>::Clear()
// gamemd 0x42F7C0 VectorClass<T>::Clear()
// gamemd 0x40BA50 VectorClass<T>::Clear()
template<class T>
void VectorClass<T>::Clear()
{
	if (Items != nullptr && IsAllocated) {
		::operator delete(Items);
		Items = nullptr;
	}
	// Quirk: a caller-supplied block stays in Items with Capacity 0.
	IsAllocated = false;
	Capacity = 0;
}

// gamemd 0x478720 VectorClass<T>::operator=(VectorClass<T> const &)
template<class T>
VectorClass<T> & VectorClass<T>::operator=(VectorClass<T> const & other)
{
	if (this != &other) {
		Clear(); // through the vtable: a DynamicVectorClass also drops its Count
		Capacity = other.Capacity;
		if (Capacity == 0) {
			Items = nullptr;
			IsAllocated = false;
		} else {
			Items = static_cast<T *>(::operator new(static_cast<std::size_t>(Capacity) * sizeof(T), std::nothrow));
			if (Items != nullptr) {
				IsAllocated = true;
				for (int i = 0; i < Capacity; ++i) {
					Items[i] = other.Items[i];
				}
			}
			// Quirk: with no memory, Capacity keeps the other's value over a
			// null, unowned Items.
		}
	}
	// The pseudocode shows no return value; the register still holds `this`.
	return *this;
}

// gamemd 0x477E10 DynamicVectorClass<T>::SetCapacity(int, T *)
template<class T>
bool DynamicVectorClass<T>::SetCapacity(int capacity, T * items)
{
	if (capacity == 0) {
		Clear(); // through the vtable
	} else {
		this->IsInitialized = false;
		T * block = items;
		if (items == nullptr) {
			block = static_cast<T *>(::operator new(static_cast<std::size_t>(capacity) * sizeof(T), std::nothrow));
		}
		this->IsInitialized = true;
		if (block == nullptr) {
			return false;
		}
		if (this->Items != nullptr) {
			// The items that fit the new block (min of old and new capacity,
			// not Count) are copied over.
			int const kept = (capacity < this->Capacity) ? capacity : this->Capacity;
			for (int i = 0; i < kept; ++i) {
				block[i] = this->Items[i];
			}
			if (this->IsAllocated) {
				::operator delete(this->Items);
				this->Items = nullptr;
			}
		}
		this->Items = block;
		this->Capacity = capacity;
		this->IsAllocated = (items == nullptr);
	}
	if (this->Capacity < this->Count) {
		this->Count = this->Capacity;
	}
	return true;
}

// gamemd 0x40B640 DynamicVectorClass<T>::Clear()
template<class T>
void DynamicVectorClass<T>::Clear()
{
	this->Count = 0;
	// VectorClass::Clear inlined.
	if (this->Items != nullptr && this->IsAllocated) {
		::operator delete(this->Items);
		this->Items = nullptr;
	}
	this->IsAllocated = false;
	this->Capacity = 0;
}

// gamemd 0x40BB90 DynamicVectorClass<T>::FindItemIndex(T const &) const
template<class T>
int DynamicVectorClass<T>::FindItemIndex(T const & item) const
{
	for (int i = 0; i < this->Count; ++i) {
		if (this->Items[i] == item) {
			return i;
		}
	}
	return -1;
}

// Two instantiations: one takes the item by reference, the other (0x439030)
// by value and returns nothing.
// gamemd 0x477EC0 DynamicVectorClass<T>::AddItem(T const &)
// gamemd 0x439030 DynamicVectorClass<T>::AddItem(T)
template<class T>
bool DynamicVectorClass<T>::AddItem(T const & item)
{
	if (this->Capacity <= this->Count) {
		// A full vector grows only when its storage is its own (or it has
		// none yet) and it has an increment.
		if ((!this->IsAllocated && this->Capacity != 0) || this->CapacityIncrement <= 0) {
			return false;
		}
		if (!SetCapacity(this->Capacity + this->CapacityIncrement, nullptr)) { // through the vtable
			return false;
		}
	}
	this->Items[this->Count++] = item;
	return true;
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
