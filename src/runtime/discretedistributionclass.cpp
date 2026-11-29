#include "runtime/discretedistributionclass.h"

#include <cstddef>
#include <new>

// The vectors of DiscreteDistributionClass<T>::DistributionObject<T *> for
// cells, building types and AI trigger types. The three sets of bodies are
// byte for byte the same but for the vtable immediates and call
// displacements. Bodies read in the pseudocode (0x4E0840, 0x4E0B10,
// 0x4E0950, 0x4E0AB0, 0x4E0D80, 0x4E0E20 for cells).

namespace {

// The new storage of the two SetCapacity bodies: operator new of count * 8
// + 4 bytes, the count in the first four, each element's weight zeroed
// behind it (new[] here). With a caller's buffer the executable writes the
// count into the buffer's first four bytes and builds the elements behind
// it (so the buffer must be four bytes longer than its elements); here the
// elements are built in the buffer itself. Building one only zeroes its
// weight, so that is what is done to the buffer's elements here (the values
// stay as the caller left them, as in the executable). A negative capacity
// (an allocation the original could not get) is no block.
template<class Object>
Object * NewDistributionBlock(int capacity, Object * items)
{
	if (capacity < 0) {
		return nullptr;
	}
	if (items == nullptr) {
		return new (std::nothrow) Object[static_cast<std::size_t>(capacity)];
	}
	for (int i = 0; i < capacity; ++i) {
		items[i].Weight = 0; // the constructor, in line
	}
	return items;
}

// Both SetCapacity bodies up to the point where they differ (the dynamic
// one then cuts Count). VectorClass's frees the old block with a plain
// operator delete of the block, DynamicVectorClass's runs the (empty)
// element destructors over it first (0x40AFD0): delete[] for both.
template<class Object>
bool SetDistributionCapacity(VectorClass<Object> & vector, int capacity, Object * items)
{
	vector.IsInitialized = false;
	Object * const block = NewDistributionBlock(capacity, items);
	vector.IsInitialized = true;
	if (block == nullptr) {
		return false;
	}
	if (vector.Items != nullptr) {
		int const kept = (capacity < vector.Capacity) ? capacity : vector.Capacity;
		for (int i = 0; i < kept; ++i) {
			block[i] = vector.Items[i]; // the value, then the weight
		}
		if (vector.IsAllocated) {
			delete[] vector.Items;
			vector.Items = nullptr;
		}
	}
	vector.Items = block;
	vector.Capacity = capacity;
	vector.IsAllocated = (items == nullptr);
	return true;
}

// VectorClass's Clear and both destructors (DynamicVectorClass's has
// VectorClass's in line and nothing of its own).
template<class Object>
void ClearDistribution(VectorClass<Object> & vector)
{
	if (vector.Items != nullptr && vector.IsAllocated) {
		delete[] vector.Items;
		vector.Items = nullptr;
	}
	// Quirk, as in the template: a caller-supplied block stays in Items.
	vector.IsAllocated = false;
	vector.Capacity = 0;
}

} // namespace

// ---------------------------------------------------------------------------
// DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>

// gamemd 0x4E0D80 VectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::~VectorClass() (deleting)
// gamemd 0x4E0E20 DynamicVectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::~DynamicVectorClass() (deleting)
template<>
VectorClass<CellDistributionObject>::~VectorClass()
{
	ClearDistribution(*this);
}

// VectorClass's part of 0x4E0A00 (no function of its own): Items null,
// Capacity `capacity`, initialized, not owned; for a nonzero capacity a
// new block of `capacity` (the count in front, each weight zeroed: new[]
// here) that counts as owned even when there was no memory, or the
// caller's `items` with their weights zeroed, not owned (the executable
// writes the count into the buffer's first four bytes and builds the
// elements behind it; see NewDistributionBlock).
template<>
VectorClass<CellDistributionObject>::VectorClass(int capacity, CellDistributionObject * items)
	: Items(nullptr)
	, Capacity(capacity)
	, IsInitialized(true)
	, IsAllocated(false)
{
	if (capacity != 0) {
		Items = NewDistributionBlock(capacity, items);
		if (items == nullptr) {
			IsAllocated = true;
		}
	}
}

// The template's body over that: then DynamicVectorClass's vtable, Count 0
// and CapacityIncrement 10.
// gamemd 0x4E0A00 DynamicVectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::DynamicVectorClass(int, DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *> *)
template DynamicVectorClass<CellDistributionObject>::DynamicVectorClass(int, CellDistributionObject *);

// gamemd 0x4E0950 VectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::Clear()
template<>
void VectorClass<CellDistributionObject>::Clear()
{
	ClearDistribution(*this);
}

// gamemd 0x4E0AB0 DynamicVectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::Clear()
template<>
void DynamicVectorClass<CellDistributionObject>::Clear()
{
	this->Count = 0;
	ClearDistribution(*this); // VectorClass::Clear in line
}

// gamemd 0x4E0840 VectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::SetCapacity(int, DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *> *)
template<>
bool VectorClass<CellDistributionObject>::SetCapacity(int capacity, CellDistributionObject * items)
{
	if (capacity == 0) {
		Clear(); // through the vtable
		return true;
	}
	return SetDistributionCapacity(*this, capacity, items);
}

// gamemd 0x4E0B10 DynamicVectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::SetCapacity(int, DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *> *)
template<>
bool DynamicVectorClass<CellDistributionObject>::SetCapacity(int capacity, CellDistributionObject * items)
{
	if (capacity == 0) {
		this->Clear(); // through the vtable
	} else if (!SetDistributionCapacity(*this, capacity, items)) {
		return false;
	}
	if (this->Capacity < this->Count) {
		this->Count = this->Capacity;
	}
	return true;
}

// The template's bodies, with the element's comparison (both words).
// gamemd 0x4E0250 VectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::GetItem(int) const
template CellDistributionObject VectorClass<CellDistributionObject>::GetItem(int) const;
// gamemd 0x4E07E0 VectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::operator==(VectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>> const &) const
template bool VectorClass<CellDistributionObject>::operator==(VectorClass<CellDistributionObject> const &) const;
// gamemd 0x4E0990 VectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::FindItemIndex(DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *> const &) const
template int VectorClass<CellDistributionObject>::FindItemIndex(CellDistributionObject const &) const;
// gamemd 0x4E0CA0 DynamicVectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::FindItemIndex(DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *> const &) const
template int DynamicVectorClass<CellDistributionObject>::FindItemIndex(CellDistributionObject const &) const;
// gamemd 0x4E09E0 VectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::GetItemIndex(DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *> const *) const
// gamemd 0x4E0AF0 VectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::GetItemIndex(DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *> const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<CellDistributionObject>::GetItemIndex(CellDistributionObject const *) const;

// ---------------------------------------------------------------------------
// DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>

// gamemd 0x510400 VectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::~VectorClass() (deleting)
// gamemd 0x5104A0 DynamicVectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::~DynamicVectorClass() (deleting)
template<>
VectorClass<BuildingTypeDistributionObject>::~VectorClass()
{
	ClearDistribution(*this);
}

// The template's constructor with the elements built (wave 22a): a new
// block of `capacity` (the count in front, each weight zeroed: new[] here)
// that counts as owned even when there was no memory, or the caller's
// `items` with their weights zeroed (the executable writes the count into
// the buffer's first four bytes and builds the elements behind it; see
// NewDistributionBlock), not owned. HouseClass::PlanBaseDefense builds its
// choices with capacity 0: no block.
// gamemd 0x510970 VectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::VectorClass(int, DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *> *)
template<>
VectorClass<BuildingTypeDistributionObject>::VectorClass(int capacity, BuildingTypeDistributionObject * items)
	: Items(nullptr)
	, Capacity(capacity)
	, IsInitialized(true)
	, IsAllocated(false)
{
	if (capacity != 0) {
		Items = NewDistributionBlock(capacity, items);
		if (items == nullptr) {
			IsAllocated = true;
		}
	}
}

// gamemd 0x50FD70 VectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::Clear()
template<>
void VectorClass<BuildingTypeDistributionObject>::Clear()
{
	ClearDistribution(*this);
}

// gamemd 0x50E760 DynamicVectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::Clear()
template<>
void DynamicVectorClass<BuildingTypeDistributionObject>::Clear()
{
	this->Count = 0;
	ClearDistribution(*this); // VectorClass::Clear in line
}

// gamemd 0x50FC60 VectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::SetCapacity(int, DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *> *)
template<>
bool VectorClass<BuildingTypeDistributionObject>::SetCapacity(int capacity, BuildingTypeDistributionObject * items)
{
	if (capacity == 0) {
		Clear(); // through the vtable
		return true;
	}
	return SetDistributionCapacity(*this, capacity, items);
}

// gamemd 0x50FE20 DynamicVectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::SetCapacity(int, DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *> *)
template<>
bool DynamicVectorClass<BuildingTypeDistributionObject>::SetCapacity(int capacity, BuildingTypeDistributionObject * items)
{
	if (capacity == 0) {
		this->Clear(); // through the vtable
	} else if (!SetDistributionCapacity(*this, capacity, items)) {
		return false;
	}
	if (this->Capacity < this->Count) {
		this->Count = this->Capacity;
	}
	return true;
}

// The template's bodies, with the element's comparison (both words).
// gamemd 0x50E7C0 VectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::GetItem(int) const
template BuildingTypeDistributionObject VectorClass<BuildingTypeDistributionObject>::GetItem(int) const;
// gamemd 0x50FC00 VectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::operator==(VectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>> const &) const
template bool VectorClass<BuildingTypeDistributionObject>::operator==(VectorClass<BuildingTypeDistributionObject> const &) const;
// gamemd 0x50FDB0 VectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::FindItemIndex(DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *> const &) const
template int VectorClass<BuildingTypeDistributionObject>::FindItemIndex(BuildingTypeDistributionObject const &) const;
// gamemd 0x50FFB0 DynamicVectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::FindItemIndex(DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *> const &) const
template int DynamicVectorClass<BuildingTypeDistributionObject>::FindItemIndex(BuildingTypeDistributionObject const &) const;
// gamemd 0x50FE00 VectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::GetItemIndex(DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *> const *) const
// gamemd 0x50E7A0 VectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::GetItemIndex(DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *> const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<BuildingTypeDistributionObject>::GetItemIndex(BuildingTypeDistributionObject const *) const;
// (HouseClass::PlanBaseDefense's choices; wave 22a.)
// gamemd 0x50FF50 DynamicVectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::AddItem(DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *> const &) (as 0x477EC0)
template bool DynamicVectorClass<BuildingTypeDistributionObject>::AddItem(BuildingTypeDistributionObject const &);

// ---------------------------------------------------------------------------
// DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>

// gamemd 0x6F2680 VectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::~VectorClass() (deleting)
// gamemd 0x6F2720 DynamicVectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::~DynamicVectorClass() (deleting)
template<>
VectorClass<AITriggerTypeDistributionObject>::~VectorClass()
{
	ClearDistribution(*this);
}

// As the building types' (0x510970): with a caller's buffer the count is
// written into its first word and the elements built behind it (here in
// the buffer itself, see NewDistributionBlock); a new block counts as
// owned even when operator new gave none.
// gamemd 0x6F27F0 VectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::VectorClass(int, DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *> *)
template<>
VectorClass<AITriggerTypeDistributionObject>::VectorClass(int capacity, AITriggerTypeDistributionObject * items)
	: Items(nullptr)
	, Capacity(capacity)
	, IsInitialized(true)
	, IsAllocated(false)
{
	if (capacity != 0) {
		Items = NewDistributionBlock(capacity, items);
		if (items == nullptr) {
			IsAllocated = true;
		}
	}
}

// gamemd 0x6F2400 VectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::Clear()
template<>
void VectorClass<AITriggerTypeDistributionObject>::Clear()
{
	ClearDistribution(*this);
}

// gamemd 0x6F21B0 DynamicVectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::Clear()
template<>
void DynamicVectorClass<AITriggerTypeDistributionObject>::Clear()
{
	this->Count = 0;
	ClearDistribution(*this); // VectorClass::Clear in line
}

// gamemd 0x6F22F0 VectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::SetCapacity(int, DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *> *)
template<>
bool VectorClass<AITriggerTypeDistributionObject>::SetCapacity(int capacity, AITriggerTypeDistributionObject * items)
{
	if (capacity == 0) {
		Clear(); // through the vtable
		return true;
	}
	return SetDistributionCapacity(*this, capacity, items);
}

// gamemd 0x6F24B0 DynamicVectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::SetCapacity(int, DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *> *)
template<>
bool DynamicVectorClass<AITriggerTypeDistributionObject>::SetCapacity(int capacity, AITriggerTypeDistributionObject * items)
{
	if (capacity == 0) {
		this->Clear(); // through the vtable
	} else if (!SetDistributionCapacity(*this, capacity, items)) {
		return false;
	}
	if (this->Capacity < this->Count) {
		this->Count = this->Capacity;
	}
	return true;
}

// The template's bodies, with the element's comparison (both words).
// gamemd 0x6F2210 VectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::GetItem(int) const
template AITriggerTypeDistributionObject VectorClass<AITriggerTypeDistributionObject>::GetItem(int) const;
// gamemd 0x6F2290 VectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::operator==(VectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>> const &) const
template bool VectorClass<AITriggerTypeDistributionObject>::operator==(VectorClass<AITriggerTypeDistributionObject> const &) const;
// gamemd 0x6F2440 VectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::FindItemIndex(DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *> const &) const
template int VectorClass<AITriggerTypeDistributionObject>::FindItemIndex(AITriggerTypeDistributionObject const &) const;
// gamemd 0x6F2640 DynamicVectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::FindItemIndex(DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *> const &) const
template int DynamicVectorClass<AITriggerTypeDistributionObject>::FindItemIndex(AITriggerTypeDistributionObject const &) const;
// gamemd 0x6F2490 VectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::GetItemIndex(DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *> const *) const
// gamemd 0x6F21F0 VectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::GetItemIndex(DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *> const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<AITriggerTypeDistributionObject>::GetItemIndex(AITriggerTypeDistributionObject const *) const;
// (TeamTypeClass::SuggestedTeams' choices.)
// gamemd 0x6F25E0 DynamicVectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::AddItem(DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *> const &) (as 0x477EC0)
template bool DynamicVectorClass<AITriggerTypeDistributionObject>::AddItem(AITriggerTypeDistributionObject const &);
