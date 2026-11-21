// Wave 19b (upper range): the vector functions of runtime/uppervectors.cpp.
// The DiskID and AnimationPalette pointer ones are the template bodies
// again (tools/vectors.py matched each with a converted instantiation,
// ledger/vectors.tsv) and get the shared checks of w9v_vectors.h; the
// TypeList<DiskID> vtable's bodies are DynamicVectorClass's, checked
// through DynamicVectorClass<DiskID>. The UndoInfoStruct and Centroid ones
// (12 bytes) get the storage checks and, for the bodies that look at the
// items, checks by hand from their pseudocode and disassembly: three words
// compared in order, an item copied whole, and the three SetCapacity
// specializations zeroing every element of the new block (a caller's one
// too) before the kept items are copied over it.
// VERIFIES 0x69D460 (VectorClass<DiskID>::~VectorClass(), deleting)
// VERIFIES 0x69C6C0 (TypeList<DiskID>::~TypeList(), deleting)
// VERIFIES 0x69C710 (VectorClass<DiskID>::operator==(VectorClass<DiskID> const &) const)
// VERIFIES 0x69C750 (VectorClass<DiskID>::SetCapacity(int, DiskID *))
// VERIFIES 0x69C890 (DynamicVectorClass<DiskID>::SetCapacity(int, DiskID *))
// VERIFIES 0x69C800 (VectorClass<DiskID>::Clear())
// VERIFIES 0x69C4A0 (DynamicVectorClass<DiskID>::Clear())
// VERIFIES 0x69C830 (VectorClass<DiskID>::FindItemIndex(DiskID const &) const)
// VERIFIES 0x69C940 (DynamicVectorClass<DiskID>::FindItemIndex(DiskID const &) const)
// VERIFIES 0x69C870 (VectorClass<DiskID>::GetItemIndex(DiskID const *) const)
// VERIFIES 0x69C4D0 (VectorClass<DiskID>::GetItemIndex(DiskID const *) const, the TypeList vtable copy)
// VERIFIES 0x69C4F0 (VectorClass<DiskID>::GetItem(int) const)
// VERIFIES 0x6B47A0 (VectorClass<UndoInfoStruct>::~VectorClass(), deleting)
// VERIFIES 0x6B47F0 (DynamicVectorClass<UndoInfoStruct>::~DynamicVectorClass(), deleting)
// VERIFIES 0x6B4440 (VectorClass<UndoInfoStruct>::operator==(VectorClass<UndoInfoStruct> const &) const)
// VERIFIES 0x6B44A0 (VectorClass<UndoInfoStruct>::SetCapacity(int, UndoInfoStruct *))
// VERIFIES 0x6B4650 (DynamicVectorClass<UndoInfoStruct>::SetCapacity(int, UndoInfoStruct *))
// VERIFIES 0x6B45A0 (VectorClass<UndoInfoStruct>::Clear())
// VERIFIES 0x6B43B0 (DynamicVectorClass<UndoInfoStruct>::Clear())
// VERIFIES 0x6B45D0 (VectorClass<UndoInfoStruct>::FindItemIndex(UndoInfoStruct const &) const)
// VERIFIES 0x6B4760 (DynamicVectorClass<UndoInfoStruct>::FindItemIndex(UndoInfoStruct const &) const)
// VERIFIES 0x6B4620 (VectorClass<UndoInfoStruct>::GetItemIndex(UndoInfoStruct const *) const)
// VERIFIES 0x6B43E0 (VectorClass<UndoInfoStruct>::GetItemIndex(UndoInfoStruct const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x6B4410 (VectorClass<UndoInfoStruct>::GetItem(int) const)
// VERIFIES 0x76A6D0 (VectorClass<WorldDominationTour::Map::AnimationPalette *>::~VectorClass(), deleting)
// VERIFIES 0x76A720 (DynamicVectorClass<WorldDominationTour::Map::AnimationPalette *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x76A130 (VectorClass<WorldDominationTour::Map::AnimationPalette *>::operator==)
// VERIFIES 0x76A170 (VectorClass<WorldDominationTour::Map::AnimationPalette *>::SetCapacity)
// VERIFIES 0x76A2B0 (DynamicVectorClass<WorldDominationTour::Map::AnimationPalette *>::SetCapacity)
// VERIFIES 0x76A220 (VectorClass<WorldDominationTour::Map::AnimationPalette *>::Clear())
// VERIFIES 0x769CD0 (DynamicVectorClass<WorldDominationTour::Map::AnimationPalette *>::Clear())
// VERIFIES 0x76A250 (VectorClass<WorldDominationTour::Map::AnimationPalette *>::FindItemIndex)
// VERIFIES 0x76A360 (DynamicVectorClass<WorldDominationTour::Map::AnimationPalette *>::FindItemIndex)
// VERIFIES 0x76A290 (VectorClass<WorldDominationTour::Map::AnimationPalette *>::GetItemIndex)
// VERIFIES 0x769D00 (VectorClass<WorldDominationTour::Map::AnimationPalette *>::GetItemIndex, the DynamicVectorClass vtable copy)
// VERIFIES 0x769D20 (VectorClass<WorldDominationTour::Map::AnimationPalette *>::GetItem(int) const)
// VERIFIES 0x76A770 (VectorClass<WorldDominationTour::Centroid>::~VectorClass(), deleting)
// VERIFIES 0x76A390 (VectorClass<WorldDominationTour::Centroid>::operator==)
// VERIFIES 0x76A3F0 (VectorClass<WorldDominationTour::Centroid>::SetCapacity(int, WorldDominationTour::Centroid *))
// VERIFIES 0x76A4F0 (VectorClass<WorldDominationTour::Centroid>::Clear())
// VERIFIES 0x76A520 (VectorClass<WorldDominationTour::Centroid>::FindItemIndex)
// VERIFIES 0x76A570 (VectorClass<WorldDominationTour::Centroid>::GetItemIndex)
// VERIFIES 0x769D30 (VectorClass<WorldDominationTour::Centroid>::GetItem(int) const)
#include "w9v_vectors.h"

#include "runtime/uppervectors.h"

#include <string>

using w9v::Check;
using WorldDominationTour::Centroid;

namespace {

template<class T>
T Words(int a, int b, int c)
{
	T item;
	item.unknown_00 = a;
	item.unknown_04 = b;
	item.unknown_08 = c;
	return item;
}

template<class T>
bool Is(T const & item, int a, int b, int c)
{
	return item.unknown_00 == a && item.unknown_04 == b && item.unknown_08 == c;
}

// VectorClass<T> of a 12-byte item: slots 1, 2, 4 and 6 (0, 3 and 5 are
// TestVectorStorage's).
template<class T>
void TestTwelve(char const * type)
{
	std::string const what = std::string("VectorClass<") + type + ">: ";

	// The constructor zeroes the three words.
	T const fresh;
	Check(what + "a new item is zero", Is(fresh, 0, 0, 0));

	// Slot 2: an owned block, every element zeroed.
	VectorClass<T> vector;
	Check(what + "SetCapacity(3) owns three zeroed items", vector.SetCapacity(3) && vector.Items != nullptr
		&& vector.Capacity == 3 && vector.IsAllocated && vector.IsInitialized && Is(vector.Items[0], 0, 0, 0)
		&& Is(vector.Items[2], 0, 0, 0));
	vector.Items[0] = Words<T>(1, 2, 3);
	vector.Items[1] = Words<T>(4, 5, 6);
	vector.Items[2] = Words<T>(7, 8, 9);
	// Growing: the three kept, the new ones zeroed (the block is zeroed
	// before the items are copied over it).
	Check(what + "SetCapacity(5) keeps three, zeroes two", vector.SetCapacity(5) && vector.Capacity == 5
		&& Is(vector.Items[0], 1, 2, 3) && Is(vector.Items[2], 7, 8, 9) && Is(vector.Items[3], 0, 0, 0)
		&& Is(vector.Items[4], 0, 0, 0));
	// A caller's block: zeroed too, then the two that fit copied in; not
	// owned.
	T block[4] = {Words<T>(-1, -1, -1), Words<T>(-1, -1, -1), Words<T>(-1, -1, -1), Words<T>(-1, -1, -1)};
	Check(what + "SetCapacity(4, block): two copied over the zeroed block", vector.SetCapacity(4, block)
		&& vector.Items == block && vector.Capacity == 4 && !vector.IsAllocated && Is(block[0], 1, 2, 3)
		&& Is(block[1], 4, 5, 6) && Is(block[2], 7, 8, 9) && Is(block[3], 0, 0, 0));
	T small[2] = {Words<T>(-1, -1, -1), Words<T>(-1, -1, -1)};
	Check(what + "SetCapacity(2, block): shrinking keeps the first two", vector.SetCapacity(2, small)
		&& Is(small[0], 1, 2, 3) && Is(small[1], 4, 5, 6) && Is(block[0], 1, 2, 3));
	vector.SetCapacity(3);
	vector.Items[2] = Words<T>(7, 8, 9);

	// Slot 6: the item copied whole.
	T const got = vector.GetItem(1);
	Check(what + "GetItem", Is(got, 4, 5, 6) && Is(vector.GetItem(2), 7, 8, 9));

	// Slot 4: three words compared, among all Capacity; 0 when not
	// initialized.
	Check(what + "FindItemIndex", vector.FindItemIndex(Words<T>(4, 5, 6)) == 1
		&& vector.FindItemIndex(Words<T>(7, 8, 9)) == 2 && vector.FindItemIndex(Words<T>(1, 2, 3)) == 0);
	Check(what + "FindItemIndex: each word counts", vector.FindItemIndex(Words<T>(4, 5, 0)) == -1
		&& vector.FindItemIndex(Words<T>(0, 5, 6)) == -1 && vector.FindItemIndex(Words<T>(4, 0, 6)) == -1);
	vector.IsInitialized = false;
	Check(what + "FindItemIndex of an uninitialized vector", vector.FindItemIndex(Words<T>(4, 5, 6)) == 0);
	vector.IsInitialized = true;

	// Slot 1: equal capacities, every word of every item equal.
	VectorClass<T> other;
	other.SetCapacity(3);
	for (int i = 0; i < 3; ++i) {
		other.Items[i] = vector.Items[i];
	}
	Check(what + "operator== of equal vectors", vector == other && other == vector);
	other.Items[2].unknown_08 = 10;
	Check(what + "operator== with the last word different", !(vector == other));
	other.Items[2] = vector.Items[2];
	other.Items[0].unknown_04 = 0;
	Check(what + "operator== with a middle word different", !(vector == other));
	other.Items[0] = vector.Items[0];
	other.SetCapacity(4);
	Check(what + "operator== with different capacities", !(vector == other));

	// Slot 2 with 0: Clear through the vtable.
	Check(what + "SetCapacity(0) clears", vector.SetCapacity(0) && vector.Items == nullptr && vector.Capacity == 0
		&& !vector.IsAllocated);
}

// DynamicVectorClass<UndoInfoStruct>: slots 2 and 4.
void TestUndoList()
{
	std::string const what = "DynamicVectorClass<UndoInfoStruct>: ";
	DynamicVectorClass<UndoInfoStruct> list;
	list.AddItem(Words<UndoInfoStruct>(1, 2, 3));
	list.AddItem(Words<UndoInfoStruct>(1, 2, 4));
	list.AddItem(Words<UndoInfoStruct>(5, 6, 7));
	list.AddItem(Words<UndoInfoStruct>(1, 2, 4));
	Check(what + "AddItem grew by ten zeroed items", list.Capacity == 10 && list.Count == 4
		&& Is(list.Items[4], 0, 0, 0) && Is(list.Items[9], 0, 0, 0));

	// Slot 4: the first equal item among the first Count; no initialized
	// check.
	Check(what + "FindItemIndex", list.FindItemIndex(Words<UndoInfoStruct>(1, 2, 4)) == 1
		&& list.FindItemIndex(Words<UndoInfoStruct>(5, 6, 7)) == 2);
	Check(what + "FindItemIndex: each word counts", list.FindItemIndex(Words<UndoInfoStruct>(5, 6, 0)) == -1
		&& list.FindItemIndex(Words<UndoInfoStruct>(1, 0, 3)) == -1);
	list.Items[6] = Words<UndoInfoStruct>(8, 8, 8);
	Check(what + "FindItemIndex: past Count", list.FindItemIndex(Words<UndoInfoStruct>(8, 8, 8)) == -1);
	list.IsInitialized = false;
	Check(what + "FindItemIndex ignores IsInitialized", list.FindItemIndex(Words<UndoInfoStruct>(5, 6, 7)) == 2);
	list.IsInitialized = true;

	// Slot 2: the count cut to a smaller capacity; a caller's block zeroed
	// first.
	UndoInfoStruct block[3] = {Words<UndoInfoStruct>(-1, -1, -1), Words<UndoInfoStruct>(-1, -1, -1),
		Words<UndoInfoStruct>(-1, -1, -1)};
	Check(what + "SetCapacity(3, block) cuts the count", list.SetCapacity(3, block) && list.Items == block
		&& list.Capacity == 3 && list.Count == 3 && !list.IsAllocated && Is(block[0], 1, 2, 3)
		&& Is(block[2], 5, 6, 7));
	UndoInfoStruct wide[5] = {Words<UndoInfoStruct>(-1, -1, -1), Words<UndoInfoStruct>(-1, -1, -1),
		Words<UndoInfoStruct>(-1, -1, -1), Words<UndoInfoStruct>(-1, -1, -1), Words<UndoInfoStruct>(-1, -1, -1)};
	Check(what + "SetCapacity(5, block) keeps the count, zeroes the rest", list.SetCapacity(5, wide)
		&& list.Count == 3 && Is(wide[2], 5, 6, 7) && Is(wide[3], 0, 0, 0) && Is(wide[4], 0, 0, 0));
	list.Count = 2;
	Check(what + "SetCapacity(0) clears, no count", list.SetCapacity(0) && list.Count == 0 && list.Capacity == 0
		&& list.Items == wide);

	// Slots 1 and 6 through the derived vtable (shared with VectorClass's).
	DynamicVectorClass<UndoInfoStruct> one;
	one.AddItem(Words<UndoInfoStruct>(3, 2, 1));
	VectorClass<UndoInfoStruct> const & base = one;
	Check(what + "GetItem through the base", Is(base.GetItem(0), 3, 2, 1));
	DynamicVectorClass<UndoInfoStruct> twin;
	twin.AddItem(Words<UndoInfoStruct>(3, 2, 1));
	Check(what + "operator== looks at all Capacity items", base == twin);
	twin.Items[9].unknown_00 = 1;
	Check(what + "operator== past Count", !(base == twin));
}

} // namespace

int main()
{
	w9v::TestVector<DiskID>("DiskID");
	w9v::TestDynamic<DiskID>("DiskID");
	w9v::TestVector<WorldDominationTour::Map::AnimationPalette *>("WorldDominationTour::Map::AnimationPalette *");
	w9v::TestDynamic<WorldDominationTour::Map::AnimationPalette *>("WorldDominationTour::Map::AnimationPalette *");
	w9v::TestVectorStorage<UndoInfoStruct>("UndoInfoStruct");
	w9v::TestDynamicStorage<UndoInfoStruct>("UndoInfoStruct");
	TestTwelve<UndoInfoStruct>("UndoInfoStruct");
	TestUndoList();
	w9v::TestVectorStorage<Centroid>("WorldDominationTour::Centroid");
	TestTwelve<Centroid>("WorldDominationTour::Centroid");
	return w9v::Finish();
}
