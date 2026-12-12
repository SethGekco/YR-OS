#pragma once

#include "platform/arraynew.h"
#include "runtime/fixes.h"
#include <cstddef>
#include <new>

struct IStream;

// The game's array containers (names from YRpp ArrayClasses.h). All seven
// vtable slots are declared. Each template function below is converted from
// one of its instantiations in the executable (the element types are all
// 4 bytes wide there); further markers on one definition are other
// instantiations with the same bytes (but for the call offsets). The
// shapes (which branch comes first, what is inline, `new T[n]`) are the
// ones VC6 compiles to the executable's bytes (tools/vc6/bytematch.py).

template<class T>
class VectorClass
{
public:
	VectorClass(int capacity = 0, T * items = nullptr);

	// A copy with storage of its own (the other's whole capacity). The
	// executable has it as a function for int (0x477B60) and inlined into
	// DynamicVectorClass's copy constructor (0x4779E0).
	VectorClass(VectorClass const & other);
	// Slot 0 of the vtable. Frees `Items` when the storage is the vector's
	// own.
	virtual ~VectorClass();

	// Slot 1 (+0x04). Equal capacities and every one of the `Capacity`
	// items equal (a DynamicVectorClass's Count is not looked at).
	virtual bool operator==(VectorClass const & other) const;

	// Slot 2 (+0x08). Resizes the storage to `capacity` elements, keeping
	// the ones that fit; with `items` the caller's buffer is used instead
	// of a new block. Zero clears the vector. False when the block could
	// not be had.
	virtual bool SetCapacity(int capacity, T * items = nullptr);

	// Slot 3 (+0x0C). Frees the storage when it is owned and forgets the
	// capacity. Storage the caller supplied is kept pointed at.
	virtual void Clear();

	// Slot 4 (+0x10). The index of the first equal item among all
	// `Capacity` of them, or -1. Quirk: 0 for a vector that is not
	// initialized.
	virtual int FindItemIndex(T const & item) const;

	// Slot 5 (+0x14). The index of the item `item` points at (which must
	// lie in the storage). Quirk: 0 for a vector that is not initialized.
	virtual int GetItemIndex(T const * item) const;

	// Slot 6 (+0x18). The item at `index`, unchecked.
	virtual T GetItem(int index) const;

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
	// VectorClass's (capacity, items) constructor, then a growth of 10 and
	// no items counted. One constructor with default arguments: `new T[n]`
	// of a vector type calls it through a default constructor closure
	// (0x628740).
	DynamicVectorClass(int capacity = 0, T * items = nullptr);

	// (?) The no-init constructor (YRpp's noinit_t), run in place on a
	// loaded list: the vtable stored and every loaded word kept, which is
	// the language's part here, so the body is empty. The executable has
	// it of its own for VoxelAnimTypeClass const *, int, BuildingTypeClass
	// const * and AnimTypeClass const * (0x717BC0 to 0x717BF0, called by
	// TechnoTypeClass's loading constructor).
	void ConstructNoInit();

	// A copy with storage of its own; Count and CapacityIncrement are the
	// other's.
	DynamicVectorClass(DynamicVectorClass const & other);

	// VectorClass's assignment (0x478720's body, in line), then the other's
	// Count and CapacityIncrement (also when assigned to itself).
	DynamicVectorClass & operator=(DynamicVectorClass const & other);

	// Slot 2 (+0x08). As VectorClass's, and the Count is cut to the new
	// capacity.
	bool SetCapacity(int capacity, T * items = nullptr) override;

	// Slot 3 (+0x0C).
	void Clear() override;

	// Slot 4 (+0x10). The index of the first equal item among the first
	// `Count`, or -1 (the initialized flag is not looked at here).
	int FindItemIndex(T const & item) const override;

	// Appends, growing by CapacityIncrement when full. False when the vector
	// is full and may not grow (storage not its own, no increment, or no
	// memory).
	bool AddItem(T const & item);

	// Removes the item at `index`, closing the gap. False when out of range.
	bool RemoveItem(int index);

	// (?) Puts `item` in after index `after` (at after + 1), moving the
	// items from there up one, growing by CapacityIncrement when full as
	// AddItem does; false when full and it may not grow. An index at or
	// past the last item writes at after + 1 and counts one more. Named by
	// behavior.
	//
	// A place outside the storage (after + 1 below 0, or at the capacity
	// or past it) is written unchecked, outside the block (with a negative
	// index the items are moved there too); FIX VectorInsertAfterBound in
	// the body writes nothing and answers false for it.
	bool InsertAfter(T const & item, int after);

	int Count;             // +0x10
	int CapacityIncrement; // +0x14
};

// TypeList<T> (YRpp's name; the executable's RTTI names the template): the
// lists the type classes, the rules, the scenario and the sides keep, a
// DynamicVectorClass with one dword more, 0x1C bytes. Its vtable is its
// own: the deleting destructor (0x477990 for int) is TypeList's, every
// other slot the base's. Its constructors (0x67A4F0 for int: the base's
// fields, then the vtable) leave the dword as the allocation had it; it is
// zero here, as every word the executable leaves unset is (SideClass's
// saved image holds it; nothing converted reads it otherwise). The
// executable's lists of type pointers hold `T const *` (TypeList<
// AnimTypeClass const *>); src's hold `T *`.
template<class T>
class TypeList : public DynamicVectorClass<T>
{
public:
	// The base's assignment, the word kept: the list readers copy their
	// list into the answer so (VectorClass's assignment, then Count and
	// CapacityIncrement). One TypeList assigned to another copies the word
	// too (the language's assignment, as the executable's).
	TypeList & operator=(DynamicVectorClass<T> const & other)
	{
		DynamicVectorClass<T>::operator=(other);
		return *this;
	}

	int unknown_18 = 0; // +0x18
};

// Counts by index with their sum (YRpp ArrayClasses.h, CounterClass), 0x14
// bytes; HouseClass keeps twelve, indexed by a type's ArrayIndex. The vtable
// (0x7E5C54, 7 slots) has VectorClass<int>'s entries but for the destructor
// (0x49FCE0: VectorClass's body again, the marker is on that one) and Clear.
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

	// One more at `index` and in the total; answers the new count. A
	// vector too short for the index is first grown to index + 10 counts,
	// the new ones zeroed; 0, with nothing counted, when that fails. The
	// index is not checked against 0.
	int Increment(int index);

	// (?) One less at `index` and in the total; answers the new count.
	// Grows like Increment. Nothing stops a count, or the total, from
	// going below zero. Named by behavior.
	int Decrement(int index);

	// The sum of the counts (a bare read of +0x10). Named by behavior.
	// gamemd 0x49FB60 CounterClass::GetTotal() const (?)
	int GetTotal() const { return Total; }

	// (?) The counts to a saved game (HouseClass::Save hands its twelve
	// on): Total, Capacity, then that many counts, 4 bytes each. The first
	// failed write's HRESULT, else 0. Named by behavior.
	long Save(IStream * stream) const;
	// (?) The counts back from a saved game: the loading constructor's
	// work first (the storage forgotten, nothing freed), then Total, a
	// capacity (SetCapacity through the vtable; the answer is 8 when that
	// fails) and that many counts. The first failed read's HRESULT, else 0.
	// Named by behavior.
	long Load(IStream * stream);
	// (?) The loading constructor (HouseClass's builds its twelve counters
	// with it): no storage, initialized, not allocated, Total 0; what the
	// counter held is forgotten, nothing freed. Named by behavior.
	void ConstructNoInit();

	int Total = 0; // +0x10
};

// Five instantiations of the same constructor exist in the executable, for
// word-sized element types (0x45AE50 is VectorClass<Reestablish *>'s, vtable
// 0x7E4468; 0x45AD80 is the one with vtable 0x7E4424, for the local list
// of particle system types BuildingClass::Destory gathers), and a sixth for
// BaseNodeClass (0x42FC40, vtable 0x7E38F0: capacity << 4 bytes, the
// elements left unconstructed as here). 0x69D770 is VectorClass<DiskID>'s
// (vtable 0x7F1274; MultiMission's CD list builds its storage with it).
// gamemd 0x69D770 VectorClass<T>::VectorClass(int, T *)
// gamemd 0x42FC40 VectorClass<T>::VectorClass(int, T *)
// gamemd 0x42FCB0 VectorClass<T>::VectorClass(int, T *)
// gamemd 0x477BE0 VectorClass<T>::VectorClass(int, T *)
// gamemd 0x40BD00 VectorClass<T>::VectorClass(int, T *)
// gamemd 0x45AE50 VectorClass<T>::VectorClass(int, T *)
// gamemd 0x45AD80 VectorClass<T>::VectorClass(int, T *)
template<class T>
VectorClass<T>::VectorClass(int capacity, T * items)
	: Items(nullptr)
	, Capacity(capacity)
	, IsInitialized(true)
	, IsAllocated(false)
{
	if (capacity != 0) {
		if (items != nullptr) {
			// The elements are built in the caller's block (an element type
			// with a constructor gets it run there; VC6 also puts its count
			// in front for one with a destructor, which the native build
			// does not).
			Items = Platform_PlaceArray<T>(items, capacity);
		} else {
			// `new T[n]`: for the word-sized types the allocator's
			// capacity * 4 bytes and nothing more. The block counts as owned
			// even when the allocator returned null.
			Items = Platform_NewArray<T>(capacity);
			IsAllocated = true;
		}
	}
}

// VectorClass's copy constructor as 0x4779E0 has it inlined and the int
// instantiation has it as a function: an empty vector, then the assignment
// operator in line (0x478720's body, its Clear through the vtable
// included: VectorClass's, which finds nothing to free).
// gamemd 0x477B60 VectorClass<T>::VectorClass(VectorClass<T> const &)
template<class T>
VectorClass<T>::VectorClass(VectorClass<T> const & other)
	: Items(nullptr)
	, Capacity(0)
	, IsInitialized(true)
	, IsAllocated(false)
{
	*this = other;
}

// The int instantiation's: VectorClass's constructor in line (the given
// items, or a new block of `capacity` that counts as owned), then
// CapacityIncrement 10 and Count 0.
// (BaseClass's loading code builds its two cell lists with the
// CellStruct instantiation, 0x42F670: the same body.)
// gamemd 0x477DB0 DynamicVectorClass<T>::DynamicVectorClass(int, T *)
// gamemd 0x42F670 DynamicVectorClass<T>::DynamicVectorClass(int, T *)
template<class T>
DynamicVectorClass<T>::DynamicVectorClass(int capacity, T * items)
	: VectorClass<T>(capacity, items)
{
	// Assigned after the vtable is stored, the increment first.
	CapacityIncrement = 10;
	Count = 0;
}

// gamemd 0x717BC0 DynamicVectorClass<T>::DynamicVectorClass(noinit_t)
// gamemd 0x717BD0 DynamicVectorClass<T>::DynamicVectorClass(noinit_t)
// gamemd 0x717BE0 DynamicVectorClass<T>::DynamicVectorClass(noinit_t)
// gamemd 0x717BF0 DynamicVectorClass<T>::DynamicVectorClass(noinit_t)
// (VoxelAnimTypeClass const *, int, BuildingTypeClass const * and
// AnimTypeClass const *, in that order: each stores its vtable, 0x7F0DCC,
// 0x7E4E78, 0x7EAA28 and 0x7EB714.)
template<class T>
void DynamicVectorClass<T>::ConstructNoInit()
{
}

// AnimTypeClass const *'s instantiation (the rules copy their animation
// lists with it): VectorClass's assignment in line, Clear through the
// vtable; Count and CapacityIncrement are copied on every path.
// gamemd 0x524F20 DynamicVectorClass<T>::operator=(DynamicVectorClass<T> const &)
template<class T>
DynamicVectorClass<T> & DynamicVectorClass<T>::operator=(DynamicVectorClass<T> const & other)
{
	VectorClass<T>::operator=(other);
	Count = other.Count;
	CapacityIncrement = other.CapacityIncrement;
	return *this;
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

// The deleting destructors of the vtables 0x7E180C (VectorClass of a
// pointer), 0x7E17AC (its DynamicVectorClass) and 0x7E5C54 (CounterClass):
// the three have the same body, the derived ones with VectorClass's
// inlined and nothing of their own. Clear's work, not a call of it.
// gamemd 0x40BC60 VectorClass<T>::~VectorClass()
// gamemd 0x40BCB0 DynamicVectorClass<T>::~DynamicVectorClass()
// gamemd 0x49FCE0 CounterClass::~CounterClass()
// (0x49F9D0 is VectorClass<int>'s, called by HouseClass's destructor for
// each of its twelve counters: the same body, no deletion.)
// gamemd 0x49F9D0 VectorClass<T>::~VectorClass()
// Inline: the derived classes' deleting destructors carry the body.
template<class T>
inline VectorClass<T>::~VectorClass()
{
	if (Items != nullptr && IsAllocated) {
		Platform_DeleteArray(Items, Capacity);
		Items = nullptr;
	}
	IsAllocated = false;
	Capacity = 0;
}

// gamemd 0x40B960 VectorClass<T>::operator==(VectorClass<T> const &) const
// gamemd 0x477C30 VectorClass<T>::operator==(VectorClass<T> const &) const
template<class T>
bool VectorClass<T>::operator==(VectorClass<T> const & other) const
{
	if (Capacity == other.Capacity) {
		for (int i = 0; i < Capacity; ++i) {
			if (Items[i] != other.Items[i]) {
				return false;
			}
		}
		return true;
	}
	return false;
}

// gamemd 0x40BA80 VectorClass<T>::FindItemIndex(T const &) const
// gamemd 0x477D50 VectorClass<T>::FindItemIndex(T const &) const
template<class T>
int VectorClass<T>::FindItemIndex(T const & item) const
{
	if (!IsInitialized) {
		return 0;
	}
	for (int i = 0; i < Capacity; ++i) {
		if (Items[i] == item) {
			return i;
		}
	}
	return -1;
}

// The unsigned byte distance from `Items` divided by the element size (a
// shift right in the executable); for a pointer into the storage, the only
// kind with a meaning, that is the element index. 0x40B6D0 is the entry in
// DynamicVectorClass's vtable (0x7E17AC), 0x477D90 the one of
// VectorClass<int>.
// gamemd 0x40BAC0 VectorClass<T>::GetItemIndex(T const *) const
// gamemd 0x40B6D0 VectorClass<T>::GetItemIndex(T const *) const
// gamemd 0x477D90 VectorClass<T>::GetItemIndex(T const *) const
template<class T>
int VectorClass<T>::GetItemIndex(T const * item) const
{
	if (!IsInitialized) {
		return 0;
	}
	return static_cast<int>(static_cast<unsigned>(reinterpret_cast<char const *>(item) - reinterpret_cast<char const *>(Items))
		/ sizeof(T));
}

// gamemd 0x40B6F0 VectorClass<T>::GetItem(int) const
// gamemd 0x477890 VectorClass<T>::GetItem(int) const
template<class T>
T VectorClass<T>::GetItem(int index) const
{
	return Items[index];
}

// gamemd 0x40B9A0 VectorClass<T>::SetCapacity(int, T *)
// gamemd 0x477C70 VectorClass<T>::SetCapacity(int, T *)
// (the first is the instantiation behind RadioClass::RadioLinks' vtable at
// 0x7E180C, the second VectorClass<int>'s.) Inline: DynamicVectorClass's
// has it in line.
template<class T>
inline bool VectorClass<T>::SetCapacity(int capacity, T * items)
{
	if (capacity != 0) {
		IsInitialized = false;
		T * block;
		if (items == nullptr) {
			block = Platform_NewArray<T>(capacity);
		} else {
			block = Platform_PlaceArray<T>(items, capacity); // built in the caller's block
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
				Platform_DeleteArray(Items, Capacity);
				Items = nullptr;
			}
		}
		Items = block;
		Capacity = capacity;
		IsAllocated = (Items != nullptr && items == nullptr);
	} else {
		Clear(); // through the vtable
	}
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
		Platform_DeleteArray(Items, Capacity);
		Items = nullptr;
	}
	// Quirk: a caller-supplied block stays in Items with Capacity 0.
	IsAllocated = false;
	Capacity = 0;
}

// gamemd 0x478720 VectorClass<T>::operator=(VectorClass<T> const &)
// Inline: the copy constructors have it in line.
template<class T>
inline VectorClass<T> & VectorClass<T>::operator=(VectorClass<T> const & other)
{
	if (this != &other) {
		Clear(); // through the vtable: a DynamicVectorClass also drops its Count
		Capacity = other.Capacity;
		if (Capacity != 0) {
			Items = Platform_NewArray<T>(Capacity);
			if (Items != nullptr) {
				IsAllocated = true;
				for (int i = 0; i < Capacity; ++i) {
					Items[i] = other.Items[i];
				}
			}
			// Quirk: with no memory, Capacity keeps the other's value over a
			// null, unowned Items.
		} else {
			Items = nullptr;
			IsAllocated = false;
		}
	}
	// The pseudocode shows no return value; the register still holds `this`.
	return *this;
}

// gamemd 0x477E10 DynamicVectorClass<T>::SetCapacity(int, T *)
// gamemd 0x40BAE0 DynamicVectorClass<T>::SetCapacity(int, T *)
// VectorClass's in line (its false answer is the shared tail), then the
// Count cut to the capacity (Clear has made it 0 for a capacity of 0).
template<class T>
bool DynamicVectorClass<T>::SetCapacity(int capacity, T * items)
{
	if (VectorClass<T>::SetCapacity(capacity, items)) {
		if (this->Capacity < this->Count) {
			this->Count = this->Capacity;
		}
		return true;
	}
	return false;
}

// gamemd 0x40B640 DynamicVectorClass<T>::Clear()
// gamemd 0x40B6A0 DynamicVectorClass<T>::Clear()
template<class T>
void DynamicVectorClass<T>::Clear()
{
	this->Count = 0;
	// VectorClass::Clear inlined.
	if (this->Items != nullptr && this->IsAllocated) {
		Platform_DeleteArray(this->Items, this->Capacity);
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
// (CommandClass::Array's copy, Game::Init_Commands.)
// gamemd 0x538780 DynamicVectorClass<T>::AddItem(T const &)
template<class T>
bool DynamicVectorClass<T>::AddItem(T const & item)
{
	if (this->Count >= this->Capacity) {
		// A full vector grows only when its storage is its own (or it has
		// none yet) and it has an increment.
		if ((this->IsAllocated || this->Capacity == 0) && this->CapacityIncrement > 0) {
			if (!SetCapacity(this->Capacity + this->CapacityIncrement, nullptr)) { // through the vtable
				return false;
			}
		} else {
			return false;
		}
	}
	// The Count is counted up before the item is stored.
	int const index = this->Count++;
	this->Items[index] = item;
	return true;
}

template<class T>
bool DynamicVectorClass<T>::InsertAfter(T const & item, int after)
{
	if (this->Capacity <= this->Count) {
		if ((!this->IsAllocated && this->Capacity != 0) || this->CapacityIncrement <= 0) {
			return false;
		}
		if (!SetCapacity(this->Capacity + this->CapacityIncrement, nullptr)) { // slot 2
			return false;
		}
	}
	int const at = after + 1;
	if constexpr (Fixes::Enabled) {
		// FIX VectorInsertAfterBound: the executable (0x50EB70, InsertAfter)
		// writes at after + 1 unchecked, before the block for a negative
		// index or past its capacity; this writes nothing and answers false
		// there.
		if (at < 0 || at >= this->Capacity) {
			return false;
		}
	}
	if (after < this->Count - 1) {
		// memcpy (0x7CA090) over the overlap: the runtime's copies
		// backwards when the target lies above the source (memmove).
		for (int i = this->Count; i > at; --i) {
			this->Items[i] = this->Items[i - 1];
		}
	}
	this->Items[at] = item;
	++this->Count;
	return true;
}

// Two instantiations, byte for byte the same; HouseClass::~HouseClass has
// 0x510820's (HouseClass::Array's) body on the two words the model keeps
// of that vector.
// gamemd 0x45ADD0 DynamicVectorClass<T>::RemoveItem(int)
// gamemd 0x510820 DynamicVectorClass<T>::RemoveItem(int)
template<class T>
bool DynamicVectorClass<T>::RemoveItem(int index)
{
	// Only the upper bound is checked: a negative index passes and the loop
	// below would then write before the array, in the original as well.
	if (index < this->Count) {
		--this->Count;
		for (int i = index; i < this->Count; ++i) {
			this->Items[i] = this->Items[i + 1];
		}
		return true;
	}
	return false;
}

class CounterClass;

// (?) CounterClass's grow step on its own (0x49FC80, laid out after
// CounterClass::Load): true at once for an `index` below the capacity;
// otherwise the vector grown to index + 10 counts (slot 2), the new ones
// zeroed, true; false when that fails. The index is not checked against 0.
// No caller in the executable (GetItemCount, Increment and Decrement have
// the steps in line). A __thiscall member in the executable; a free
// function here, as this header is only appended to. Named by behavior.
bool CounterClass_Reserve(CounterClass & counter, int index);
