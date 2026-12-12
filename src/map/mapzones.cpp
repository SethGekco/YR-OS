// The map's path-finding zones: the zone numbers of the cells
// (LevelAndPassability), which zones touch, the per-mover zone groups
// (MovementZones) and the three levels of subzones the hierarchical path
// finder walks. MapClass is declared in map/mapclass.h.
#include "map/mapclass.h"

#include "astar/astarclass.h"
#include "foot/footclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "runtime/vectorbuilt.h"
#include "tube/tubeclass.h"
#include "types/technotypeclass.h"

#include <cstdint>
#include <new>

// The table at 0x82A594, copied from the executable's data: one row per
// MovementZone, one column per PassabilityType.
int const MapClass::MovementAdjustArray[13][8] = {
	{1, 2, 2, 2, 2, 2, 2, 3}, // Normal
	{1, 1, 2, 2, 2, 2, 2, 3}, // Crusher
	{1, 1, 1, 2, 2, 2, 2, 3}, // Destroyer
	{1, 1, 1, 1, 1, 1, 2, 3}, // AmphibiousDestroyer
	{1, 1, 2, 1, 1, 2, 2, 3}, // AmphibiousCrusher
	{1, 2, 2, 1, 1, 2, 2, 3}, // Amphibious
	{1, 1, 1, 2, 2, 2, 1, 3}, // Subterrannean
	{1, 2, 2, 2, 2, 1, 2, 3}, // Infantry
	{1, 1, 1, 2, 2, 1, 2, 3}, // InfantryDestroyer
	{1, 1, 1, 1, 1, 1, 1, 3}, // Fly
	{2, 2, 2, 2, 1, 2, 2, 3}, // Water
	{2, 2, 2, 1, 1, 2, 2, 3}, // WaterBeach
	{1, 1, 1, 2, 2, 2, 2, 3}, // CrusherAll
};

unsigned MapClass::LastConnectedZone = 0; // 0xABDE8C

// ---------------------------------------------------------------------------
// ZoneConnectionClass and its vectors.

// gamemd 0x589680 ZoneConnectionClass::ZoneConnectionClass()
ZoneConnectionClass::ZoneConnectionClass()
	: FromMapCoords{0, 0}
	, ToMapCoords{0, 0}
	, unknown_bool_08(false)
	, Cell(reinterpret_cast<CellClass *>(static_cast<std::intptr_t>(-1))) // 0xFFFFFFFF
{
}

// SetCapacity builds every element of the new storage first
// (runtime/vectorbuilt.h); the DynamicVectorClass one calls the
// constructor, the VectorClass one has it in line.
// gamemd 0x589370 VectorClass<ZoneConnectionClass>::SetCapacity(int, ZoneConnectionClass *)
template<>
bool VectorClass<ZoneConnectionClass>::SetCapacity(int capacity, ZoneConnectionClass * items)
{
	return Vector_SetCapacityBuilt(*this, capacity, items);
}

// gamemd 0x589550 DynamicVectorClass<ZoneConnectionClass>::SetCapacity(int, ZoneConnectionClass *)
template<>
bool DynamicVectorClass<ZoneConnectionClass>::SetCapacity(int capacity, ZoneConnectionClass * items)
{
	return DynamicVector_SetCapacityBuilt(*this, capacity, items);
}

// The template's bodies: GetItem copies the two cells, the flag byte and
// the last word; the comparisons are the struct's (the two cells).
// gamemd 0x588D30 VectorClass<ZoneConnectionClass>::GetItem(int) const
template ZoneConnectionClass VectorClass<ZoneConnectionClass>::GetItem(int) const;
// gamemd 0x589300 VectorClass<ZoneConnectionClass>::operator==(VectorClass<ZoneConnectionClass> const &) const
template bool VectorClass<ZoneConnectionClass>::operator==(VectorClass<ZoneConnectionClass> const &) const;
// gamemd 0x5894D0 VectorClass<ZoneConnectionClass>::FindItemIndex(ZoneConnectionClass const &) const
template int VectorClass<ZoneConnectionClass>::FindItemIndex(ZoneConnectionClass const &) const;
// gamemd 0x5896A0 DynamicVectorClass<ZoneConnectionClass>::FindItemIndex(ZoneConnectionClass const &) const
template int DynamicVectorClass<ZoneConnectionClass>::FindItemIndex(ZoneConnectionClass const &) const;

// ---------------------------------------------------------------------------
// Vectors of SubzoneConnectionStruct. The executable's members differ from
// the template's in building every element as {0, 0}.

// gamemd 0x58AC70 VectorClass<SubzoneConnectionStruct>::VectorClass(int, SubzoneConnectionStruct *)
template<>
VectorClass<SubzoneConnectionStruct>::VectorClass(int capacity, SubzoneConnectionStruct * items)
	: Items(nullptr)
	, Capacity(capacity)
	, IsInitialized(true)
	, IsAllocated(false)
{
	if (capacity != 0) {
		if (items != nullptr) {
			// The caller's buffer is built over as well.
			for (int i = 0; i < capacity; ++i) {
				items[i] = SubzoneConnectionStruct{};
			}
			Items = items;
			return;
		}
		void * const block = ::operator new(static_cast<std::size_t>(capacity) * sizeof(SubzoneConnectionStruct), std::nothrow);
		if (block != nullptr) {
			Items = static_cast<SubzoneConnectionStruct *>(block);
			for (int i = 0; i < capacity; ++i) {
				new (&Items[i]) SubzoneConnectionStruct{};
			}
		}
		// Recorded as owned even when the block was not had.
		IsAllocated = true;
	}
}

// gamemd 0x58AD10 VectorClass<SubzoneConnectionStruct>::operator=(VectorClass<SubzoneConnectionStruct> const &)
template<>
VectorClass<SubzoneConnectionStruct> & VectorClass<SubzoneConnectionStruct>::operator=(
	VectorClass<SubzoneConnectionStruct> const & other)
{
	if (this != &other) {
		Clear(); // through the vtable: a DynamicVectorClass also drops its Count
		Capacity = other.Capacity;
		if (Capacity == 0) {
			Items = nullptr;
			IsAllocated = false;
		} else {
			void * const block = ::operator new(static_cast<std::size_t>(Capacity) * sizeof(SubzoneConnectionStruct), std::nothrow);
			Items = static_cast<SubzoneConnectionStruct *>(block);
			if (Items != nullptr) {
				for (int i = 0; i < Capacity; ++i) {
					new (&Items[i]) SubzoneConnectionStruct{};
				}
				IsAllocated = true;
				for (int i = 0; i < Capacity; ++i) {
					Items[i] = other.Items[i];
				}
			}
			// Quirk, as in the template: with no memory, Capacity keeps the
			// other's value over a null, unowned Items.
		}
	}
	return *this;
}

// The template declares only a default constructor, so the executable's
// (capacity, buffer) constructor is a function that builds the vector in
// place. Its one caller (0x581F90) passes (0, null), which is what the
// default constructor gives.
// gamemd 0x589100 DynamicVectorClass<SubzoneConnectionStruct>::DynamicVectorClass(int, SubzoneConnectionStruct *)
void SubzoneTrackingStruct::ConstructConnections(DynamicVectorClass<SubzoneConnectionStruct> * self, int capacity,
	SubzoneConnectionStruct * items)
{
	::new (static_cast<void *>(self)) DynamicVectorClass<SubzoneConnectionStruct>();
	// VectorClass's constructor (0x58AC70); its storage is handed over.
	VectorClass<SubzoneConnectionStruct> base(capacity, items);
	self->Items = base.Items;
	self->Capacity = base.Capacity;
	self->IsInitialized = base.IsInitialized;
	self->IsAllocated = base.IsAllocated;
	base.Items = nullptr;
	base.Capacity = 0;
	base.IsAllocated = false;
	self->CapacityIncrement = 10;
	self->Count = 0;
}

// The template's assignment is defaulted (memberwise over VectorClass's),
// which does the same; written out so that the executable's function has
// its place.
// gamemd 0x58ABD0 DynamicVectorClass<SubzoneConnectionStruct>::operator=(DynamicVectorClass<SubzoneConnectionStruct> const &)
DynamicVectorClass<SubzoneConnectionStruct> & SubzoneTrackingStruct::AssignConnections(
	DynamicVectorClass<SubzoneConnectionStruct> & to, DynamicVectorClass<SubzoneConnectionStruct> const & from)
{
	to.VectorClass<SubzoneConnectionStruct>::operator=(from); // 0x58AD10's body, in line
	to.Count = from.Count;
	to.CapacityIncrement = from.CapacityIncrement;
	return to;
}

// gamemd 0x589190 DynamicVectorClass<SubzoneConnectionStruct>::SetCapacity(int, SubzoneConnectionStruct *)
template<>
bool DynamicVectorClass<SubzoneConnectionStruct>::SetCapacity(int capacity, SubzoneConnectionStruct * items)
{
	if (capacity == 0) {
		Clear(); // through the vtable
	} else {
		IsInitialized = false;
		SubzoneConnectionStruct * block = items;
		if (items == nullptr) {
			block = static_cast<SubzoneConnectionStruct *>(
				::operator new(static_cast<std::size_t>(capacity) * sizeof(SubzoneConnectionStruct), std::nothrow));
		}
		if (block != nullptr) {
			// New block or the caller's: every element is built.
			for (int i = 0; i < capacity; ++i) {
				new (&block[i]) SubzoneConnectionStruct{};
			}
		}
		IsInitialized = true;
		if (block == nullptr) {
			return false;
		}
		if (Items != nullptr) {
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
	}
	if (Capacity < Count) {
		Count = Capacity;
	}
	return true;
}

// The template's bodies again (the comparison is the struct's: the number
// alone).
// gamemd 0x588C90 DynamicVectorClass<SubzoneConnectionStruct>::Clear()
template void DynamicVectorClass<SubzoneConnectionStruct>::Clear();
// gamemd 0x5892D0 DynamicVectorClass<SubzoneConnectionStruct>::FindItemIndex(SubzoneConnectionStruct const &) const
template int DynamicVectorClass<SubzoneConnectionStruct>::FindItemIndex(SubzoneConnectionStruct const &) const;
// gamemd 0x588CC0 VectorClass<SubzoneConnectionStruct>::GetItemIndex(SubzoneConnectionStruct const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<SubzoneConnectionStruct>::GetItemIndex(SubzoneConnectionStruct const *) const;
// gamemd 0x5890B0 DynamicVectorClass<SubzoneConnectionStruct>::~DynamicVectorClass() (deleting)
template VectorClass<SubzoneConnectionStruct>::~VectorClass();

// ---------------------------------------------------------------------------
// SubzoneTrackingStruct and its vectors.

// gamemd 0x589BD0 SubzoneTrackingStruct::SubzoneTrackingStruct()
SubzoneTrackingStruct::SubzoneTrackingStruct()
{
	// The vector is built empty with a step of 10 (in line), then cleared
	// by a direct call of 0x588C90.
	SubzoneConnections.DynamicVectorClass<SubzoneConnectionStruct>::Clear();
	unknown_word_18 = 0;
	unknown_dword_1C = 0;
	unknown_dword_20 = 0;
}

// gamemd 0x40B070 SubzoneTrackingStruct::~SubzoneTrackingStruct() (deleting)
SubzoneTrackingStruct::~SubzoneTrackingStruct()
{
	// The executable's vector deleting destructor: with flag 2 every
	// element of the array (its count in front) from the last to the
	// first, else the one element, has its connections' vector destroyed
	// in line (vtable 0x7E177C, the storage freed when it is the
	// vector's own, then Items null, IsAllocated false, Capacity 0); with
	// flag 1 the block is freed. Here delete[] and delete do the same;
	// the member's destructor runs after this empty body.
}

// gamemd 0x58A500 SubzoneTrackingStruct::operator=(SubzoneTrackingStruct const &)
SubzoneTrackingStruct & SubzoneTrackingStruct::operator=(SubzoneTrackingStruct const & other)
{
	AssignConnections(SubzoneConnections, other.SubzoneConnections); // 0x58ABD0's body, in line
	unknown_word_18 = other.unknown_word_18;
	unknown_dword_1C = other.unknown_dword_1C;
	unknown_dword_20 = other.unknown_dword_20;
	return *this;
}

// The executable allocates the elements as an array with its count in
// front, builds each one (0x589BD0, or the same in line) and destroys each
// before the block is freed: new[] and delete[] here.

// gamemd 0x58A470 VectorClass<SubzoneTrackingStruct>::~VectorClass() (deleting)
// gamemd 0x58A5B0 DynamicVectorClass<SubzoneTrackingStruct>::~DynamicVectorClass() (deleting)
template<>
VectorClass<SubzoneTrackingStruct>::~VectorClass()
{
	if (Items != nullptr && IsAllocated) {
		delete[] Items;
		Items = nullptr;
	}
	IsAllocated = false;
	Capacity = 0;
}

// gamemd 0x589960 VectorClass<SubzoneTrackingStruct>::Clear()
template<>
void VectorClass<SubzoneTrackingStruct>::Clear()
{
	if (Items != nullptr && IsAllocated) {
		delete[] Items;
		Items = nullptr;
	}
	// Quirk, as in the template: a caller-supplied block stays in Items.
	IsAllocated = false;
	Capacity = 0;
}

// gamemd 0x588D60 DynamicVectorClass<SubzoneTrackingStruct>::Clear()
template<>
void DynamicVectorClass<SubzoneTrackingStruct>::Clear()
{
	Count = 0;
	// VectorClass::Clear in line.
	if (Items != nullptr && IsAllocated) {
		delete[] Items;
		Items = nullptr;
	}
	IsAllocated = false;
	Capacity = 0;
}

// gamemd 0x58AE60 VectorClass<SubzoneTrackingStruct>::VectorClass(int, SubzoneTrackingStruct *)
template<>
VectorClass<SubzoneTrackingStruct>::VectorClass(int capacity, SubzoneTrackingStruct * items)
	: Items(nullptr)
	, Capacity(capacity)
	, IsInitialized(true)
	, IsAllocated(false)
{
	if (capacity == 0) {
		return;
	}
	if (items != nullptr) {
		// The executable writes the count into the caller's first word and
		// builds the elements after it (an array new in place, running four
		// bytes past the buffer), and keeps the address after the count.
		// Replaced by its observable result: the elements built in the
		// buffer, which stays the caller's.
		for (int i = 0; i < capacity; ++i) {
			new (&items[i]) SubzoneTrackingStruct(); // 0x589BD0's body, in line
		}
		Items = items;
		return;
	}
	// Each element built in line: its connections empty with a step of 10
	// and cleared (slot 3), the three numbers 0. A failed allocation
	// leaves no storage, still counted as the vector's own.
	Items = new (std::nothrow) SubzoneTrackingStruct[capacity]; // 0x7C8E17, count word in front
	IsAllocated = true;
}

namespace {

// The new storage of the two SetCapacity bodies. With a caller's buffer the
// executable stores the element count in the buffer's first four bytes and
// builds the elements behind it (the array form of placement new, so the
// buffer must be four bytes longer than its elements); here the elements
// are built in the buffer itself.
SubzoneTrackingStruct * NewTrackingBlock(int capacity, SubzoneTrackingStruct * items)
{
	if (items == nullptr) {
		return new (std::nothrow) SubzoneTrackingStruct[static_cast<std::size_t>(capacity)];
	}
	for (int i = 0; i < capacity; ++i) {
		new (&items[i]) SubzoneTrackingStruct();
	}
	return items;
}

} // namespace

// gamemd 0x589740 VectorClass<SubzoneTrackingStruct>::SetCapacity(int, SubzoneTrackingStruct *)
template<>
bool VectorClass<SubzoneTrackingStruct>::SetCapacity(int capacity, SubzoneTrackingStruct * items)
{
	if (capacity == 0) {
		Clear(); // through the vtable
		return true;
	}
	IsInitialized = false;
	// A negative capacity (an allocation the original could not get) is no
	// block.
	SubzoneTrackingStruct * const block = capacity > 0 ? NewTrackingBlock(capacity, items) : nullptr;
	IsInitialized = true;
	if (block == nullptr) {
		return false;
	}
	if (Items != nullptr) {
		int const kept = (capacity < Capacity) ? capacity : Capacity;
		for (int i = 0; i < kept; ++i) {
			block[i] = Items[i]; // 0x58AD10, then the count, the step and the numbers
		}
		if (IsAllocated) {
			delete[] Items;
			Items = nullptr;
		}
	}
	Items = block;
	Capacity = capacity;
	IsAllocated = (items == nullptr);
	return true;
}

// gamemd 0x589A60 DynamicVectorClass<SubzoneTrackingStruct>::SetCapacity(int, SubzoneTrackingStruct *)
template<>
bool DynamicVectorClass<SubzoneTrackingStruct>::SetCapacity(int capacity, SubzoneTrackingStruct * items)
{
	if (capacity == 0) {
		Clear(); // through the vtable
	} else {
		IsInitialized = false;
		SubzoneTrackingStruct * const block = capacity > 0 ? NewTrackingBlock(capacity, items) : nullptr;
		IsInitialized = true;
		if (block == nullptr) {
			return false;
		}
		if (Items != nullptr) {
			int const kept = (capacity < Capacity) ? capacity : Capacity;
			for (int i = 0; i < kept; ++i) {
				block[i] = Items[i]; // 0x58ABD0, then the numbers
			}
			if (IsAllocated) {
				delete[] Items; // 0x40B070
				Items = nullptr;
			}
		}
		Items = block;
		Capacity = capacity;
		IsAllocated = (items == nullptr);
	}
	if (Capacity < Count) {
		Count = Capacity;
	}
	return true;
}

// The template's bodies: the copy GetItem returns is the struct's copy
// constructor in line, the comparisons are the struct's (the word and the
// first dword).
// gamemd 0x588E10 VectorClass<SubzoneTrackingStruct>::GetItem(int) const
template SubzoneTrackingStruct VectorClass<SubzoneTrackingStruct>::GetItem(int) const;
// gamemd 0x5896F0 VectorClass<SubzoneTrackingStruct>::operator==(VectorClass<SubzoneTrackingStruct> const &) const
template bool VectorClass<SubzoneTrackingStruct>::operator==(VectorClass<SubzoneTrackingStruct> const &) const;
// gamemd 0x5899E0 VectorClass<SubzoneTrackingStruct>::FindItemIndex(SubzoneTrackingStruct const &) const
template int VectorClass<SubzoneTrackingStruct>::FindItemIndex(SubzoneTrackingStruct const &) const;
// gamemd 0x589C10 DynamicVectorClass<SubzoneTrackingStruct>::FindItemIndex(SubzoneTrackingStruct const &) const
template int DynamicVectorClass<SubzoneTrackingStruct>::FindItemIndex(SubzoneTrackingStruct const &) const;
// gamemd 0x589A30 VectorClass<SubzoneTrackingStruct>::GetItemIndex(SubzoneTrackingStruct const *) const
// gamemd 0x588DE0 VectorClass<SubzoneTrackingStruct>::GetItemIndex(SubzoneTrackingStruct const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<SubzoneTrackingStruct>::GetItemIndex(SubzoneTrackingStruct const *) const;

// ---------------------------------------------------------------------------
// The hash buckets. The template's bodies with the entry's comparison (the
// key alone); GetItem copies the whole entry.

// SetCapacity of the subzone buckets builds every entry of the new storage
// (runtime/vectorbuilt.h). The executable builds only the value (number
// and flag 0) and leaves the key raw; here the key is 0 as well.
// gamemd 0x58A8F0 VectorClass<HashObject<unsigned int, SubzoneConnectionStruct>>::SetCapacity(int, HashObject<unsigned int, SubzoneConnectionStruct> *)
template<>
bool VectorClass<HashObject<unsigned, SubzoneConnectionStruct>>::SetCapacity(int capacity,
	HashObject<unsigned, SubzoneConnectionStruct> * items)
{
	return Vector_SetCapacityBuilt(*this, capacity, items);
}

// gamemd 0x58A2A0 DynamicVectorClass<HashObject<unsigned int, SubzoneConnectionStruct>>::SetCapacity(int, HashObject<unsigned int, SubzoneConnectionStruct> *)
template<>
bool DynamicVectorClass<HashObject<unsigned, SubzoneConnectionStruct>>::SetCapacity(int capacity,
	HashObject<unsigned, SubzoneConnectionStruct> * items)
{
	return DynamicVector_SetCapacityBuilt(*this, capacity, items);
}

// The zone table's buckets hold two plain dwords: the template's bodies
// (raw storage, both dwords copied).
// gamemd 0x58A6E0 VectorClass<HashObject<unsigned int, unsigned int>>::SetCapacity(int, HashObject<unsigned int, unsigned int> *)
template bool VectorClass<HashObject<unsigned, unsigned>>::SetCapacity(int, HashObject<unsigned, unsigned> *);
// gamemd 0x58A150 DynamicVectorClass<HashObject<unsigned int, unsigned int>>::SetCapacity(int, HashObject<unsigned int, unsigned int> *)
template bool DynamicVectorClass<HashObject<unsigned, unsigned>>::SetCapacity(int, HashObject<unsigned, unsigned> *);

// gamemd 0x58AF80 DynamicVectorClass<HashObject<unsigned int, SubzoneConnectionStruct>>::AddItem(HashObject<unsigned int, SubzoneConnectionStruct> const &)
template bool DynamicVectorClass<HashObject<unsigned, SubzoneConnectionStruct>>::AddItem(
	HashObject<unsigned, SubzoneConnectionStruct> const &);
// gamemd 0x589030 VectorClass<HashObject<unsigned int, SubzoneConnectionStruct>>::GetItem(int) const
template HashObject<unsigned, SubzoneConnectionStruct> VectorClass<HashObject<unsigned, SubzoneConnectionStruct>>::GetItem(int) const;
// gamemd 0x58A260 VectorClass<HashObject<unsigned int, SubzoneConnectionStruct>>::operator==(VectorClass<HashObject<unsigned int, SubzoneConnectionStruct>> const &) const
template bool VectorClass<HashObject<unsigned, SubzoneConnectionStruct>>::operator==(
	VectorClass<HashObject<unsigned, SubzoneConnectionStruct>> const &) const;
// gamemd 0x58AA20 VectorClass<HashObject<unsigned int, SubzoneConnectionStruct>>::FindItemIndex(HashObject<unsigned int, SubzoneConnectionStruct> const &) const
template int VectorClass<HashObject<unsigned, SubzoneConnectionStruct>>::FindItemIndex(
	HashObject<unsigned, SubzoneConnectionStruct> const &) const;
// gamemd 0x58A3A0 DynamicVectorClass<HashObject<unsigned int, SubzoneConnectionStruct>>::FindItemIndex(HashObject<unsigned int, SubzoneConnectionStruct> const &) const
template int DynamicVectorClass<HashObject<unsigned, SubzoneConnectionStruct>>::FindItemIndex(
	HashObject<unsigned, SubzoneConnectionStruct> const &) const;
// gamemd 0x588FB0 VectorClass<HashObject<unsigned int, unsigned int>>::GetItem(int) const
template HashObject<unsigned, unsigned> VectorClass<HashObject<unsigned, unsigned>>::GetItem(int) const;
// gamemd 0x58A110 VectorClass<HashObject<unsigned int, unsigned int>>::operator==(VectorClass<HashObject<unsigned int, unsigned int>> const &) const
template bool VectorClass<HashObject<unsigned, unsigned>>::operator==(VectorClass<HashObject<unsigned, unsigned>> const &) const;
// gamemd 0x58A7E0 VectorClass<HashObject<unsigned int, unsigned int>>::FindItemIndex(HashObject<unsigned int, unsigned int> const &) const
template int VectorClass<HashObject<unsigned, unsigned>>::FindItemIndex(HashObject<unsigned, unsigned> const &) const;
// gamemd 0x58A230 DynamicVectorClass<HashObject<unsigned int, unsigned int>>::FindItemIndex(HashObject<unsigned int, unsigned int> const &) const
template int DynamicVectorClass<HashObject<unsigned, unsigned>>::FindItemIndex(HashObject<unsigned, unsigned> const &) const;
// gamemd 0x58A7B0 VectorClass<HashObject<unsigned int, unsigned int>>::Clear()
template void VectorClass<HashObject<unsigned, unsigned>>::Clear();
// gamemd 0x588F60 DynamicVectorClass<HashObject<unsigned int, unsigned int>>::Clear()
template void DynamicVectorClass<HashObject<unsigned, unsigned>>::Clear();
// gamemd 0x58A820 VectorClass<HashObject<unsigned int, unsigned int>>::GetItemIndex(HashObject<unsigned int, unsigned int> const *) const
// gamemd 0x588F90 VectorClass<HashObject<unsigned int, unsigned int>>::GetItemIndex(HashObject<unsigned int, unsigned int> const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<HashObject<unsigned, unsigned>>::GetItemIndex(HashObject<unsigned, unsigned> const *) const;
// gamemd 0x58AB30 VectorClass<HashObject<unsigned int, unsigned int>>::~VectorClass() (deleting)
// gamemd 0x58A630 DynamicVectorClass<HashObject<unsigned int, unsigned int>>::~DynamicVectorClass() (deleting)
template VectorClass<HashObject<unsigned, unsigned>>::~VectorClass();
// gamemd 0x58A9F0 VectorClass<HashObject<unsigned int, SubzoneConnectionStruct>>::Clear()
template void VectorClass<HashObject<unsigned, SubzoneConnectionStruct>>::Clear();
// gamemd 0x588FD0 DynamicVectorClass<HashObject<unsigned int, SubzoneConnectionStruct>>::Clear()
template void DynamicVectorClass<HashObject<unsigned, SubzoneConnectionStruct>>::Clear();
// gamemd 0x58AA60 VectorClass<HashObject<unsigned int, SubzoneConnectionStruct>>::GetItemIndex(HashObject<unsigned int, SubzoneConnectionStruct> const *) const
// gamemd 0x589000 VectorClass<HashObject<unsigned int, SubzoneConnectionStruct>>::GetItemIndex(HashObject<unsigned int, SubzoneConnectionStruct> const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<HashObject<unsigned, SubzoneConnectionStruct>>::GetItemIndex(
	HashObject<unsigned, SubzoneConnectionStruct> const *) const;
// gamemd 0x58AB80 VectorClass<HashObject<unsigned int, SubzoneConnectionStruct>>::~VectorClass() (deleting)
// gamemd 0x58A840 DynamicVectorClass<HashObject<unsigned int, SubzoneConnectionStruct>>::~DynamicVectorClass() (deleting)
template VectorClass<HashObject<unsigned, SubzoneConnectionStruct>>::~VectorClass();
// 0x58A630 and 0x58A840 are the bucket vectors' slot 0 (the vtables
// 0x7ED540 and 0x7ED520): VectorClass's body in line (the VectorClass
// vtables 0x7ED5C0 and 0x7ED5E0 set, the items freed when owned, the
// owned flag and the capacity cleared) behind the compiler's flag 2 path,
// which runs it on each of the count (the dword before the block) from
// the last and frees the block with the count: HashTable's
// `delete[] Buckets` in MapClass's destructor (slot 0 with flag 3).

// Wave 17b: the constructors of these vectors.
//
// The zone connections' vector builds every element with
// ZoneConnectionClass's constructor (both cells 0,0, the flag clear, -1 at
// +0x0C), the caller's buffer as well; a new block is counted as owned even
// when the allocator returned null. The executable's (0x565090, 0x565190)
// make one on the stack.
// gamemd 0x58ADB0 VectorClass<ZoneConnectionClass>::VectorClass(int, ZoneConnectionClass *)
template<>
VectorClass<ZoneConnectionClass>::VectorClass(int capacity, ZoneConnectionClass * items)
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

// The subzone buckets' vector: the value of every entry {0, 0} (the
// neighbour's number and the flag), the key left as it is; the caller's
// buffer as well. MapClass::One_Time builds the buckets with it.
// gamemd 0x58B070 VectorClass<HashObject<unsigned int, SubzoneConnectionStruct>>::VectorClass(int, HashObject<unsigned int, SubzoneConnectionStruct> *)
template<>
VectorClass<HashObject<unsigned, SubzoneConnectionStruct>>::VectorClass(int capacity,
	HashObject<unsigned, SubzoneConnectionStruct> * items)
	: Items(nullptr)
	, Capacity(capacity)
	, IsInitialized(true)
	, IsAllocated(false)
{
	if (capacity != 0) {
		HashObject<unsigned, SubzoneConnectionStruct> * block = items;
		if (block == nullptr) {
			block = static_cast<HashObject<unsigned, SubzoneConnectionStruct> *>(::operator new(
				static_cast<std::size_t>(capacity) * sizeof(HashObject<unsigned, SubzoneConnectionStruct>), std::nothrow));
		}
		if (block != nullptr) {
			for (int i = 0; i < capacity; ++i) {
				new (&block[i].Value) SubzoneConnectionStruct{}; // +0x04 dword, +0x08 byte
			}
		}
		Items = block;
		IsAllocated = (items == nullptr);
	}
}

// The zone table's buckets (two plain dwords): the template's bodies. The
// VectorClass one is MapClass::One_Time's; the DynamicVectorClass one
// (VectorClass's, then no items counted and a growth of 10) is
// MouseClass::Load's (0x5BDF70).
// gamemd 0x58AFF0 VectorClass<HashObject<unsigned int, unsigned int>>::VectorClass(int, HashObject<unsigned int, unsigned int> *)
template VectorClass<HashObject<unsigned, unsigned>>::VectorClass(int, HashObject<unsigned, unsigned> *);
// gamemd 0x5BEA30 DynamicVectorClass<HashObject<unsigned int, unsigned int>>::DynamicVectorClass(int, HashObject<unsigned int, unsigned int> *)
template DynamicVectorClass<HashObject<unsigned, unsigned>>::DynamicVectorClass(int, HashObject<unsigned, unsigned> *);

// ---------------------------------------------------------------------------
// The vectors of PassabilityType (the executable's list of each zone's
// kind; Update_Pathfinding_1 keeps it in a DynamicVectorClass<int>, the
// same bytes): the template's bodies.
// gamemd 0x58AA90 VectorClass<PassabilityType>::~VectorClass() (deleting)
// gamemd 0x58AAE0 DynamicVectorClass<PassabilityType>::~DynamicVectorClass() (deleting)
template VectorClass<PassabilityType>::~VectorClass();
// gamemd 0x589EB0 VectorClass<PassabilityType>::operator==(VectorClass<PassabilityType> const &) const
template bool VectorClass<PassabilityType>::operator==(VectorClass<PassabilityType> const &) const;
// gamemd 0x589EF0 VectorClass<PassabilityType>::SetCapacity(int, PassabilityType *)
template bool VectorClass<PassabilityType>::SetCapacity(int, PassabilityType *);
// gamemd 0x58A030 DynamicVectorClass<PassabilityType>::SetCapacity(int, PassabilityType *)
template bool DynamicVectorClass<PassabilityType>::SetCapacity(int, PassabilityType *);
// gamemd 0x589FA0 VectorClass<PassabilityType>::Clear()
template void VectorClass<PassabilityType>::Clear();
// gamemd 0x588F00 DynamicVectorClass<PassabilityType>::Clear()
template void DynamicVectorClass<PassabilityType>::Clear();
// gamemd 0x589FD0 VectorClass<PassabilityType>::FindItemIndex(PassabilityType const &) const
template int VectorClass<PassabilityType>::FindItemIndex(PassabilityType const &) const;
// gamemd 0x58A0E0 DynamicVectorClass<PassabilityType>::FindItemIndex(PassabilityType const &) const
template int DynamicVectorClass<PassabilityType>::FindItemIndex(PassabilityType const &) const;
// gamemd 0x58A010 VectorClass<PassabilityType>::GetItemIndex(PassabilityType const *) const
// gamemd 0x588F30 VectorClass<PassabilityType>::GetItemIndex(PassabilityType const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<PassabilityType>::GetItemIndex(PassabilityType const *) const;
// gamemd 0x588F50 VectorClass<PassabilityType>::GetItem(int) const
template PassabilityType VectorClass<PassabilityType>::GetItem(int) const;

// gamemd 0x589E20 MapClass::AddSubzoneConnection(HashTable<unsigned int, SubzoneConnectionStruct> *, int, HashObject<unsigned int, SubzoneConnectionStruct> const *) (?)
bool MapClass::AddSubzoneConnection(HashTable<unsigned, SubzoneConnectionStruct> * table, int bucket,
	HashObject<unsigned, SubzoneConnectionStruct> const * object)
{
	DynamicVectorClass<HashObject<unsigned, SubzoneConnectionStruct>> & entries = table->Buckets[bucket];
	for (int i = 0; i < entries.Count; ++i) {
		if (entries.Items[i].Key == object->Key) {
			return false;
		}
	}
	// AddItem in line; its failure is not reported.
	entries.AddItem(*object);
	return true;
}

// ---------------------------------------------------------------------------
// Zones.

namespace {

int Distance(int a, int b)
{
	int const d = a - b;
	return d < 0 ? -d : d;
}

} // namespace

// gamemd 0x56CB90 MapClass::FloodZone(CellLevelPassabilityStruct *, unsigned, int *) (?)
int MapClass::FloodZone(CellLevelPassabilityStruct * start, unsigned zone, int * runLength)
{
	// The original walks raw pointers; here the entries are indices, and
	// one outside the array is of no kind (-1), in no zone and at level 0,
	// and is never written.
	CellLevelPassabilityStruct * const entries = LevelAndPassability;
	int const count = ValidMapCellCount;
	auto const inside = [count](int at) { return at >= 0 && at < count; };
	auto const kindAt = [&](int at) -> int {
		return inside(at) ? static_cast<unsigned char>(entries[at].CellPassability) : -1;
	};
	auto const levelAt = [&](int at) -> int {
		return inside(at) ? static_cast<unsigned char>(entries[at].CellLevel) : 0;
	};
	auto const zoneAt = [&](int at) -> unsigned { return inside(at) ? entries[at].ZoneArrayIndex : 0u; };

	unsigned const id = zone & 0xFFFF;
	// Records that zone `other` touches the one being filled, unless the
	// pair is in the table already; `other` is the last one linked either
	// way (and also when a full bucket could not grow).
	auto const connect = [&](unsigned other) {
		unsigned const key = other << 16 | id;
		DynamicVectorClass<HashObject<unsigned, unsigned>> & bucket =
			unknown_pointer_14->Buckets[ZoneConnectionBucket(other, zone)];
		LastConnectedZone = other;
		for (int i = 0; i < bucket.Count; ++i) {
			if (bucket.Items[i].Key == key) {
				return;
			}
		}
		bucket.AddItem(HashObject<unsigned, unsigned>{key, key}); // in line
	};

	int const origin = static_cast<int>(start - entries);
	int const kind = kindAt(origin);
	bool const anyLevel = kind == 6; // Impassable: its neighbours are linked whatever their level
	int level = levelAt(origin);

	// Left, from the start itself: each level within 1 of the one before.
	int left = origin;
	do {
		if (Distance(levelAt(left), level) >= 2) {
			break;
		}
		entries[left].ZoneArrayIndex = static_cast<unsigned short>(zone);
		level = levelAt(left);
		--left;
	} while (kindAt(left) == kind);
	// `left` is the first entry not taken. One that has a zone already is a
	// neighbour.
	unsigned other = zoneAt(left);
	if (other != 0 && (Distance(levelAt(left), level) < 2 || anyLevel) && other != LastConnectedZone && other != id) {
		connect(other);
	}

	// Right, from the start again. Quirk kept: the level left over from the
	// walk to the left (the leftmost cell's) is the first one compared, and
	// the tolerance here is 3 levels, not 1.
	int right = origin;
	while (kindAt(right) == kind && Distance(levelAt(right), level) < 4) {
		entries[right].ZoneArrayIndex = static_cast<unsigned short>(zone);
		level = levelAt(right);
		++right;
	}
	other = zoneAt(right);
	if (other != 0 && (Distance(levelAt(right), level) < 2 || anyLevel) && other != LastConnectedZone && other != id) {
		connect(other);
	}

	int filled = right - left - 1;
	*runLength = right - origin - 1;

	// The rows above and below, from the entry over (under) `left` to the
	// one over (under) `right`. The level of each is compared with an entry
	// of this row: the one diagonally right of it, the one straight below
	// (above) for the last but one, the one diagonally left for the last.
	int const stride = MapRect.Height + 1 + MapRect.Width;
	int const upEnd = right - stride - 1;
	for (int up = left - stride; up <= upEnd + 1;) {
		other = zoneAt(up);
		int const beside = up < upEnd ? up + stride + 1 : (up == upEnd ? up + stride : up + stride - 1);
		if (other != 0) {
			if (other != id && other != LastConnectedZone
				&& (Distance(levelAt(up), levelAt(beside)) < 2 || anyLevel)) {
				connect(other);
			}
			++up;
		} else if (kindAt(up) != kind || Distance(levelAt(up), levelAt(beside)) > 1) {
			++up;
		} else {
			// The fill gives the entry its zone; it is looked at once more
			// (as a filled one) where the run it started ends.
			int run = 0;
			filled += FloodZone(entries + up, zone, &run);
			up += run;
		}
	}
	int const downEnd = right + stride;
	for (int down = left + stride; down <= downEnd;) {
		other = zoneAt(down);
		int const beside = down < downEnd - 1 ? down - stride + 1 : (down == downEnd - 1 ? down - stride : down - stride - 1);
		if (other == 0) {
			if (kindAt(down) == kind && Distance(levelAt(down), levelAt(beside)) < 2) {
				int run = 0;
				filled += FloodZone(entries + down, zone, &run);
				down += run;
			} else {
				++down;
			}
		} else {
			if (other != id && other != LastConnectedZone
				&& (Distance(levelAt(down), levelAt(beside)) < 2 || anyLevel)) {
				connect(other);
			}
			++down;
		}
	}
	return filled;
}

// gamemd 0x56C510 MapClass::Update_Pathfinding_1()
unsigned MapClass::Update_Pathfinding_1()
{
	unsigned largest = 0xFFFFFFFF;
	int largestCells = -1;
	// The PassabilityType of each zone, by zone number (a
	// DynamicVectorClass<PassabilityType> with a step of 300 in the
	// executable; the template instantiation for int has the same bytes).
	DynamicVectorClass<int> kinds;
	kinds.CapacityIncrement = 300;

	for (int i = 0; i < unknown_pointer_14->BucketCount; ++i) {
		unknown_pointer_14->Buckets[i].Clear(); // slot 3
	}
	for (unsigned short *& zones : MovementZones) {
		if (zones != nullptr) {
			delete[] zones;
			zones = nullptr;
		}
	}
	for (int i = 0; i < ValidMapCellCount; ++i) {
		LevelAndPassability[i].ZoneArrayIndex = 0;
	}

	// Zone 0 is no zone: OutsideMap.
	unsigned zone = 1;
	kinds.AddItem(7);
	int run = 0;
	for (int at = 0; at < ValidMapCellCount;) {
		int const kind = static_cast<unsigned char>(LevelAndPassability[at].CellPassability);
		if (kind == 7 || LevelAndPassability[at].ZoneArrayIndex != 0) {
			++at;
			continue;
		}
		LastConnectedZone = 0;
		int const cells = FloodZone(LevelAndPassability + at, zone, &run);
		if (largestCells < cells) {
			largest = zone & 0xFFFF;
			largestCells = cells;
		}
		kinds.AddItem(kind);
		++zone;
		at += run;
	}
	somecount_4C = static_cast<int>(zone & 0xFFFF);

	// The zone connections (bridges and tunnels) that are open link the
	// zones of their two ends, last connection first.
	for (int i = ZoneConnections.Count - 1; i >= 0; --i) {
		ZoneConnectionClass const & connection = ZoneConnections.Items[i];
		if (!connection.unknown_bool_08) {
			continue;
		}
		unsigned const from = LevelAndPassability[GetLevelAndPassabilityIndex(connection.FromMapCoords)].ZoneArrayIndex;
		unsigned const to = LevelAndPassability[GetLevelAndPassabilityIndex(connection.ToMapCoords)].ZoneArrayIndex;
		if (to == from) {
			continue;
		}
		unsigned const low = to < from ? to : from;
		unsigned const high = to < from ? from : to;
		unsigned const key = low << 16 | high;
		DynamicVectorClass<HashObject<unsigned, unsigned>> & bucket =
			unknown_pointer_14->Buckets[ZoneConnectionBucket(low, high)];
		bool found = false;
		for (int k = 0; k < bucket.Count; ++k) {
			if (bucket.Items[k].Key == key) {
				found = true;
				break;
			}
		}
		if (!found) {
			bucket.AddItem(HashObject<unsigned, unsigned>{key, key}); // in line
		}
	}

	// The neighbours of each zone, from the pairs of all 256 buckets: first
	// counted, then listed.
	int const zones = somecount_4C;
	unsigned short * const counts = new unsigned short[static_cast<std::size_t>(zones)];
	for (int i = 0; i < zones; ++i) {
		counts[i] = 0;
	}
	for (int b = 0; b < 256; ++b) {
		DynamicVectorClass<HashObject<unsigned, unsigned>> const & bucket = unknown_pointer_14->Buckets[b];
		for (int k = 0; k < bucket.Count; ++k) {
			unsigned const pair = bucket.Items[k].Value;
			++counts[pair & 0xFFFF];
			++counts[pair >> 16];
		}
	}
	unsigned short ** const neighbours = new unsigned short *[static_cast<std::size_t>(zones)];
	for (int i = 0; i < zones; ++i) {
		neighbours[i] = new unsigned short[counts[i]];
	}
	for (int i = 0; i < zones; ++i) {
		counts[i] = 0;
	}
	for (int b = 0; b < 256; ++b) {
		DynamicVectorClass<HashObject<unsigned, unsigned>> const & bucket = unknown_pointer_14->Buckets[b];
		for (int k = 0; k < bucket.Count; ++k) {
			unsigned const pair = bucket.Items[k].Value;
			unsigned const low = pair & 0xFFFF;
			unsigned const high = pair >> 16;
			neighbours[low][counts[low]] = static_cast<unsigned short>(high);
			neighbours[high][counts[high]] = static_cast<unsigned short>(low);
			++counts[low];
			++counts[high];
		}
	}
	unsigned char * const kindOf = new unsigned char[static_cast<std::size_t>(zones)];
	for (int i = 0; i < zones; ++i) {
		kindOf[i] = static_cast<unsigned char>(kinds.Items[i]);
	}

	// One table per MovementZone: 1 for a zone that mover cannot pass,
	// otherwise the number (from 2) of the group of passable zones it is
	// linked with.
	unsigned short * const pending = new unsigned short[static_cast<std::size_t>(zones)];
	for (int mover = 0; mover < 13; ++mover) {
		int const * const adjust = MovementAdjustArray[mover];
		unsigned short group = 2;
		unsigned short * const table = new unsigned short[static_cast<std::size_t>(zones)];
		MovementZones[mover] = table;
		for (int i = 0; i < zones; ++i) {
			table[i] = adjust[kindOf[i]] != 1 ? 1 : 0;
		}
		for (int i = 0; i < zones; ++i) {
			if (table[i] != 0) {
				continue;
			}
			int waiting = 1;
			pending[0] = static_cast<unsigned short>(i);
			table[i] = group;
			int const cost = adjust[kindOf[i]];
			do {
				--waiting;
				unsigned short * slot = pending + waiting;
				unsigned const current = *slot;
				// The neighbours last to first; each new one goes on the
				// stack, the first over the entry just taken off.
				for (int k = counts[current] - 1; k >= 0; --k) {
					unsigned const next = neighbours[current][k];
					if (adjust[kindOf[next]] == cost && table[next] == 0) {
						*slot = static_cast<unsigned short>(next);
						++waiting;
						++slot;
						table[next] = group;
					}
				}
			} while (waiting != 0);
			++group;
		}
		table[0] = 0xFFFF;
	}

	for (int i = 0; i < zones; ++i) {
		delete[] neighbours[i];
	}
	delete[] kindOf;
	delete[] neighbours;
	delete[] counts;
	delete[] pending;
	return largest;
}

namespace {

// The eight neighbours of an entry, north first and clockwise, for a row
// of `stride` entries (the order of the executable's stack array).
void RingOffsets(int stride, int offsets[8])
{
	offsets[0] = -stride;
	offsets[1] = 1 - stride;
	offsets[2] = 1;
	offsets[3] = stride + 1;
	offsets[4] = stride;
	offsets[5] = stride - 1;
	offsets[6] = -1;
	offsets[7] = -1 - stride;
}

} // namespace

// gamemd 0x56D460 MapClass::ResetZones(CellStruct const &)
void MapClass::ResetZones(CellStruct const & cell)
{
	int const index = GetLevelAndPassabilityIndex(cell); // in line
	CellLevelPassabilityStruct & entry = LevelAndPassability[index];
	// The neighbours' row length is the global map's.
	int offsets[8];
	RingOffsets(Instance.MapRect.Height + 1 + Instance.MapRect.Width, offsets);
	if (entry.CellPassability == 7) {
		return;
	}
	// The neighbours are read unchecked: an entry at the array's edge
	// reads the memory around it.
	auto const kindAt = [&](int at) -> int {
		if constexpr (Fixes::Enabled) {
			// FIX ResetZonesRingBound: the executable reads the neighbours
			// of an entry at the edge of the array unchecked (the memory
			// around it); this counts a neighbour outside it as
			// OutsideMap, in zone 0.
			if (at < 0 || at >= ValidMapCellCount) {
				return 7;
			}
		}
		return static_cast<unsigned char>(LevelAndPassability[at].CellPassability);
	};
	auto const zoneAt = [&](int at) -> unsigned {
		if constexpr (Fixes::Enabled) {
			if (at < 0 || at >= ValidMapCellCount) { // FIX ResetZonesRingBound
				return 0u;
			}
		}
		return LevelAndPassability[at].ZoneArrayIndex;
	};
	// The zone groups are read unchecked (through null before the zones
	// were first numbered).
	unsigned short const * const groups = MovementZones[0];
	bool haveGroups = true;
	if constexpr (Fixes::Enabled) {
		// FIX ResetZonesNoGroups: the executable reads the zone groups
		// through a null MovementZones[0] (a fault); this numbers the zones
		// anew.
		haveGroups = groups != nullptr;
	}
	for (int i = 0; i < 8 && haveGroups; ++i) {
		if (kindAt(index + offsets[i]) != 0) {
			continue;
		}
		// The first Passable neighbour decides.
		int changes = 0;
		unsigned last = 0;
		for (int k = 0; k < 8; ++k) {
			unsigned const zone = zoneAt(index + offsets[k]);
			if (groups[zone] != groups[last] && kindAt(index + offsets[k]) != 7) {
				++changes;
				last = zone;
			}
		}
		if (changes < 4 && entry.CellPassability == 0) {
			entry.ZoneArrayIndex = static_cast<unsigned short>(zoneAt(index + offsets[i]));
			return;
		}
		break;
	}
	Update_Pathfinding_1();
}

// gamemd 0x56D5A0 MapClass::RecalculateZones(CellStruct const &)
void MapClass::RecalculateZones(CellStruct const & cell)
{
	int const index = GetLevelAndPassabilityIndex(cell); // in line
	CellLevelPassabilityStruct & entry = LevelAndPassability[index];
	int offsets[8];
	RingOffsets(Instance.MapRect.Height + 1 + Instance.MapRect.Width, offsets);
	if (entry.CellPassability == 7) {
		return;
	}
	// The neighbours and the zone groups are read unchecked, as in
	// ResetZones.
	auto const kindAt = [&](int at) -> int {
		if constexpr (Fixes::Enabled) {
			// FIX RecalculateZonesRingBound: the executable reads the
			// neighbours of an entry at the edge of the array unchecked
			// (the memory around it); this counts a neighbour outside it
			// as OutsideMap, in zone 0.
			if (at < 0 || at >= ValidMapCellCount) {
				return 7;
			}
		}
		return static_cast<unsigned char>(LevelAndPassability[at].CellPassability);
	};
	auto const zoneAt = [&](int at) -> unsigned {
		if constexpr (Fixes::Enabled) {
			if (at < 0 || at >= ValidMapCellCount) { // FIX RecalculateZonesRingBound
				return 0u;
			}
		}
		return LevelAndPassability[at].ZoneArrayIndex;
	};
	unsigned short const * const groups = MovementZones[0];
	bool haveGroups = true;
	if constexpr (Fixes::Enabled) {
		// FIX RecalculateZonesNoGroups: the executable reads the zone
		// groups through a null MovementZones[0] (a fault); this numbers
		// the zones anew.
		haveGroups = groups != nullptr;
	}
	int const own = static_cast<unsigned char>(entry.CellPassability);
	for (int i = 0; i < 8 && haveGroups; ++i) {
		if (kindAt(index + offsets[i]) != own) {
			continue;
		}
		// The first neighbour of the entry's own kind decides.
		int changes = 0;
		unsigned last = 0;
		for (int k = 0; k < 8; ++k) {
			unsigned const zone = zoneAt(index + offsets[k]);
			if (groups[zone] != groups[last] && kindAt(index + offsets[k]) != 7) {
				++changes;
				last = zone;
			}
		}
		if (changes < 4) {
			entry.ZoneArrayIndex = static_cast<unsigned short>(zoneAt(index + offsets[i]));
			return;
		}
		break;
	}
	Update_Pathfinding_1();
}

// ---------------------------------------------------------------------------
// Subzones.

// gamemd 0x5824A0 MapClass::FloodSubzone(LevelAndPassabilityStruct2 *, int, unsigned, RectangleStruct const *, CellStruct const *) (?)
int MapClass::FloodSubzone(LevelAndPassabilityStruct2 * start, int level, unsigned subzone, RectangleStruct const * bounds,
	CellStruct const * position)
{
	// As in FloodZone the entries are indices here: one outside the array
	// is in no zone (a value no entry has), has no subzone and level 0, and
	// is never written.
	LevelAndPassabilityStruct2 * const entries = LevelAndPassabilityStruct2pointer_70;
	int const count = ValidMapCellCount;
	auto const inside = [count](int at) { return at >= 0 && at < count; };
	auto const zoneAt = [&](int at) -> int { return inside(at) ? entries[at].word_0[3] : 0x10000; };
	auto const levelAt = [&](int at) -> int { return inside(at) ? entries[at].CellLevel : 0; };
	auto const numberAt = [&](int at) -> int { return inside(at) ? entries[at].word_0[level] : 0; };

	int const origin = static_cast<int>(start - entries);
	int const zone = start->word_0[3];
	int const y = position->Y;
	int x = position->X;
	int const left = bounds->X;
	int const top = bounds->Y;
	int const right = bounds->Width - 1 + left;
	int const bottom = bounds->Height - 1 + top;
	int const id = static_cast<int>(subzone & 0xFFFF);
	// The neighbour linked last, a local of each call.
	int last = -1;
	HashTable<unsigned, SubzoneConnectionStruct> * const table = unknown_80[level];

	// Records that subzone `other` touches this one, unless the pair is in
	// the table already. `outside` is the value's flag.
	auto const connect = [&](int other, bool outside) {
		unsigned const key = static_cast<unsigned>(other) << 16 | static_cast<unsigned>(id);
		DynamicVectorClass<HashObject<unsigned, SubzoneConnectionStruct>> & bucket =
			table->Buckets[ZoneConnectionBucket(static_cast<unsigned>(other), subzone)];
		last = other;
		for (int i = 0; i < bucket.Count; ++i) {
			if (bucket.Items[i].Key == key) {
				return;
			}
		}
		HashObject<unsigned, SubzoneConnectionStruct> entry;
		entry.Key = key;
		entry.Value.unknown_dword_0 = key;
		entry.Value.unknown_byte_4 = outside ? 1 : 0;
		bucket.AddItem(entry); // in line
	};
	auto const usable = [&](int cellX, int cellY) {
		return IsWithinUsableArea(CellStruct{static_cast<short>(cellX), static_cast<short>(cellY)}, true);
	};

	// Left, from the start itself, not past the block's left edge.
	int levelNow = levelAt(origin);
	int at = origin;
	int atX = x;
	do {
		if (atX < left || Distance(levelAt(at), levelNow) > 1) {
			break;
		}
		entries[at].word_0[level] = static_cast<short>(subzone);
		levelNow = levelAt(at);
		--at;
		--atX;
	} while (zoneAt(at) == zone);
	int const leftEnd = at;
	int const leftX = atX;
	int other = numberAt(leftEnd);
	if (other > 0 && Distance(levelAt(leftEnd), levelNow) < 2 && other != last) {
		if (usable(leftX, y) && usable(leftX + 1, y)) {
			connect(other, false);
		}
	}

	// Right, from the start again and from the start's own level, not
	// past the block's right edge.
	levelNow = levelAt(origin);
	at = origin;
	while (zoneAt(at) == zone && x <= right && Distance(levelAt(at), levelNow) < 2) {
		entries[at].word_0[level] = static_cast<short>(subzone);
		levelNow = levelAt(at);
		++x;
		++at;
	}
	int const rightEnd = at;
	other = numberAt(rightEnd);
	if (other > 0 && Distance(levelAt(rightEnd), levelNow) < 2 && other != last) {
		if (usable(x, y) && usable(x - 1, y)) {
			connect(other, false);
		}
	}
	int const run = rightEnd - origin - 1;

	if (leftX > x) {
		return run;
	}
	int const stride = MapRect.Height + 1 + MapRect.Width;

	// The row above, from over `leftEnd` to over `rightEnd`. Each entry is
	// compared with one of this row: the one diagonally right of the first,
	// the one straight below the middle ones, the one diagonally left of
	// the last.
	at = leftEnd - stride;
	for (int cellX = leftX; cellX <= x;) {
		other = numberAt(at);
		int beside;
		int besideX;
		if (cellX == leftX) {
			beside = at + stride + 1;
			besideX = cellX + 1;
		} else if (cellX < x) {
			beside = at + stride;
			besideX = cellX;
		} else {
			beside = at + stride - 1;
			besideX = cellX - 1;
		}
		if (other == 0 && top < y && left <= cellX && cellX <= right) {
			if (zoneAt(at) == zone && Distance(levelAt(beside), levelAt(at)) < 2) {
				// The fill numbers the entry; it is looked at once more.
				CellStruct const above{static_cast<short>(cellX), static_cast<short>(y - 1)};
				FloodSubzone(entries + at, level, subzone, bounds, &above);
				continue;
			}
		} else if (other != id && other != last && other != 0 && Distance(levelAt(beside), levelAt(at)) < 2
			&& usable(besideX, y) && usable(cellX, y - 1)) {
			connect(other, cellX < left || right < cellX);
		}
		++at;
		++cellX;
	}

	// The row below, the same way.
	at = leftEnd + stride;
	for (int cellX = leftX; cellX <= x;) {
		other = numberAt(at);
		int beside;
		int besideX;
		if (cellX == leftX) {
			beside = at - stride + 1;
			besideX = cellX + 1;
		} else if (cellX < x) {
			beside = at - stride;
			besideX = cellX;
		} else {
			beside = at - stride - 1;
			besideX = cellX - 1;
		}
		if (other == 0 && y < bottom && left <= cellX && cellX <= right) {
			if (zoneAt(at) == zone && Distance(levelAt(at), levelAt(beside)) < 2) {
				CellStruct const below{static_cast<short>(cellX), static_cast<short>(y + 1)};
				FloodSubzone(entries + at, level, subzone, bounds, &below);
				continue;
			}
		} else if (other != id && other != last && other != 0 && Distance(levelAt(beside), levelAt(at)) < 2
			&& usable(besideX, y) && usable(cellX, y + 1)) {
			connect(other, cellX < left || right < cellX);
		}
		++at;
		++cellX;
	}
	return run;
}

namespace {

// The table at 0x82A944, copied from the executable's data: for each of the
// 16 tiles of a bridge set, the direction (FacingType) of one of the two
// cells beside the bridge; the other one is opposite. -1 reads as 7 and 3.
int const BridgeSideFaces[16] = {0, 0, -1, 2, 2, -1, 0, 0, 0, 0, 0, 2, 2, 2, 2, 2};

CellStruct Neighbour(CellStruct const & cell, unsigned face)
{
	return cell + Unsorted::AdjacentCell[face & 7]; // 0x42D510
}

} // namespace

// gamemd 0x582D70 MapClass::LinkSubzonesAcross(ZoneConnectionClass const *, int) (?)
void MapClass::LinkSubzonesAcross(ZoneConnectionClass const * connection, int level)
{
	HashTable<unsigned, SubzoneConnectionStruct> * const table = unknown_80[level];
	CellStruct const from = connection->FromMapCoords;
	CellStruct const to = connection->ToMapCoords;
	// The cells are the global map's (GetCellAt in line).
	CellClass const * const cell = Instance.GetCellAt(from);

	// The two cells beside the first end, and where each leads.
	CellStruct sideA;
	CellStruct sideB;
	CellStruct farA;
	CellStruct farB;
	int rail = -1;
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 TrainBridgeSet (1.05): a rail bridge, as the two
		// kinds.
		rail = Library::Alpha2::Rail_Set_Of(cell);
	}
	if (rail == -1 && !cell->Tile_Is_Bridge() && !cell->Tile_Is_WoodBridge()) {
		// A tunnel: left and right of the way out, and the far ends of the
		// tunnels that start there.
		TubeClass const * const tube = cell->GetTunnel();
		if constexpr (Fixes::Enabled) {
			// FIX MapZoneNoTube: the executable reads the tunnel's exit
			// facing (or, in RebuildZoneConnections, its exit cell) through
			// a null tube when a tunnel tile has no tube (a fault); this
			// links (or lists) nothing for it.
			if (tube == nullptr) {
				return;
			}
		}
		unsigned const face = static_cast<unsigned>(tube->ExitFace); // unchecked
		sideA = Neighbour(from, face + 2);
		sideB = Neighbour(from, face - 2); // added in line
		TubeClass const * const tubeA = Instance.GetCellAt(sideA)->GetTunnel();
		TubeClass const * const tubeB = Instance.GetCellAt(sideB)->GetTunnel();
		if (tubeA == nullptr || tubeB == nullptr) {
			return;
		}
		AStarClass::FollowFaces(&farA, sideA, tubeA->FaceCount, tubeA->Faces);
		AStarClass::FollowFaces(&farB, sideB, tubeB->FaceCount, tubeB->Faces);
	} else {
		// A bridge: the cells across its direction, at both ends.
		int first = cell->Tile_Is_Bridge() ? IsometricTileTypeClass::BridgeSet : IsometricTileTypeClass::WoodBridgeSet;
		if constexpr (Library::Points) {
			if (rail != -1) {
				first = rail;
			}
		}
		unsigned const face = static_cast<unsigned>(BridgeSideFaces[cell->IsoTileTypeIndex - first]);
		sideA = Neighbour(from, face);
		sideB = Neighbour(from, face - 4);
		farA = Neighbour(to, face);
		farB = Neighbour(to, face - 4);
	}

	// The subzone of a cell at this level (the index clamped as in
	// GetLevelAndPassabilityIndex), sign-extended as the original reads it.
	auto const numberOf = [&](CellStruct const & at) -> int {
		return LevelAndPassabilityStruct2pointer_70[GetLevelAndPassabilityIndex(at)].word_0[level];
	};
	// The entry for a pair: key and number (first << 16 | second), the
	// flag clear.
	auto const pairOf = [](int first, int second) {
		HashObject<unsigned, SubzoneConnectionStruct> entry;
		entry.Key = static_cast<unsigned>(first) << 16 | static_cast<unsigned>(second);
		entry.Value.unknown_dword_0 = entry.Key;
		entry.Value.unknown_byte_4 = 0;
		return entry;
	};
	auto const bucketOf = [](int first, int second) {
		return static_cast<int>(ZoneConnectionBucket(static_cast<unsigned>(first), static_cast<unsigned>(second)));
	};
	// The first two pairs are searched for and added in line (0x58AF80).
	auto const link = [&](int first, int second) {
		HashObject<unsigned, SubzoneConnectionStruct> const entry = pairOf(first, second);
		DynamicVectorClass<HashObject<unsigned, SubzoneConnectionStruct>> & bucket = table->Buckets[bucketOf(first, second)];
		for (int i = 0; i < bucket.Count; ++i) {
			if (bucket.Items[i].Key == entry.Key) {
				return;
			}
		}
		bucket.AddItem(entry);
	};
	int first = numberOf(from);
	int second = numberOf(to);
	link(first, second);
	first = numberOf(sideA);
	second = numberOf(farA);
	link(first, second);
	first = numberOf(sideB);
	second = numberOf(farB);
	HashObject<unsigned, SubzoneConnectionStruct> const last = pairOf(first, second);
	AddSubzoneConnection(table, bucketOf(first, second), &last);
}

namespace {

// The count of a level's subzones: unknown_74, unknown_78 or unknown_7C
// (one array of three in the executable).
int & SubzoneCount(MapClass & map, int level)
{
	return level == 0 ? map.unknown_74 : (level == 1 ? map.unknown_78 : map.unknown_7C);
}

// Enters every pair of a level's table in the neighbour lists of both its
// subzones, with the pair's flag. (The same loop closes RebuildSubzones and
// each level of RecalculateSubZones.)
void EnterNeighbours(HashTable<unsigned, SubzoneConnectionStruct> const * table,
	DynamicVectorClass<SubzoneTrackingStruct> & tracking)
{
	for (int b = 0; b < 256; ++b) {
		DynamicVectorClass<HashObject<unsigned, SubzoneConnectionStruct>> const & bucket = table->Buckets[b];
		for (int k = 0; k < bucket.Count; ++k) {
			unsigned const pair = bucket.Items[k].Value.unknown_dword_0;
			unsigned char const flag = bucket.Items[k].Value.unknown_byte_4;
			unsigned const low = pair & 0xFFFF;
			unsigned const high = pair >> 16;
			SubzoneConnectionStruct link;
			link.unknown_dword_0 = high;
			link.unknown_byte_4 = flag;
			tracking.Items[low].SubzoneConnections.AddItem(link); // in line
			link.unknown_dword_0 = low;
			tracking.Items[high].SubzoneConnections.AddItem(link); // in line
		}
	}
}

} // namespace

// gamemd 0x581F90 MapClass::RebuildSubzones(int) (?)
void MapClass::RebuildSubzones(int level)
{
	HashTable<unsigned, SubzoneConnectionStruct> * const table = unknown_80[level];
	DynamicVectorClass<SubzoneTrackingStruct> & tracking = SubzoneTracking[level];
	LevelAndPassabilityStruct2 * const entries = LevelAndPassabilityStruct2pointer_70;
	int const count = ValidMapCellCount;

	for (int i = 0; i < table->BucketCount; ++i) {
		table->Buckets[i].Clear(); // slot 3
	}
	for (int i = 0; i < count; ++i) {
		entries[i].word_0[level] = 0;
		entries[i].word_0[3] = static_cast<short>(LevelAndPassability[i].ZoneArrayIndex);
		entries[i].CellLevel = static_cast<unsigned char>(LevelAndPassability[i].CellLevel);
	}

	// Subzone 0: the OutsideMap placeholder.
	unsigned next = 1;
	tracking.AddItem(SubzoneTrackingStruct()); // in line (0x589100, 0x58A500)
	if (tracking.Items != nullptr) { // the original writes through a null block
		tracking.Items[0].unknown_word_18 = 0;
		tracking.Items[0].unknown_dword_1C = 7;
	}

	// The block the fill is kept in: 2 << level cells a side, moved along
	// with the walk. The row length is the global map's.
	int const block = 1 << ((level + 1) & 0x1F);
	int const mask = block - 1;
	int const stride = Instance.MapRect.Width + 1 + Instance.MapRect.Height;
	RectangleStruct bounds{0, 0, block, block};
	int x = 0;
	int y = 0;
	for (int at = 0; at < count;) {
		unsigned const kind = static_cast<unsigned char>(LevelAndPassability[at].CellPassability);
		// The subzone of the level above at this cell; the top level has
		// none.
		short const above = level + 1 < 3 ? entries[at].word_0[level + 1] : static_cast<short>(0);
		if (kind == 7 || entries[at].word_0[level] != 0) {
			++at;
			++x;
		} else {
			LastConnectedZone = 0;
			CellStruct const position{static_cast<short>(x), static_cast<short>(y)};
			int const run = FloodSubzone(entries + at, level, next, &bounds, &position);
			tracking.AddItem(SubzoneTrackingStruct()); // in line (0x58AC70, 0x588C90, 0x58A500)
			// The fields go to the entry the number names, whether or not
			// the vector took the new one.
			SubzoneTrackingStruct & made = tracking.Items[next & 0xFFFF];
			made.unknown_dword_1C = kind;
			made.unknown_word_18 = static_cast<unsigned short>(above);
			made.SubzoneConnections.CapacityIncrement = 0x10;
			made.unknown_dword_20 = static_cast<unsigned>(GetThreatPosedIndex(position)); // in line
			++next;
			at += run;
			x += run;
		}
		if (x == stride) {
			++y;
			x = 0;
			bounds.Y = y - (y & mask);
			bounds.X = 0;
		} else if ((mask & x) == 0) {
			bounds.X = x;
		}
	}
	SubzoneCount(*this, level) = static_cast<int>(next & 0xFFFF);

	for (int i = 0; i < ZoneConnections.Count; ++i) {
		ZoneConnectionClass const & connection = ZoneConnections.Items[i];
		if (connection.unknown_bool_08) {
			LinkSubzonesAcross(&connection, level);
		}
	}
	EnterNeighbours(table, tracking);
}

// gamemd 0x584550 MapClass::RecalculateSubZones(CellStruct const &)
void MapClass::RecalculateSubZones(CellStruct const & cell)
{
	if (!IsWithinUsableArea(cell, true)) {
		return;
	}
	LevelAndPassabilityStruct2 * const entries = LevelAndPassabilityStruct2pointer_70;
	for (int level = 2; level >= 0; --level) {
		// The block of this level the cell lies in (C remainders: a
		// negative coordinate rounds toward zero).
		int const block = 1 << ((level + 1) & 0x1F);
		int const blockX = cell.X - cell.X % block;
		int const blockY = cell.Y - cell.Y % block;
		RectangleStruct const bounds{blockX, blockY, block, block};
		HashTable<unsigned, SubzoneConnectionStruct> * const table = unknown_80[level];
		DynamicVectorClass<SubzoneTrackingStruct> & tracking = SubzoneTracking[level];
		// The subzones the block's cells were in.
		DynamicVectorClass<unsigned short> old;

		for (int i = 0; i < table->BucketCount; ++i) {
			table->Buckets[i].Clear(); // slot 3
		}
		for (int y = blockY; y < blockY + block; ++y) {
			for (int x = blockX; x < blockX + block; ++x) {
				CellStruct const at{static_cast<short>(x), static_cast<short>(y)};
				int const index = GetLevelAndPassabilityIndex(at);
				LevelAndPassabilityStruct2 & entry = entries[index];
				short const number = entry.word_0[level];
				if (number != 0) {
					int found = old.Count - 1;
					while (found >= 0 && old.Items[found] != static_cast<unsigned short>(number)) {
						--found;
					}
					if (found == -1) {
						old.AddItem(static_cast<unsigned short>(number)); // in line
					}
				}
				entry.word_0[level] = 0;
				entry.word_0[3] = static_cast<short>(LevelAndPassability[index].ZoneArrayIndex);
			}
		}

		// Each of them leaves its neighbours' lists and forgets its own.
		for (int k = old.Count - 1; k >= 0; --k) {
			unsigned const number = old.Items[k];
			SubzoneTrackingStruct & gone = tracking.Items[number];
			for (int j = gone.SubzoneConnections.Count - 1; j >= 0; --j) {
				SubzoneTrackingStruct & neighbour = tracking.Items[gone.SubzoneConnections.Items[j].unknown_dword_0];
				for (int m = neighbour.SubzoneConnections.Count - 1; m >= 0; --m) {
					if (neighbour.SubzoneConnections.Items[m].unknown_dword_0 == number) {
						neighbour.SubzoneConnections.RemoveItem(m); // in line
						break;
					}
				}
			}
			gone.SubzoneConnections.Clear(); // slot 3
		}

		// The block's cells are numbered anew, from the level's next number.
		int next = SubzoneCount(*this, level);
		for (int y = blockY; y < blockY + block; ++y) {
			for (int x = blockX; x < blockX + block; ++x) {
				CellStruct const at{static_cast<short>(x), static_cast<short>(y)};
				if (!IsWithinUsableArea(at, true)) {
					continue;
				}
				int const index = GetLevelAndPassabilityIndex(at); // 0x56D430 and the clamp, twice
				LevelAndPassabilityStruct2 & entry = entries[index];
				unsigned const kind = static_cast<unsigned char>(LevelAndPassability[index].CellPassability);
				if (kind == 7 || entry.word_0[level] != 0) {
					continue;
				}
				FloodSubzone(&entry, level, static_cast<unsigned>(next), &bounds, &at);
				tracking.AddItem(SubzoneTrackingStruct()); // in line (0x58AC70, 0x588C90, 0x58ABD0)
				// As in RebuildSubzones the fields go to the entry the
				// number names.
				SubzoneTrackingStruct & made = tracking.Items[next];
				made.unknown_word_18 = level == 2 ? static_cast<unsigned short>(0) : static_cast<unsigned short>(entry.word_0[level + 1]);
				made.unknown_dword_1C = kind;
				made.SubzoneConnections.CapacityIncrement = 0x10;
				made.unknown_dword_20 = static_cast<unsigned>(GetThreatPosedIndex(at)); // in line
				++next;
				// The test the executable makes here is on the new entry's
				// byte offset (36 times the number) wrapping to zero, which
				// no real count reaches; kept as written. All three levels
				// are then built from nothing.
				if (static_cast<unsigned>(next) * 0x24u == 0) {
					for (int all = 2; all >= 0; --all) {
						SubzoneTracking[all].Clear(); // slot 3
						RebuildSubzones(all);
					}
					AStarClass::Instance.AllocateLevelTables();
					return;
				}
			}
		}
		SubzoneCount(*this, level) = next;

		// The open zone connections with an end in the block, last first.
		for (int i = ZoneConnections.Count - 1; i >= 0; --i) {
			ZoneConnectionClass const & connection = ZoneConnections.Items[i];
			CellStruct const & a = connection.FromMapCoords;
			CellStruct const & b = connection.ToMapCoords;
			bool const fromInside = blockX <= a.X && a.X < blockX + block && blockY <= a.Y && a.Y < blockY + block;
			bool const toInside = blockX <= b.X && b.X < blockX + block && blockY <= b.Y && b.Y < blockY + block;
			if ((fromInside || toInside) && connection.unknown_bool_08) {
				LinkSubzonesAcross(&connection, level);
			}
		}
		EnterNeighbours(table, tracking);
	}

	// The subzones of the 8 x 8 block take the subzone above them, for the
	// two lower levels.
	int const blockX = cell.X - cell.X % 8;
	int const blockY = cell.Y - cell.Y % 8;
	for (int y = blockY; y < blockY + 8; ++y) {
		for (int x = blockX; x < blockX + 8; ++x) {
			CellStruct const at{static_cast<short>(x), static_cast<short>(y)};
			if (!IsWithinUsableArea(at, true)) {
				continue;
			}
			LevelAndPassabilityStruct2 const & entry = entries[GetLevelAndPassabilityIndex(at)];
			for (int level = 0; level < 2; ++level) {
				int const number = entry.word_0[level];
				// The vector's entry of the number is written unchecked.
				bool held = true;
				if constexpr (Fixes::Enabled) {
					// FIX SubzoneTrackingBound: the executable writes the
					// subzone above into the tracking entry of the cell's
					// number unchecked (a number the vector does not have
					// writes past its storage); this skips such a number.
					held = number >= 0 && number < SubzoneTracking[level].Capacity;
				}
				if (held) {
					SubzoneTracking[level].Items[number].unknown_word_18 = static_cast<unsigned short>(entry.word_0[level + 1]);
				}
			}
		}
	}
	AStarClass::Instance.AllocateLevelTables();
}

// gamemd 0x586990 MapClass::Update_Pathfinding_2(DynamicVectorClass<CellStruct> const &)
void MapClass::Update_Pathfinding_2(DynamicVectorClass<CellStruct> const & cells)
{
	// The cell's entry of the two per-cell arrays (0x56D3F0 inlined: this
	// map's row length and count), read unchecked.
	auto const entryOf = [this](CellStruct const & cell) -> LevelAndPassabilityStruct2 * {
		if constexpr (Fixes::Enabled) {
			// FIX MapZoneNoPassArray: the executable writes and reads the
			// entries of the per-cell array at +0x70 without a test for none
			// (a fault on a map without pathfinding tables); this gives a
			// map without the array no entry, and the subzone code nothing
			// to part or link.
			if (LevelAndPassabilityStruct2pointer_70 == nullptr) { // +0x70
				return nullptr;
			}
		}
		int index = (MapRect.Height + 1 + MapRect.Width) * cell.Y + cell.X; // +0xF8, +0xF4
		if (index < 0) {
			index = 0;
		} else if (index >= ValidMapCellCount) { // +0x6C
			index = ValidMapCellCount - 1;
		}
		return &LevelAndPassabilityStruct2pointer_70[index];
	};
	for (int i = cells.Count - 1; i >= 0; --i) {
		if (!IsWithinUsableArea(cells.Items[i], true)) {
			continue;
		}
		if (LevelAndPassabilityStruct2 * const entry = entryOf(cells.Items[i])) {
			entry->word_0[0] = 0;
		}
		// GetCellAt inlined on the global map's array: a position without
		// a cell is the invalid cell, which RecalcAttributes passes over.
		Instance.GetCellAt(cells.Items[i])->RecalcAttributes(-1);
	}
	for (int i = cells.Count - 1; i >= 0; --i) {
		CellStruct const cell = cells.Items[i];
		if (!IsWithinUsableArea(cell, true)) {
			continue;
		}
		LevelAndPassabilityStruct2 const * const entry = entryOf(cell);
		if (entry != nullptr && entry->word_0[0] == 0) {
			RecalculateSubZones(cell);
		}
	}
}

// gamemd 0x5868A0 MapClass::Update_Pathfinding_In(RectangleStruct const &) (?)
void MapClass::Update_Pathfinding_In(RectangleStruct const & cells)
{
	// A local DynamicVectorClass<CellStruct> (vtable 0x7E3890, growing by
	// 10), its AddItem inlined; freed at the end.
	DynamicVectorClass<CellStruct> list;
	for (int x = cells.X; x < cells.Width + cells.X; ++x) {
		// The bounds are read again each time round.
		for (int y = cells.Y; y < cells.Height + cells.Y; ++y) {
			list.AddItem(CellStruct{static_cast<short>(x), static_cast<short>(y)});
		}
	}
	Update_Pathfinding_2(list);
}

// ---------------------------------------------------------------------------
// The zone connections of bridges and tunnels, rebuilt and taken apart when
// a bridge breaks.

// The template's body again (the elements are two dwords).
// gamemd 0x589290 DynamicVectorClass<SubzoneConnectionStruct>::RemoveItem(int)
template bool DynamicVectorClass<SubzoneConnectionStruct>::RemoveItem(int);

namespace {

// Three tables by tile of a bridge set (16 each), copied from the
// executable's data: the tile cell (CellClass::Height, +0x11A) that starts
// a bridge (0x82A734), the direction in which the bridge runs from there
// (0x82A774), and the tile cell that ends one (0x82A7B4). -1: the tile is
// no start or end.
int const BridgeStartCells[16] = {7, 7, -1, 7, 7, -1, 4, 4, 4, 4, 4, 2, 2, 2, 2, 2};
int const BridgeWalkFaces[16] = {2, 2, -1, 4, 4, -1, 2, 2, 2, 2, 2, 4, 4, 4, 4, 4};
int const BridgeEndCells[16] = {-1, -1, 4, -1, -1, 2, 4, 4, 4, 4, 4, 2, 2, 2, 2, 2};

} // namespace

// gamemd 0x56D6E0 MapClass::RebuildZoneConnections() (?)
// (Ghidra's FUN_0056D6E0; from the disassembly.)
void MapClass::RebuildZoneConnections()
{
	ZoneConnections.Clear(); // +0x50, slot 3
	CellIteratorReset();     // in line
	for (CellClass * cell = CellIteratorNext(); cell != nullptr; cell = CellIteratorNext()) {
		int rail = -1;
		if constexpr (Library::Points) {
			// LIBRARY Alpha2 TrainBridgeSet (1.05): a rail bridge, as the
			// two kinds.
			rail = Library::Alpha2::Rail_Set_Of(cell);
		}
		if (rail == -1 && !cell->Tile_Is_Bridge() && !cell->Tile_Is_WoodBridge()) {
			// A tunnel mouth: a tunnel tile with tunnel tiles on both
			// sides along one of the two axes.
			if (!cell->Tile_Is_Tunnel()) {
				continue;
			}
			if (!cell->GetNeighbourCell(static_cast<FacingType>(2))->Tile_Is_Tunnel()
				|| !cell->GetNeighbourCell(static_cast<FacingType>(6))->Tile_Is_Tunnel()) {
				if (!cell->GetNeighbourCell(static_cast<FacingType>(4))->Tile_Is_Tunnel()
					|| !cell->GetNeighbourCell(static_cast<FacingType>(0))->Tile_Is_Tunnel()) {
					continue;
				}
			}
			TubeClass const * tube = cell->GetTunnel();
			if constexpr (Fixes::Enabled) {
				if (tube == nullptr) { // FIX MapZoneNoTube (the exit read through null)
					continue;
				}
			}
			// Each tunnel once: from the end with the lower surface index.
			CellStruct const exit = tube->ExitCell; // +0x28, unchecked
			if (ToSurfaceIndex(cell->MapCoords) >= ToSurfaceIndex(exit)) { // +0x24
				continue;
			}
			tube = cell->GetTunnel(); // asked again
			// AddItem in line: the flag set, 1 in the last word.
			ZoneConnections.AddItem(ZoneConnectionClass(cell->MapCoords, tube->ExitCell, true,
				reinterpret_cast<CellClass *>(static_cast<std::uintptr_t>(1))));
			continue;
		}

		int set = cell->Tile_Is_Bridge() ? IsometricTileTypeClass::BridgeSet : IsometricTileTypeClass::WoodBridgeSet; // 0xAA0E28, 0xABAD1C
		if constexpr (Library::Points) {
			if (rail != -1) {
				set = rail;
			}
		}
		// Within the sixteen of the set: the tile is a bridge tile
		// (Tile_Is_Bridge and Tile_Is_WoodBridge test the sixteen).
		int const tile = cell->IsoTileTypeIndex - set; // +0x38
		if (BridgeStartCells[tile] != static_cast<unsigned char>(cell->SubTileIndex)) { // +0x11A
			continue;
		}
		FacingType const face = static_cast<FacingType>(BridgeWalkFaces[tile]);
		bool found = false;
		bool whole = true;
		// Along the bridge until its end tile, or the edge of the map. A
		// cell on the way that is neither a bridge tile nor carries a
		// bridge overlay (BridgeHead) makes the connection one that is
		// not in use.
		CellClass * walk = cell->GetNeighbourCell(face);
		for (;;) {
			int const x = walk->MapCoords.X;
			int const y = walk->MapCoords.Y;
			int const width = MapRect.Width; // +0xF4
			if (x + y <= width || x - y >= width || y - x >= width || x + y > width + MapRect.Height * 2) { // +0xF8
				break;
			}
			if (found) {
				break;
			}
			int walkRail = -1;
			if constexpr (Library::Points) {
				walkRail = Library::Alpha2::Rail_Set_Of(walk);
			}
			if (walkRail != -1 || walk->Tile_Is_Bridge() || walk->Tile_Is_WoodBridge()) {
				int other = walk->IsoTileTypeIndex
					- (walk->Tile_Is_Bridge() ? IsometricTileTypeClass::BridgeSet : IsometricTileTypeClass::WoodBridgeSet);
				if constexpr (Library::Points) {
					if (walkRail != -1) {
						other = walk->IsoTileTypeIndex - walkRail;
					}
				}
				// -1 is tested for (the tile is a bridge tile, within the
				// sixteen, so the test never holds).
				if (other != -1 && BridgeEndCells[other] == static_cast<unsigned char>(walk->SubTileIndex)) {
					found = true;
				}
			} else if ((walk->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) == 0) { // +0x140, 0x100
				whole = false;
			}
			walk = walk->GetNeighbourCell(face);
		}
		if (!found) {
			continue;
		}
		// The end is one step back from where the walk stopped.
		CellClass const * const end = walk->GetNeighbourCell(static_cast<FacingType>((static_cast<int>(face) - 4) & 7));
		ZoneConnections.AddItem(ZoneConnectionClass(cell->MapCoords, end->MapCoords, whole, nullptr)); // in line; 0 in the last word
	}
}

// gamemd 0x584E50 MapClass::UnlinkSubzonesAcross(ZoneConnectionClass const *) (?)
// (Ghidra's FUN_00584E50; from the disassembly.)
void MapClass::UnlinkSubzonesAcross(ZoneConnectionClass const * connection)
{
	CellStruct const from = connection->FromMapCoords;
	CellStruct const to = connection->ToMapCoords;
	CellClass const * const cell = Instance.GetCellAt(from); // in line, the global map's

	// The cells beside the two ends, across the bridge's direction; for a
	// first cell that is no bridge tile all four stay the zero cell
	// (0xABD480).
	CellStruct sideA{0, 0};
	CellStruct farA{0, 0};
	CellStruct sideB{0, 0};
	CellStruct farB{0, 0};
	if (cell->Tile_Is_Bridge() || cell->Tile_Is_WoodBridge()) {
		int const first = cell->Tile_Is_Bridge() ? IsometricTileTypeClass::BridgeSet : IsometricTileTypeClass::WoodBridgeSet;
		int const tile = cell->IsoTileTypeIndex - first; // a bridge tile: within the sixteen
		unsigned const face = static_cast<unsigned>(BridgeSideFaces[tile]); // 0x82A944
		sideA = Neighbour(from, face);
		sideB = Neighbour(from, face - 4);
		farA = Neighbour(to, face);
		farB = Neighbour(to, face - 4);
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 TrainBridgeSet (1.05): a rail bridge, as the two
		// kinds.
		int const rail = Library::Alpha2::Rail_Set_Of(cell);
		if (rail != -1) {
			unsigned const face = static_cast<unsigned>(BridgeSideFaces[cell->IsoTileTypeIndex - rail]);
			sideA = Neighbour(from, face);
			sideB = Neighbour(from, face - 4);
			farA = Neighbour(to, face);
			farB = Neighbour(to, face - 4);
		}
	}
	if constexpr (Fixes::Enabled) {
		if (LevelAndPassabilityStruct2pointer_70 == nullptr) { // +0x70
			return; // FIX MapZoneNoPassArray (the entries read through null)
		}
	}

	for (int level = 0; level < 3; ++level) {
		DynamicVectorClass<SubzoneTrackingStruct> & tracking = SubzoneTracking[level]; // +0x8C
		auto const numberOf = [&](int index) -> int {
			return LevelAndPassabilityStruct2pointer_70[index].word_0[level];
		};
		// Each subzone forgets the other as a neighbour.
		auto const part = [&](int first, int second) {
			if constexpr (Fixes::Enabled) {
				// FIX MapZoneSubzoneBound: the executable indexes the
				// tracking vector with both subzone numbers unchecked (a
				// read and write past its items for a number outside it);
				// this passes such a pair over.
				if (first < 0 || first >= tracking.Count || second < 0 || second >= tracking.Count) {
					return;
				}
			}
			SubzoneConnectionStruct key;
			key.unknown_dword_0 = static_cast<unsigned>(second);
			key.unknown_byte_4 = 0;
			DynamicVectorClass<SubzoneConnectionStruct> & mine = tracking.Items[first].SubzoneConnections;
			int index = mine.FindItemIndex(key); // slot 4
			if (index != -1) {
				mine.RemoveItem(index); // 0x589290
			}
			key.unknown_dword_0 = static_cast<unsigned>(first);
			DynamicVectorClass<SubzoneConnectionStruct> & theirs = tracking.Items[second].SubzoneConnections;
			index = theirs.FindItemIndex(key);
			if (index != -1) {
				theirs.RemoveItem(index);
			}
		};
		part(numberOf(GetLevelAndPassabilityIndex(from)), numberOf(GetLevelAndPassabilityIndex(to)));
		part(numberOf(GetLevelAndPassabilityIndex(sideA)), numberOf(GetLevelAndPassabilityIndex(farA)));
		// The third pair has both the index clamp and the removal in line.
		part(numberOf(GetLevelAndPassabilityIndex(sideB)), numberOf(GetLevelAndPassabilityIndex(farB)));
	}
}

// gamemd 0x56DAE0 MapClass::DisconnectBridgeAt(CellStruct const *) (?)
// (Ghidra's FUN_0056DAE0.)
bool MapClass::DisconnectBridgeAt(CellStruct const * cell)
{
	int index = FindZoneConnection(*cell, 3, 0);
	if (index == -1) {
		RebuildZoneConnections();
		index = FindZoneConnection(*cell, 3, 0);
		if (index == -1) {
			return false;
		}
	}
	bool any = false;
	for (; index != -1; index = FindZoneConnection(*cell, 3, index + 1)) {
		ZoneConnectionClass & connection = ZoneConnections.Items[index]; // +0x54, 0x10 each
		if (connection.unknown_bool_08) { // +0x08
			UnlinkSubzonesAcross(&connection);
			any = true;
			ZoneConnections.Items[index].unknown_bool_08 = false;
		}
	}
	return any;
}

// (Ghidra's FUN_005851B0; the cells from the disassembly.)
// gamemd 0x5851B0 MapClass::RelinkSubzonesAcross(ZoneConnectionClass const *) (?)
void MapClass::RelinkSubzonesAcross(ZoneConnectionClass const * connection)
{
	CellStruct const from = connection->FromMapCoords;
	CellStruct const to = connection->ToMapCoords;
	CellClass const * const cell = Instance.GetCellAt(from); // in line, the global map's

	// The cells beside the two ends, across the bridge's direction, as
	// UnlinkSubzonesAcross has them. For a first cell that is no bridge
	// tile the executable sets only the last (farB) to the zero cell
	// (0xABD480) and leaves the other three as its stack had them
	// (uninitialized here).
	CellStruct sideA;
	CellStruct farA;
	CellStruct sideB;
	CellStruct farB{0, 0};
	if constexpr (Fixes::Enabled) {
		// FIX MapRelinkSidesUnset: the executable leaves sideA, farA and
		// sideB uninitialized for a first cell that is no bridge tile
		// (stack garbage C++ cannot reproduce, then subzones linked at
		// whatever numbers those cells give); this starts them at the zero
		// cell, as farB.
		sideA = CellStruct{0, 0};
		farA = CellStruct{0, 0};
		sideB = CellStruct{0, 0};
	}
	if (cell->Tile_Is_Bridge() || cell->Tile_Is_WoodBridge()) { // 0x486750, 0x486770
		int const first = cell->Tile_Is_Bridge() ? IsometricTileTypeClass::BridgeSet : IsometricTileTypeClass::WoodBridgeSet; // 0xAA0E28, 0xABAD1C
		int const tile = cell->IsoTileTypeIndex - first; // +0x38; a bridge tile: within the sixteen
		unsigned const face = static_cast<unsigned>(BridgeSideFaces[tile]); // 0x82A944
		sideA = Neighbour(from, face);
		sideB = Neighbour(from, face - 4);
		farA = Neighbour(to, face);
		farB = Neighbour(to, face - 4);
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 TrainBridgeSet (1.05): a rail bridge, as the two
		// kinds.
		int const rail = Library::Alpha2::Rail_Set_Of(cell);
		if (rail != -1) {
			unsigned const face = static_cast<unsigned>(BridgeSideFaces[cell->IsoTileTypeIndex - rail]);
			sideA = Neighbour(from, face);
			sideB = Neighbour(from, face - 4);
			farA = Neighbour(to, face);
			farB = Neighbour(to, face - 4);
		}
	}
	if constexpr (Fixes::Enabled) {
		if (LevelAndPassabilityStruct2pointer_70 == nullptr) { // +0x70
			return; // FIX MapZoneNoPassArray (the entries read through null)
		}
	}

	for (int level = 0; level < 3; ++level) {
		DynamicVectorClass<SubzoneTrackingStruct> & tracking = SubzoneTracking[level]; // +0x8C, Items +0x90
		auto const numberOf = [&](CellStruct const & at) -> int {
			return LevelAndPassabilityStruct2pointer_70[GetLevelAndPassabilityIndex(at)].word_0[level]; // 0x56D3F0
		};
		// Each subzone gains the other as a neighbour (no test whether it
		// has it already; the additions in line, the flag byte 0).
		auto const join = [&](int first, int second) {
			if constexpr (Fixes::Enabled) {
				if (first < 0 || first >= tracking.Count || second < 0 || second >= tracking.Count) {
					return; // FIX MapZoneSubzoneBound (indexed unchecked)
				}
			}
			SubzoneConnectionStruct link;
			link.unknown_dword_0 = static_cast<unsigned>(second);
			link.unknown_byte_4 = 0;
			tracking.Items[first].SubzoneConnections.AddItem(link);
			link.unknown_dword_0 = static_cast<unsigned>(first);
			tracking.Items[second].SubzoneConnections.AddItem(link);
		};
		join(numberOf(from), numberOf(to));
		join(numberOf(sideA), numberOf(farA));
		join(numberOf(sideB), numberOf(farB));
	}
}

// (Ghidra's FUN_0056DB70.)
// gamemd 0x56DB70 MapClass::ConnectBridgeAt(CellStruct const *) (?)
bool MapClass::ConnectBridgeAt(CellStruct const * cell)
{
	int index = FindZoneConnection(*cell, 3, 0);
	if (index == -1) {
		RebuildZoneConnections();
		index = FindZoneConnection(*cell, 3, 0);
		if (index == -1) {
			return false;
		}
	}
	bool split = false;
	for (; index != -1; index = FindZoneConnection(*cell, 3, index + 1)) {
		if (!ZoneConnections.Items[index].unknown_bool_08) { // +0x54, +0x08
			ZoneConnections.Items[index].unknown_bool_08 = true;
			RelinkSubzonesAcross(&ZoneConnections.Items[index]);
			ZoneConnectionClass const & connection = ZoneConnections.Items[index];
			if (!AreCellsInSameZone(&connection.FromMapCoords, &connection.ToMapCoords, 0, false, false, false)) { // 0x56D100
				split = true;
			}
		}
	}
	return split;
}

// ---------------------------------------------------------------------------
// The path finder's questions about one subzone.

unsigned char MapClass::FloodSubzoneReached[8][8] = {}; // 0xABDE48
CellClass * MapClass::FloodSubzoneStack[63] = {};       // 0xABDA68; at most 63 cells wait (8 x 8 less the first)

// The static initializer 0x585EE0 stores the four corners as dwords (X in
// the low word).
CellStruct MapClass::ThreatBlockCorners[4] = {
	{static_cast<short>(InitialValues::g_abd460 & 0xFFFF), static_cast<short>(InitialValues::g_abd460 >> 16)},
	{static_cast<short>(InitialValues::g_abd464 & 0xFFFF), static_cast<short>(InitialValues::g_abd464 >> 16)},
	{static_cast<short>(InitialValues::g_abd468 & 0xFFFF), static_cast<short>(InitialValues::g_abd468 >> 16)},
	{static_cast<short>(InitialValues::g_abd46c & 0xFFFF), static_cast<short>(InitialValues::g_abd46c >> 16)},
};

// The tables at 0x82A984 and 0x82A9C4, copied from the executable's data:
// by direction (0 north, 2 east, 4 south, 6 west), two corner indices.
int const MapClass::ThreatCornerPairs[2][8][2] = {
	{{0, 1}, {1, 1}, {1, 3}, {3, 3}, {2, 3}, {2, 2}, {0, 2}, {0, 0}}, // around the first subzone
	{{2, 3}, {2, 2}, {0, 2}, {0, 0}, {0, 1}, {1, 1}, {1, 3}, {3, 3}}, // around the second
};

namespace {

// Whether the words noted hold `value`, looked for from the last (the
// executable's loop, in line twice; the word is compared with the value
// widened).
bool Holds(DynamicVectorClass<unsigned short> const & noted, unsigned value)
{
	for (int index = noted.Count - 1; index >= 0; --index) {
		if (noted.Items[index] == value) {
			return true;
		}
	}
	return false;
}

} // namespace

// gamemd 0x5840C0 MapClass::FloodSubzone(CellClass *, int, DynamicVectorClass<unsigned short> &, FootClass *) (?)
bool MapClass::FloodSubzone(CellClass * cell, int level, DynamicVectorClass<unsigned short> & neighbours, FootClass * foot)
{
	int const size = 1 << (level + 1);
	int const mask = size - 1;
	// The other subzones met at the flood's edge (0x42DD60, then emptied
	// in line: no storage, a step of 10).
	DynamicVectorClass<unsigned short> met;
	for (int x = 0; x < size; ++x) {
		for (int y = 0; y < size; ++y) {
			FloodSubzoneReached[x][y] = 0;
		}
	}
	// 0x56D430 and the clamp, in line.
	unsigned short const subzone = static_cast<unsigned short>(
		LevelAndPassabilityStruct2pointer_70[GetLevelAndPassabilityIndex(cell->MapCoords)].word_0[level]); // +0x70
	FloodSubzoneStack[0] = cell;
	int count = 1;
	FloodSubzoneReached[cell->MapCoords.X & mask][cell->MapCoords.Y & mask] = 1; // +0x24, +0x26
	int const * const adjust = MovementAdjustArray[foot->GetTechnoType()->MovementZone]; // slot 33, +0x5B4
	unsigned short lastMet = 0;
	do {
		--count;
		CellClass * const from = FloodSubzoneStack[count];
		for (int facing = 0; facing < 8; ++facing) {
			CellClass * const next = from->GetNeighbourCell(static_cast<FacingType>(facing)); // 0x481810
			int const x = next->MapCoords.X & mask;
			int const y = next->MapCoords.Y & mask;
			unsigned short const its = static_cast<unsigned short>(
				LevelAndPassabilityStruct2pointer_70[GetLevelAndPassabilityIndex(next->MapCoords)].word_0[level]);
			if (foot->IsCellOccupied(next, static_cast<FacingType>(facing), next->Level, nullptr, true) != 0 // slot 107, +0x11B
				&& adjust[next->Passability] == 1) { // +0x4C
				continue;
			}
			if (its == subzone) {
				if (FloodSubzoneReached[x][y] == 0) {
					FloodSubzoneReached[x][y] = 1;
					FloodSubzoneStack[count] = next;
					++count;
				}
			} else if (its != lastMet && its != 0) {
				lastMet = its;
				if (!Holds(met, its)) {
					met.AddItem(its); // in line
				}
			}
		}
	} while (count > 0);

	// Quirk: the cell looked at is the same on every pass, the start's
	// coordinates plus their own offset within the block (start + (start &
	// mask), not one of the block's cells); only the reached mark read
	// moves over the block. So: true when that one cell is within the
	// usable area, in the subzone, and some mark of the block is clear.
	CellStruct const probe{static_cast<short>(cell->MapCoords.X + (cell->MapCoords.X & mask)),
		static_cast<short>(cell->MapCoords.Y + (cell->MapCoords.Y & mask))};
	for (int x = 0; x < size; ++x) {
		for (int y = 0; y < size; ++y) {
			if (IsWithinUsableArea(probe, true) // 0x578460
				&& LevelAndPassabilityStruct2pointer_70[GetLevelAndPassabilityIndex(probe)].word_0[level]
					== static_cast<short>(subzone) // in line
				&& FloodSubzoneReached[x][y] == 0) {
				return true;
			}
		}
	}

	// Every neighbour of the subzone the flood did not meet, from the last.
	DynamicVectorClass<SubzoneConnectionStruct> const & links =
		SubzoneTracking[level].Items[subzone].SubzoneConnections; // +0x8C, 0x24 each
	for (int index = links.Count - 1; index >= 0; --index) {
		unsigned const other = links.Items[index].unknown_dword_0;
		if (!Holds(met, other)) {
			neighbours.AddItem(static_cast<unsigned short>(other)); // in line
		}
	}
	return false;
}

namespace {

// One estimate of `house`'s ThreatPosedEstimates (the executable reads
// from +0x59F0, the [1][1] entry): the block of the cell (x, y), each
// coordinate a 16-bit value divided by four toward zero.
int BlockThreat(HouseClass const * house, short x, short y)
{
	return static_cast<int>(house->ThreatPosedEstimates[y / 4 + 1][x / 4 + 1]); // +0x57E4
}

// The block a level-2 subzone was started from, back from its
// GetThreatPosedIndex (unknown_dword_20): its first cell (column * 4,
// row * 4), and that cell moved one back along each axis where the
// block's number along it is odd.
struct ThreatBlock
{
	short X;
	short Y;
	short CellX;
	short CellY;
};

ThreatBlock BlockOf(unsigned index)
{
	int const value = static_cast<int>(index);
	int const column = (value - 1) % 0x82;
	int const row = (value - column) / 0x82;
	int const x = column * 4;
	int const y = row * 4 - 4;
	ThreatBlock block;
	block.X = static_cast<short>(x);
	block.Y = static_cast<short>(y);
	block.CellX = static_cast<short>(x - ((x / 4) % 2 != 0 ? 1 : 0));
	block.CellY = static_cast<short>(y - ((y / 4) % 2 != 0 ? 1 : 0));
	return block;
}

// The lower of the two estimates at a pair of corners added to (x, y).
int LowerAround(HouseClass const * house, int const (&pair)[2], short x, short y)
{
	CellStruct const & first = MapClass::ThreatBlockCorners[pair[0]];
	CellStruct const & second = MapClass::ThreatBlockCorners[pair[1]];
	int const one = BlockThreat(house, static_cast<short>(x + first.X), static_cast<short>(y + first.Y));
	int const other = BlockThreat(house, static_cast<short>(x + second.X), static_cast<short>(y + second.Y));
	return one < other ? one : other;
}

} // namespace

// gamemd 0x585F40 MapClass::ZoneThreat(HouseClass *, int, unsigned, unsigned) (?)
int MapClass::ZoneThreat(HouseClass * house, int level, unsigned from, unsigned to) const
{
	if (level == 1) {
		unsigned const index = SubzoneTracking[1].Items[to].unknown_dword_20; // +0xA4, 0x24 each
		return static_cast<int>((&house->ThreatPosedEstimates[0][0])[index]); // +0x57E4
	}
	if (level != 2) {
		return 0;
	}
	ThreatBlock const start = BlockOf(SubzoneTracking[2].Items[from].unknown_dword_20); // +0xBC
	ThreatBlock const end = BlockOf(SubzoneTracking[2].Items[to].unknown_dword_20);
	if (end.CellX == start.CellX && start.CellY == end.CellY) {
		// The same block: the mean of its estimate read twice (the
		// unmoved first cells).
		return (BlockThreat(house, end.X, end.Y) + BlockThreat(house, start.X, start.Y)) >> 1;
	}
	// The direction from the first to the second (0 north, 2 east, 4
	// south, 6 west), from the moved cells.
	int direction;
	if (end.CellX > start.CellX) {
		direction = end.CellY > start.CellY ? 3 : (end.CellY == start.CellY ? 2 : 1);
	} else if (end.CellX < start.CellX) {
		direction = end.CellY > start.CellY ? 5 : (end.CellY < start.CellY ? 7 : 6);
	} else {
		direction = end.CellY > start.CellY ? 4 : 0;
	}
	int const near = LowerAround(house, ThreatCornerPairs[0][direction], start.CellX, start.CellY);
	int const far = LowerAround(house, ThreatCornerPairs[1][direction], end.CellX, end.CellY);
	return (far + near) >> 1;
}
