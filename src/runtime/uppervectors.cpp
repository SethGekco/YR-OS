// The vector instantiations of 0x600000-0x7C8361 whose element types have
// no class of their own in the tree yet (wave 19b, upper range). Each
// function marked above an explicit instantiation is the template body of
// runtime/vectorclass.h again: tools/vectors.py matched its normalized
// pseudocode with a converted instantiation (ledger/vectors.tsv names it;
// the 12-byte ones with the CoordStruct and WaypointClass bodies, which
// compare and copy three words). The three SetCapacity bodies of the
// 12-byte types (vectors.tsv: "differs") were read in the disassembly and
// are specializations below.
#include "runtime/uppervectors.h"

// CellStruct's operators: VC6 instantiates all of VectorClass<CellStruct>
// for the explicit instantiation below, operator== included.
#include "runtime/structures.h"

#include <cstddef>
#include <new>

namespace {

// The new block of the 12-byte SetCapacity bodies: the caller's, else
// capacity * 12 bytes (YRMemory::Allocate, 0x7C8E17); each element is
// constructed (its three words zeroed) in either. Null when the block
// could not be had.
template<class T>
T * Constructed_Block(int capacity, T * items)
{
	T * block = items;
	if (block == nullptr) {
		block = static_cast<T *>(::operator new(static_cast<std::size_t>(capacity) * sizeof(T), std::nothrow));
		if (block == nullptr) {
			return nullptr;
		}
	}
	for (int i = 0; i < capacity; ++i) {
		new (&block[i]) T();
	}
	return block;
}

// VectorClass::SetCapacity over a block from Constructed_Block: the
// template's body otherwise (the kept items copied over the constructed
// ones, the old block freed when owned).
template<class T>
bool Set_Constructed_Capacity(VectorClass<T> & vector, int capacity, T * items)
{
	vector.IsInitialized = false; // +0x0C
	T * const block = Constructed_Block(capacity, items);
	vector.IsInitialized = true;
	if (block == nullptr) {
		return false;
	}
	if (vector.Items != nullptr) { // +0x04
		int const kept = (capacity < vector.Capacity) ? capacity : vector.Capacity; // +0x08
		for (int i = 0; i < kept; ++i) {
			block[i] = vector.Items[i];
		}
		if (vector.IsAllocated) { // +0x0D
			::operator delete(vector.Items); // 0x7C8B3D
			vector.Items = nullptr;
		}
	}
	vector.Items = block;
	vector.Capacity = capacity;
	vector.IsAllocated = (items == nullptr);
	return true;
}

} // namespace

// DiskID (4 bytes, compared whole): the pointer bodies of the template
// again, element size and all.
// gamemd 0x69D460 VectorClass<DiskID>::~VectorClass() (deleting)
// gamemd 0x69C6C0 TypeList<DiskID>::~TypeList() (deleting)
template VectorClass<DiskID>::~VectorClass();
// gamemd 0x69C710 VectorClass<DiskID>::operator==(VectorClass<DiskID> const &) const
template bool VectorClass<DiskID>::operator==(VectorClass<DiskID> const &) const;
// gamemd 0x69C750 VectorClass<DiskID>::SetCapacity(int, DiskID *)
template bool VectorClass<DiskID>::SetCapacity(int, DiskID *);
// gamemd 0x69C890 DynamicVectorClass<DiskID>::SetCapacity(int, DiskID *)
template bool DynamicVectorClass<DiskID>::SetCapacity(int, DiskID *);
// gamemd 0x69C800 VectorClass<DiskID>::Clear()
template void VectorClass<DiskID>::Clear();
// gamemd 0x69C4A0 DynamicVectorClass<DiskID>::Clear()
template void DynamicVectorClass<DiskID>::Clear();
// gamemd 0x69C830 VectorClass<DiskID>::FindItemIndex(DiskID const &) const
template int VectorClass<DiskID>::FindItemIndex(DiskID const &) const;
// gamemd 0x69C940 DynamicVectorClass<DiskID>::FindItemIndex(DiskID const &) const
template int DynamicVectorClass<DiskID>::FindItemIndex(DiskID const &) const;
// gamemd 0x69C870 VectorClass<DiskID>::GetItemIndex(DiskID const *) const
// gamemd 0x69C4D0 VectorClass<DiskID>::GetItemIndex(DiskID const *) const (the TypeList vtable copy)
template int VectorClass<DiskID>::GetItemIndex(DiskID const *) const;
// gamemd 0x69C4F0 VectorClass<DiskID>::GetItem(int) const
template DiskID VectorClass<DiskID>::GetItem(int) const;

// UndoInfoStruct (12 bytes). GetItemIndex divides the byte distance
// unsigned by 12: for an item in the storage, the template's pointer
// difference.
// gamemd 0x6B47A0 VectorClass<UndoInfoStruct>::~VectorClass() (deleting)
// gamemd 0x6B47F0 DynamicVectorClass<UndoInfoStruct>::~DynamicVectorClass() (deleting)
template VectorClass<UndoInfoStruct>::~VectorClass();
// gamemd 0x6B4440 VectorClass<UndoInfoStruct>::operator==(VectorClass<UndoInfoStruct> const &) const
template bool VectorClass<UndoInfoStruct>::operator==(VectorClass<UndoInfoStruct> const &) const;
// gamemd 0x6B45A0 VectorClass<UndoInfoStruct>::Clear()
template void VectorClass<UndoInfoStruct>::Clear();
// gamemd 0x6B43B0 DynamicVectorClass<UndoInfoStruct>::Clear()
template void DynamicVectorClass<UndoInfoStruct>::Clear();
// gamemd 0x6B45D0 VectorClass<UndoInfoStruct>::FindItemIndex(UndoInfoStruct const &) const
template int VectorClass<UndoInfoStruct>::FindItemIndex(UndoInfoStruct const &) const;
// gamemd 0x6B4760 DynamicVectorClass<UndoInfoStruct>::FindItemIndex(UndoInfoStruct const &) const
template int DynamicVectorClass<UndoInfoStruct>::FindItemIndex(UndoInfoStruct const &) const;
// gamemd 0x6B4620 VectorClass<UndoInfoStruct>::GetItemIndex(UndoInfoStruct const *) const
// gamemd 0x6B43E0 VectorClass<UndoInfoStruct>::GetItemIndex(UndoInfoStruct const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<UndoInfoStruct>::GetItemIndex(UndoInfoStruct const *) const;
// gamemd 0x6B4410 VectorClass<UndoInfoStruct>::GetItem(int) const
template UndoInfoStruct VectorClass<UndoInfoStruct>::GetItem(int) const;

// gamemd 0x6B44A0 VectorClass<UndoInfoStruct>::SetCapacity(int, UndoInfoStruct *)
template<>
bool VectorClass<UndoInfoStruct>::SetCapacity(int capacity, UndoInfoStruct * items)
{
	if (capacity == 0) {
		Clear(); // through the vtable (slot 3)
		return true;
	}
	return Set_Constructed_Capacity(*this, capacity, items);
}

// gamemd 0x6B4650 DynamicVectorClass<UndoInfoStruct>::SetCapacity(int, UndoInfoStruct *)
template<>
bool DynamicVectorClass<UndoInfoStruct>::SetCapacity(int capacity, UndoInfoStruct * items)
{
	if (capacity == 0) {
		Clear(); // through the vtable (slot 3)
	} else if (!Set_Constructed_Capacity<UndoInfoStruct>(*this, capacity, items)) {
		return false; // the Count is left as it was
	}
	if (Capacity < Count) { // +0x10
		Count = Capacity;
	}
	return true;
}

// WorldDominationTour::Map::AnimationPalette *: the pointer bodies.
// gamemd 0x76A6D0 VectorClass<WorldDominationTour::Map::AnimationPalette *>::~VectorClass() (deleting)
// gamemd 0x76A720 DynamicVectorClass<WorldDominationTour::Map::AnimationPalette *>::~DynamicVectorClass() (deleting)
template VectorClass<WorldDominationTour::Map::AnimationPalette *>::~VectorClass();
// gamemd 0x76A130 VectorClass<WorldDominationTour::Map::AnimationPalette *>::operator==(VectorClass<WorldDominationTour::Map::AnimationPalette *> const &) const
template bool VectorClass<WorldDominationTour::Map::AnimationPalette *>::operator==(VectorClass<WorldDominationTour::Map::AnimationPalette *> const &) const;
// gamemd 0x76A170 VectorClass<WorldDominationTour::Map::AnimationPalette *>::SetCapacity(int, WorldDominationTour::Map::AnimationPalette * *)
template bool VectorClass<WorldDominationTour::Map::AnimationPalette *>::SetCapacity(int, WorldDominationTour::Map::AnimationPalette * *);
// gamemd 0x76A2B0 DynamicVectorClass<WorldDominationTour::Map::AnimationPalette *>::SetCapacity(int, WorldDominationTour::Map::AnimationPalette * *)
template bool DynamicVectorClass<WorldDominationTour::Map::AnimationPalette *>::SetCapacity(int, WorldDominationTour::Map::AnimationPalette * *);
// gamemd 0x76A220 VectorClass<WorldDominationTour::Map::AnimationPalette *>::Clear()
template void VectorClass<WorldDominationTour::Map::AnimationPalette *>::Clear();
// gamemd 0x769CD0 DynamicVectorClass<WorldDominationTour::Map::AnimationPalette *>::Clear()
template void DynamicVectorClass<WorldDominationTour::Map::AnimationPalette *>::Clear();
// gamemd 0x76A250 VectorClass<WorldDominationTour::Map::AnimationPalette *>::FindItemIndex(WorldDominationTour::Map::AnimationPalette * const &) const
template int VectorClass<WorldDominationTour::Map::AnimationPalette *>::FindItemIndex(WorldDominationTour::Map::AnimationPalette * const &) const;
// gamemd 0x76A360 DynamicVectorClass<WorldDominationTour::Map::AnimationPalette *>::FindItemIndex(WorldDominationTour::Map::AnimationPalette * const &) const
template int DynamicVectorClass<WorldDominationTour::Map::AnimationPalette *>::FindItemIndex(WorldDominationTour::Map::AnimationPalette * const &) const;
// gamemd 0x76A290 VectorClass<WorldDominationTour::Map::AnimationPalette *>::GetItemIndex(WorldDominationTour::Map::AnimationPalette * const *) const
// gamemd 0x769D00 VectorClass<WorldDominationTour::Map::AnimationPalette *>::GetItemIndex(WorldDominationTour::Map::AnimationPalette * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<WorldDominationTour::Map::AnimationPalette *>::GetItemIndex(WorldDominationTour::Map::AnimationPalette * const *) const;
// gamemd 0x769D20 VectorClass<WorldDominationTour::Map::AnimationPalette *>::GetItem(int) const
template WorldDominationTour::Map::AnimationPalette * VectorClass<WorldDominationTour::Map::AnimationPalette *>::GetItem(int) const;

// WorldDominationTour::Centroid (12 bytes; a VectorClass only).
// gamemd 0x76A770 VectorClass<WorldDominationTour::Centroid>::~VectorClass() (deleting)
template VectorClass<WorldDominationTour::Centroid>::~VectorClass();
// gamemd 0x76A390 VectorClass<WorldDominationTour::Centroid>::operator==(VectorClass<WorldDominationTour::Centroid> const &) const
template bool VectorClass<WorldDominationTour::Centroid>::operator==(VectorClass<WorldDominationTour::Centroid> const &) const;
// gamemd 0x76A4F0 VectorClass<WorldDominationTour::Centroid>::Clear()
template void VectorClass<WorldDominationTour::Centroid>::Clear();
// gamemd 0x76A520 VectorClass<WorldDominationTour::Centroid>::FindItemIndex(WorldDominationTour::Centroid const &) const
template int VectorClass<WorldDominationTour::Centroid>::FindItemIndex(WorldDominationTour::Centroid const &) const;
// gamemd 0x76A570 VectorClass<WorldDominationTour::Centroid>::GetItemIndex(WorldDominationTour::Centroid const *) const
template int VectorClass<WorldDominationTour::Centroid>::GetItemIndex(WorldDominationTour::Centroid const *) const;
// gamemd 0x769D30 VectorClass<WorldDominationTour::Centroid>::GetItem(int) const
template WorldDominationTour::Centroid VectorClass<WorldDominationTour::Centroid>::GetItem(int) const;

// gamemd 0x76A3F0 VectorClass<WorldDominationTour::Centroid>::SetCapacity(int, WorldDominationTour::Centroid *)
template<>
bool VectorClass<WorldDominationTour::Centroid>::SetCapacity(int capacity, WorldDominationTour::Centroid * items)
{
	if (capacity == 0) {
		Clear(); // through the vtable (slot 3)
		return true;
	}
	return Set_Constructed_Capacity(*this, capacity, items);
}

// Wave 22u: out-of-line template bodies of 0x600000-0x6DFFFF over element
// types of other ranges, each the template body again (compared by hand
// with the converted instantiation named).
#include "core/basicstructures.h"
#include "runtime/indexclass.h"

class HouseClass;
class ObjectClass;

// The index the event code's group missions sort their members by
// distance with (EventClass::Group_MegaMissions holds Add_Index in line
// and calls this growth); 0x52B570's body.
// gamemd 0x6525A0 IndexClass<ObjectClass *>::Increase_Table_Size(int)
template bool IndexClass<ObjectClass *>::Increase_Table_Size(int);
// gamemd 0x652630 IndexClass<ObjectClass *>::Compare(void const *, void const *) (?)
// (EventClass::Group_MegaMissions' qsort comparator, the ids as Compare
// has them: 0 equal, -1 below, 1 above.)
template int IndexClass<ObjectClass *>::Compare(void const *, void const *);
// The copy ScenarioClass::StartingCells answers its list through
// (DynamicVectorClass's assignment, this body in line); 0x478720's body.
// gamemd 0x68C2B0 VectorClass<CellStruct>::operator=(VectorClass<CellStruct> const &)
template VectorClass<CellStruct> & VectorClass<CellStruct>::operator=(VectorClass<CellStruct> const &);
// SessionClass::Ally_Tournament_Squads' house list (its DynamicVectorClass
// constructor in line, vtable 0x7E9F04); 0x5138F0's body.
// gamemd 0x69D870 VectorClass<HouseClass *>::VectorClass(int, HouseClass * *)
template VectorClass<HouseClass *>::VectorClass(int, HouseClass * *);
// The program's start-up list of words (System::WinMain); 0x477EC0's body
// (the vtable's SetCapacity, slot 2, to grow).
// gamemd 0x6C6400 DynamicVectorClass<unsigned long>::AddItem(unsigned long const &)
template bool DynamicVectorClass<unsigned long>::AddItem(unsigned long const &);

// gamemd 0x769480 WorldDominationTour::Centroid::Centroid() (?)
WorldDominationTour::Centroid::Centroid()
{
	// The three words zeroed (the member defaults); `this` answered.
}

// gamemd 0x769490 WorldDominationTour::Centroid::Add(Point2D const &) (?)
WorldDominationTour::Centroid & WorldDominationTour::Centroid::Add(Point2D const & point)
{
	unknown_00 += point.X;
	unknown_04 += point.Y;
	++unknown_08;
	return *this;
}

// gamemd 0x7694C0 WorldDominationTour::Centroid::Center() const (?)
Point2D WorldDominationTour::Centroid::Center() const
{
	if (unknown_08 < 1) {
		return Point2D(0, 0);
	}
	return Point2D(unknown_00 / unknown_08, unknown_04 / unknown_08); // idiv, toward zero
}
