// The vectors of the World Domination Tour's reference pointers (wave
// 23w): VectorClass and DynamicVectorClass of rc_ptr<Territory>,
// rc_ptr<Conflict>, rc_ptr<GameOption> and rc_ptr<WDTTerritory>. The four
// sets of bodies are the same code in the executable (one per item type,
// each with its own vtables); here each specialization calls the shared
// template below.

#include "wol/wdt.h"

#include <new>

namespace {

// The items' block (operator new[]: the count word, then each item made by
// RefCountPtr's constructor and the vtable store). Null when it fails.
template<class P>
P * New_Items(int capacity)
{
	return new (std::nothrow) P[static_cast<std::size_t>(capacity)];
}

// The items made in a caller's buffer. Modelling: the executable writes
// the count into the buffer's first word (new[]'s cookie) and makes the
// items after it; here the buffer is typed and the items fill it. No caller
// passes a buffer, so nothing can see the difference.
template<class P>
P * Make_Items_In(int capacity, P * items)
{
	for (int i = 0; i < capacity; ++i) {
		new (&items[i]) P();
	}
	return items;
}

// The constructor's body after the fields: no block for capacity 0; the
// caller's buffer (not owned); else a new block, owned (IsAllocated set
// even when it could not be made).
template<class P>
void Construct(VectorClass<P> & vector, int capacity, P * items)
{
	vector.Items = nullptr;
	vector.Capacity = capacity;
	vector.IsInitialized = true;
	vector.IsAllocated = false;
	if (capacity == 0) {
		return;
	}
	if (items != nullptr) {
		vector.Items = Make_Items_In(capacity, items);
		return;
	}
	vector.Items = New_Items<P>(capacity);
	vector.IsAllocated = true;
}

// The destructor and VectorClass's Clear: the block deleted when owned
// (delete[]: the items' vector deleting destructor, slot 0 with 3), then
// IsAllocated and Capacity cleared.
template<class P>
void Free_Items(VectorClass<P> & vector)
{
	if (vector.Items != nullptr && vector.IsAllocated) {
		delete[] vector.Items;
		vector.Items = nullptr;
	}
	vector.IsAllocated = false;
	vector.Capacity = 0;
}

// operator==: the capacities equal and every item's pointer the same.
template<class P>
bool Same_Items(VectorClass<P> const & left, VectorClass<P> const & right)
{
	if (left.Capacity != right.Capacity) {
		return false;
	}
	for (int i = 0; i < left.Capacity; ++i) {
		if (left.Items[i].Pointer != right.Items[i].Pointer) {
			return false;
		}
	}
	return true;
}

// SetCapacity after the zero-capacity case: the new block, the old items'
// pointers Assigned to the new items (up to the smaller capacity), the old
// block freed when owned. False, nothing changed but IsInitialized
// (cleared, then set), when the block could not be made.
template<class P>
bool Grow(VectorClass<P> & vector, int capacity, P * items)
{
	vector.IsInitialized = false;
	P * const block = items != nullptr ? Make_Items_In(capacity, items) : New_Items<P>(capacity);
	vector.IsInitialized = true;
	if (block == nullptr) {
		return false;
	}
	if (vector.Items != nullptr) {
		int const kept = capacity < vector.Capacity ? capacity : vector.Capacity;
		for (int i = 0; i < kept; ++i) {
			block[i].Assign(vector.Items[i].Pointer); // 0x65D480
		}
		if (vector.IsAllocated) {
			delete[] vector.Items;
			vector.Items = nullptr;
		}
	}
	vector.Items = block;
	vector.Capacity = capacity;
	vector.IsAllocated = items == nullptr;
	return true;
}

// VectorClass's FindItemIndex: 0 when not initialized, else the first item
// of the same pointer below Capacity, -1 when none.
template<class P>
int Find_In_Capacity(VectorClass<P> const & vector, P const & item)
{
	if (!vector.IsInitialized) {
		return 0;
	}
	for (int i = 0; i < vector.Capacity; ++i) {
		if (vector.Items[i].Pointer == item.Pointer) {
			return i;
		}
	}
	return -1;
}

// DynamicVectorClass's SetCapacity: VectorClass's (capacity 0: Clear
// through the vtable, slot 3), then Count cut to the capacity.
template<class P>
bool Dynamic_Set_Capacity(DynamicVectorClass<P> & vector, int capacity, P * items)
{
	if (capacity == 0) {
		vector.Clear(); // slot 3
	} else if (!Grow(vector, capacity, items)) {
		return false;
	}
	if (vector.Capacity < vector.Count) {
		vector.Count = vector.Capacity;
	}
	return true;
}

// DynamicVectorClass's Clear: Count 0, then VectorClass's.
template<class P>
void Dynamic_Clear(DynamicVectorClass<P> & vector)
{
	vector.Count = 0;
	Free_Items(vector);
}

// DynamicVectorClass's FindItemIndex: the first item of the same pointer
// below Count (no IsInitialized test), -1 when none.
template<class P>
int Find_In_Count(DynamicVectorClass<P> const & vector, P const & item)
{
	for (int i = 0; i < vector.Count; ++i) {
		if (vector.Items[i].Pointer == item.Pointer) {
			return i;
		}
	}
	return -1;
}

} // namespace

// gamemd 0x76F030 rc_ptr<T>::rc_ptr(rc_ptr<T> const &) (?)
template rc_ptr<WorldDominationTour::Territory>::rc_ptr(rc_ptr<WorldDominationTour::Territory> const &);

// ---------------------------------------------------------------------------
// rc_ptr<WorldDominationTour::Territory> (VectorClass vtable 0x7F7184, DynamicVectorClass vtable 0x7F7164).

// gamemd 0x76A7E0 VectorClass<rc_ptr<WorldDominationTour::Territory>>::VectorClass(int, rc_ptr<WorldDominationTour::Territory> *)
template<>
VectorClass<TerritoryPointer>::VectorClass(int capacity, TerritoryPointer * items)
{
	Construct(*this, capacity, items);
}

// gamemd 0x76A5C0 VectorClass<rc_ptr<WorldDominationTour::Territory>>::~VectorClass() (deleting)
// gamemd 0x76A680 DynamicVectorClass<rc_ptr<WorldDominationTour::Territory>>::~DynamicVectorClass() (deleting)
template<>
VectorClass<TerritoryPointer>::~VectorClass()
{
	Free_Items(*this);
}

// gamemd 0x769DE0 VectorClass<rc_ptr<WorldDominationTour::Territory>>::operator==(VectorClass<rc_ptr<WorldDominationTour::Territory>> const &) const
template<>
bool VectorClass<TerritoryPointer>::operator==(VectorClass const & other) const
{
	return Same_Items(*this, other);
}

// gamemd 0x769E30 VectorClass<rc_ptr<WorldDominationTour::Territory>>::SetCapacity(int, rc_ptr<WorldDominationTour::Territory> *)
template<>
bool VectorClass<TerritoryPointer>::SetCapacity(int capacity, TerritoryPointer * items)
{
	if (capacity == 0) {
		Clear(); // slot 3
		return true;
	}
	return Grow(*this, capacity, items);
}

// gamemd 0x769F50 VectorClass<rc_ptr<WorldDominationTour::Territory>>::Clear()
template<>
void VectorClass<TerritoryPointer>::Clear()
{
	Free_Items(*this);
}

// gamemd 0x769F80 VectorClass<rc_ptr<WorldDominationTour::Territory>>::FindItemIndex(rc_ptr<WorldDominationTour::Territory> const &) const
template<>
int VectorClass<TerritoryPointer>::FindItemIndex(TerritoryPointer const & item) const
{
	return Find_In_Capacity(*this, item);
}

// gamemd 0x769CA0 VectorClass<rc_ptr<WorldDominationTour::Territory>>::GetItem(int) const
template<>
TerritoryPointer VectorClass<TerritoryPointer>::GetItem(int index) const
{
	return Items[index]; // the copy: RefCountPtr's constructor, the vtable store, Assign
}

// gamemd 0x769FE0 DynamicVectorClass<rc_ptr<WorldDominationTour::Territory>>::SetCapacity(int, rc_ptr<WorldDominationTour::Territory> *)
template<>
bool DynamicVectorClass<TerritoryPointer>::SetCapacity(int capacity, TerritoryPointer * items)
{
	return Dynamic_Set_Capacity(*this, capacity, items);
}

// gamemd 0x769C50 DynamicVectorClass<rc_ptr<WorldDominationTour::Territory>>::Clear()
template<>
void DynamicVectorClass<TerritoryPointer>::Clear()
{
	Dynamic_Clear(*this);
}

// gamemd 0x76A100 DynamicVectorClass<rc_ptr<WorldDominationTour::Territory>>::FindItemIndex(rc_ptr<WorldDominationTour::Territory> const &) const
template<>
int DynamicVectorClass<TerritoryPointer>::FindItemIndex(TerritoryPointer const & item) const
{
	return Find_In_Count(*this, item);
}

// ---------------------------------------------------------------------------
// rc_ptr<WorldDominationTour::Conflict> (VectorClass vtable 0x7F6F7C, DynamicVectorClass vtable 0x7F6F4C).

// gamemd 0x765C90 VectorClass<rc_ptr<WorldDominationTour::Conflict>>::VectorClass(int, rc_ptr<WorldDominationTour::Conflict> *)
template<>
VectorClass<ConflictPointer>::VectorClass(int capacity, ConflictPointer * items)
{
	Construct(*this, capacity, items);
}

// gamemd 0x765B60 VectorClass<rc_ptr<WorldDominationTour::Conflict>>::~VectorClass() (deleting)
// gamemd 0x765C20 DynamicVectorClass<rc_ptr<WorldDominationTour::Conflict>>::~DynamicVectorClass() (deleting)
template<>
VectorClass<ConflictPointer>::~VectorClass()
{
	Free_Items(*this);
}

// gamemd 0x7657F0 VectorClass<rc_ptr<WorldDominationTour::Conflict>>::operator==(VectorClass<rc_ptr<WorldDominationTour::Conflict>> const &) const
template<>
bool VectorClass<ConflictPointer>::operator==(VectorClass const & other) const
{
	return Same_Items(*this, other);
}

// gamemd 0x765840 VectorClass<rc_ptr<WorldDominationTour::Conflict>>::SetCapacity(int, rc_ptr<WorldDominationTour::Conflict> *)
template<>
bool VectorClass<ConflictPointer>::SetCapacity(int capacity, ConflictPointer * items)
{
	if (capacity == 0) {
		Clear(); // slot 3
		return true;
	}
	return Grow(*this, capacity, items);
}

// gamemd 0x765960 VectorClass<rc_ptr<WorldDominationTour::Conflict>>::Clear()
template<>
void VectorClass<ConflictPointer>::Clear()
{
	Free_Items(*this);
}

// gamemd 0x765990 VectorClass<rc_ptr<WorldDominationTour::Conflict>>::FindItemIndex(rc_ptr<WorldDominationTour::Conflict> const &) const
template<>
int VectorClass<ConflictPointer>::FindItemIndex(ConflictPointer const & item) const
{
	return Find_In_Capacity(*this, item);
}

// gamemd 0x7656D0 VectorClass<rc_ptr<WorldDominationTour::Conflict>>::GetItem(int) const
template<>
ConflictPointer VectorClass<ConflictPointer>::GetItem(int index) const
{
	return Items[index]; // the copy: RefCountPtr's constructor, the vtable store, Assign
}

// gamemd 0x7659F0 DynamicVectorClass<rc_ptr<WorldDominationTour::Conflict>>::SetCapacity(int, rc_ptr<WorldDominationTour::Conflict> *)
template<>
bool DynamicVectorClass<ConflictPointer>::SetCapacity(int capacity, ConflictPointer * items)
{
	return Dynamic_Set_Capacity(*this, capacity, items);
}

// gamemd 0x765680 DynamicVectorClass<rc_ptr<WorldDominationTour::Conflict>>::Clear()
template<>
void DynamicVectorClass<ConflictPointer>::Clear()
{
	Dynamic_Clear(*this);
}

// gamemd 0x765B10 DynamicVectorClass<rc_ptr<WorldDominationTour::Conflict>>::FindItemIndex(rc_ptr<WorldDominationTour::Conflict> const &) const
template<>
int DynamicVectorClass<ConflictPointer>::FindItemIndex(ConflictPointer const & item) const
{
	return Find_In_Count(*this, item);
}

// ---------------------------------------------------------------------------
// rc_ptr<WorldDominationTour::GameOption> (VectorClass vtable 0x7F6FF4, DynamicVectorClass vtable 0x7F6FD4).

// The constructor is in line in the executable.
template<>
VectorClass<OptionPointer>::VectorClass(int capacity, OptionPointer * items)
{
	Construct(*this, capacity, items);
}

// gamemd 0x766FC0 VectorClass<rc_ptr<WorldDominationTour::GameOption>>::~VectorClass() (deleting)
// gamemd 0x767080 DynamicVectorClass<rc_ptr<WorldDominationTour::GameOption>>::~DynamicVectorClass() (deleting)
template<>
VectorClass<OptionPointer>::~VectorClass()
{
	Free_Items(*this);
}

// gamemd 0x766BC0 VectorClass<rc_ptr<WorldDominationTour::GameOption>>::operator==(VectorClass<rc_ptr<WorldDominationTour::GameOption>> const &) const
template<>
bool VectorClass<OptionPointer>::operator==(VectorClass const & other) const
{
	return Same_Items(*this, other);
}

// gamemd 0x766C10 VectorClass<rc_ptr<WorldDominationTour::GameOption>>::SetCapacity(int, rc_ptr<WorldDominationTour::GameOption> *)
template<>
bool VectorClass<OptionPointer>::SetCapacity(int capacity, OptionPointer * items)
{
	if (capacity == 0) {
		Clear(); // slot 3
		return true;
	}
	return Grow(*this, capacity, items);
}

// gamemd 0x766D30 VectorClass<rc_ptr<WorldDominationTour::GameOption>>::Clear()
template<>
void VectorClass<OptionPointer>::Clear()
{
	Free_Items(*this);
}

// gamemd 0x766D60 VectorClass<rc_ptr<WorldDominationTour::GameOption>>::FindItemIndex(rc_ptr<WorldDominationTour::GameOption> const &) const
template<>
int VectorClass<OptionPointer>::FindItemIndex(OptionPointer const & item) const
{
	return Find_In_Capacity(*this, item);
}

// gamemd 0x766850 VectorClass<rc_ptr<WorldDominationTour::GameOption>>::GetItem(int) const
template<>
OptionPointer VectorClass<OptionPointer>::GetItem(int index) const
{
	return Items[index]; // the copy: RefCountPtr's constructor, the vtable store, Assign
}

// gamemd 0x766DC0 DynamicVectorClass<rc_ptr<WorldDominationTour::GameOption>>::SetCapacity(int, rc_ptr<WorldDominationTour::GameOption> *)
template<>
bool DynamicVectorClass<OptionPointer>::SetCapacity(int capacity, OptionPointer * items)
{
	return Dynamic_Set_Capacity(*this, capacity, items);
}

// gamemd 0x766800 DynamicVectorClass<rc_ptr<WorldDominationTour::GameOption>>::Clear()
template<>
void DynamicVectorClass<OptionPointer>::Clear()
{
	Dynamic_Clear(*this);
}

// gamemd 0x766F40 DynamicVectorClass<rc_ptr<WorldDominationTour::GameOption>>::FindItemIndex(rc_ptr<WorldDominationTour::GameOption> const &) const
template<>
int DynamicVectorClass<OptionPointer>::FindItemIndex(OptionPointer const & item) const
{
	return Find_In_Count(*this, item);
}

// ---------------------------------------------------------------------------
// rc_ptr<WDTTerritory> (VectorClass vtable 0x7F7230, DynamicVectorClass vtable 0x7F7260).

// The constructor is in line in the executable.
template<>
VectorClass<WDTTerritoryPointer>::VectorClass(int capacity, WDTTerritoryPointer * items)
{
	Construct(*this, capacity, items);
}

// gamemd 0x76BBC0 VectorClass<rc_ptr<WDTTerritory>>::~VectorClass() (deleting)
// gamemd 0x76BC10 DynamicVectorClass<rc_ptr<WDTTerritory>>::~DynamicVectorClass() (deleting)
template<>
VectorClass<WDTTerritoryPointer>::~VectorClass()
{
	Free_Items(*this);
}

// gamemd 0x76B870 VectorClass<rc_ptr<WDTTerritory>>::operator==(VectorClass<rc_ptr<WDTTerritory>> const &) const
template<>
bool VectorClass<WDTTerritoryPointer>::operator==(VectorClass const & other) const
{
	return Same_Items(*this, other);
}

// gamemd 0x76B8C0 VectorClass<rc_ptr<WDTTerritory>>::SetCapacity(int, rc_ptr<WDTTerritory> *)
template<>
bool VectorClass<WDTTerritoryPointer>::SetCapacity(int capacity, WDTTerritoryPointer * items)
{
	if (capacity == 0) {
		Clear(); // slot 3
		return true;
	}
	return Grow(*this, capacity, items);
}

// gamemd 0x76B9E0 VectorClass<rc_ptr<WDTTerritory>>::Clear()
template<>
void VectorClass<WDTTerritoryPointer>::Clear()
{
	Free_Items(*this);
}

// gamemd 0x76BA10 VectorClass<rc_ptr<WDTTerritory>>::FindItemIndex(rc_ptr<WDTTerritory> const &) const
template<>
int VectorClass<WDTTerritoryPointer>::FindItemIndex(WDTTerritoryPointer const & item) const
{
	return Find_In_Capacity(*this, item);
}

// gamemd 0x76B760 VectorClass<rc_ptr<WDTTerritory>>::GetItem(int) const
template<>
WDTTerritoryPointer VectorClass<WDTTerritoryPointer>::GetItem(int index) const
{
	return Items[index]; // the copy: RefCountPtr's constructor, the vtable store, Assign
}

// gamemd 0x76BA70 DynamicVectorClass<rc_ptr<WDTTerritory>>::SetCapacity(int, rc_ptr<WDTTerritory> *)
template<>
bool DynamicVectorClass<WDTTerritoryPointer>::SetCapacity(int capacity, WDTTerritoryPointer * items)
{
	return Dynamic_Set_Capacity(*this, capacity, items);
}

// gamemd 0x76B710 DynamicVectorClass<rc_ptr<WDTTerritory>>::Clear()
template<>
void DynamicVectorClass<WDTTerritoryPointer>::Clear()
{
	Dynamic_Clear(*this);
}

// gamemd 0x76BB90 DynamicVectorClass<rc_ptr<WDTTerritory>>::FindItemIndex(rc_ptr<WDTTerritory> const &) const
template<>
int DynamicVectorClass<WDTTerritoryPointer>::FindItemIndex(WDTTerritoryPointer const & item) const
{
	return Find_In_Count(*this, item);
}

// gamemd 0x76B7B0 VectorClass<rc_ptr<WDTTerritory>>::operator=(VectorClass<rc_ptr<WDTTerritory>> const &)
template<>
VectorClass<WDTTerritoryPointer> & VectorClass<WDTTerritoryPointer>::operator=(VectorClass const & other)
{
	if (this != &other) {
		Clear(); // slot 3: a DynamicVectorClass also drops its Count
		Capacity = other.Capacity; // +0x08
		if (Capacity == 0) {
			Items = nullptr;
			IsAllocated = false;
		} else {
			Items = New_Items<WDTTerritoryPointer>(Capacity); // operator new[] (the count word, each item made)
			if (Items != nullptr) {
				IsAllocated = true;
				for (int i = 0; i < Capacity; ++i) {
					Items[i].Assign(other.Items[i].Pointer); // 0x65D480
				}
			}
			// Quirk kept: with no memory Capacity keeps the other's value
			// over a null, unowned Items.
		}
	}
	return *this; // EAX `this` (`ret 4`)
}
