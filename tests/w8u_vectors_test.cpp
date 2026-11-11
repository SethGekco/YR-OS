// VERIFIES 0x7239F0 (VectorClass<TiberiumClass *>::~VectorClass(), deleting)
// VERIFIES 0x723A40 (DynamicVectorClass<TiberiumClass *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x723790 (VectorClass<TiberiumClass *>::operator==(VectorClass<TiberiumClass *> const &) const)
// VERIFIES 0x7237D0 (VectorClass<TiberiumClass *>::SetCapacity(int, TiberiumClass * *))
// VERIFIES 0x723910 (DynamicVectorClass<TiberiumClass *>::SetCapacity(int, TiberiumClass * *))
// VERIFIES 0x723880 (VectorClass<TiberiumClass *>::Clear())
// VERIFIES 0x723730 (DynamicVectorClass<TiberiumClass *>::Clear())
// VERIFIES 0x7238B0 (VectorClass<TiberiumClass *>::FindItemIndex(TiberiumClass * const &) const)
// VERIFIES 0x7239C0 (DynamicVectorClass<TiberiumClass *>::FindItemIndex(TiberiumClass * const &) const)
// VERIFIES 0x7238F0 (VectorClass<TiberiumClass *>::GetItemIndex(TiberiumClass * const *) const)
// VERIFIES 0x723760 (VectorClass<TiberiumClass *>::GetItemIndex(TiberiumClass * const *) const, the DynamicVectorClass vtable's copy)
// VERIFIES 0x723780 (VectorClass<TiberiumClass *>::GetItem(int) const)
// VERIFIES 0x71FE60 (VectorClass<TEventClass *>::~VectorClass(), deleting)
// VERIFIES 0x71FEB0 (DynamicVectorClass<TEventClass *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x71FC00 (VectorClass<TEventClass *>::operator==(VectorClass<TEventClass *> const &) const)
// VERIFIES 0x71FC40 (VectorClass<TEventClass *>::SetCapacity(int, TEventClass * *))
// VERIFIES 0x71FD80 (DynamicVectorClass<TEventClass *>::SetCapacity(int, TEventClass * *))
// VERIFIES 0x71FCF0 (VectorClass<TEventClass *>::Clear())
// VERIFIES 0x71FBA0 (DynamicVectorClass<TEventClass *>::Clear())
// VERIFIES 0x71FD20 (VectorClass<TEventClass *>::FindItemIndex(TEventClass * const &) const)
// VERIFIES 0x71FE30 (DynamicVectorClass<TEventClass *>::FindItemIndex(TEventClass * const &) const)
// VERIFIES 0x71FD60 (VectorClass<TEventClass *>::GetItemIndex(TEventClass * const *) const)
// VERIFIES 0x71FBD0 (VectorClass<TEventClass *>::GetItemIndex(TEventClass * const *) const, the DynamicVectorClass vtable's copy)
// VERIFIES 0x71FBF0 (VectorClass<TEventClass *>::GetItem(int) const)
// VERIFIES 0x6E67A0 (VectorClass<TagTypeClass *>::~VectorClass(), deleting)
// VERIFIES 0x6E67F0 (DynamicVectorClass<TagTypeClass *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x6E6540 (VectorClass<TagTypeClass *>::operator==(VectorClass<TagTypeClass *> const &) const)
// VERIFIES 0x6E6580 (VectorClass<TagTypeClass *>::SetCapacity(int, TagTypeClass * *))
// VERIFIES 0x6E66C0 (DynamicVectorClass<TagTypeClass *>::SetCapacity(int, TagTypeClass * *))
// VERIFIES 0x6E6630 (VectorClass<TagTypeClass *>::Clear())
// VERIFIES 0x6E64E0 (DynamicVectorClass<TagTypeClass *>::Clear())
// VERIFIES 0x6E6660 (VectorClass<TagTypeClass *>::FindItemIndex(TagTypeClass * const &) const)
// VERIFIES 0x6E6770 (DynamicVectorClass<TagTypeClass *>::FindItemIndex(TagTypeClass * const &) const)
// VERIFIES 0x6E66A0 (VectorClass<TagTypeClass *>::GetItemIndex(TagTypeClass * const *) const)
// VERIFIES 0x6E6510 (VectorClass<TagTypeClass *>::GetItemIndex(TagTypeClass * const *) const, the DynamicVectorClass vtable's copy)
// VERIFIES 0x6E6530 (VectorClass<TagTypeClass *>::GetItem(int) const)
// VERIFIES 0x71B500 (VectorClass<TemporalClass *>::~VectorClass(), deleting)
// VERIFIES 0x71B550 (DynamicVectorClass<TemporalClass *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x71B2A0 (VectorClass<TemporalClass *>::operator==(VectorClass<TemporalClass *> const &) const)
// VERIFIES 0x71B2E0 (VectorClass<TemporalClass *>::SetCapacity(int, TemporalClass * *))
// VERIFIES 0x71B420 (DynamicVectorClass<TemporalClass *>::SetCapacity(int, TemporalClass * *))
// VERIFIES 0x71B390 (VectorClass<TemporalClass *>::Clear())
// VERIFIES 0x71B240 (DynamicVectorClass<TemporalClass *>::Clear())
// VERIFIES 0x71B3C0 (VectorClass<TemporalClass *>::FindItemIndex(TemporalClass * const &) const)
// VERIFIES 0x71B4D0 (DynamicVectorClass<TemporalClass *>::FindItemIndex(TemporalClass * const &) const)
// VERIFIES 0x71B400 (VectorClass<TemporalClass *>::GetItemIndex(TemporalClass * const *) const)
// VERIFIES 0x71B270 (VectorClass<TemporalClass *>::GetItemIndex(TemporalClass * const *) const, the DynamicVectorClass vtable's copy)
// VERIFIES 0x71B290 (VectorClass<TemporalClass *>::GetItem(int) const)
// The vector functions the executable holds for four pointer element types
// of this range: every one is the template body of runtime/vectorclass.h,
// which was compared mechanically (normalized pseudocode) with the
// instantiation the template was converted from. The checks below pin the
// template's behavior for each element type; expected values are worked
// out by hand from the template bodies. The pointer elements are made-up
// addresses that are never followed. The executable's own operator new and
// delete are replaced here to count the blocks alive, which is how the
// deleting destructors are watched.
#include "runtime/vectorclass.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <string>

class TEventClass;
class TagTypeClass;
class TemporalClass;
class TiberiumClass;

namespace
{
int blocksAlive = 0;
}

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		std::abort();
	}
	++blocksAlive;
	return block;
}

void * operator new(std::size_t size, std::nothrow_t const &) noexcept
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block != nullptr) {
		++blocksAlive;
	}
	return block;
}

void operator delete(void * block) noexcept
{
	if (block != nullptr) {
		--blocksAlive;
		std::free(block);
	}
}

void operator delete(void * block, std::size_t) noexcept
{
	operator delete(block);
}

namespace
{

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what.c_str());
		++failures;
	}
}

// The n-th stand-in element: an address nothing lives at.
template<class T>
T Item(int n)
{
	return reinterpret_cast<T>(static_cast<std::uintptr_t>(0x1000 + n * 0x10));
}

// VectorClass<T>: slots 0 to 6.
template<class T>
void TestVector(char const * type)
{
	std::string const what = std::string("VectorClass<") + type + ">: ";

	// Slot 2, SetCapacity.
	VectorClass<T> vector;
	Check(what + "SetCapacity(4) owns four items", vector.SetCapacity(4) && vector.Items != nullptr
		&& vector.Capacity == 4 && vector.IsAllocated && vector.IsInitialized);
	for (int i = 0; i < 4; ++i) {
		vector.Items[i] = Item<T>(i);
	}
	Check(what + "SetCapacity(6) keeps the four items", vector.SetCapacity(6) && vector.Capacity == 6
		&& vector.Items[0] == Item<T>(0) && vector.Items[3] == Item<T>(3));
	vector.Items[4] = Item<T>(1);
	vector.Items[5] = Item<T>(5);

	// Slot 4, FindItemIndex: the first equal item among all Capacity.
	Check(what + "FindItemIndex answers the first equal item", vector.FindItemIndex(Item<T>(1)) == 1
		&& vector.FindItemIndex(Item<T>(5)) == 5 && vector.FindItemIndex(Item<T>(0)) == 0);
	Check(what + "FindItemIndex answers -1 for a stranger", vector.FindItemIndex(Item<T>(9)) == -1);
	// Quirk: 0 for a vector that is not initialized.
	vector.IsInitialized = false;
	Check(what + "FindItemIndex of an uninitialized vector", vector.FindItemIndex(Item<T>(9)) == 0);

	// Slot 5, GetItemIndex: the distance from the first item; 0 when not
	// initialized.
	Check(what + "GetItemIndex of an uninitialized vector", vector.GetItemIndex(&vector.Items[3]) == 0);
	vector.IsInitialized = true;
	Check(what + "GetItemIndex", vector.GetItemIndex(&vector.Items[3]) == 3 && vector.GetItemIndex(&vector.Items[0]) == 0);

	// Slot 6, GetItem: unchecked.
	Check(what + "GetItem", vector.GetItem(2) == Item<T>(2) && vector.GetItem(5) == Item<T>(5));

	// Slot 1, operator==: equal capacities and every item equal.
	VectorClass<T> other;
	other.SetCapacity(6);
	for (int i = 0; i < 6; ++i) {
		other.Items[i] = vector.Items[i];
	}
	Check(what + "operator== of equal vectors", vector == other && other == vector);
	other.Items[5] = Item<T>(7);
	Check(what + "operator== with one item different", !(vector == other));
	other.Items[5] = vector.Items[5];
	other.SetCapacity(5);
	Check(what + "operator== with different capacities", !(vector == other) && !(other == vector));
	VectorClass<T> none;
	VectorClass<T> nothing;
	Check(what + "operator== of two empty vectors", none == nothing);

	// A caller's block: the items that fit are copied into it and it is
	// not owned.
	T block[2] = {Item<T>(8), Item<T>(9)};
	Check(what + "SetCapacity(2, block) uses the block", vector.SetCapacity(2, block) && vector.Items == block
		&& vector.Capacity == 2 && !vector.IsAllocated && block[0] == Item<T>(0) && block[1] == Item<T>(1));

	// Slot 3, Clear. Quirk: a caller's block stays in Items.
	vector.Clear();
	Check(what + "Clear keeps pointing at a caller's block", vector.Items == block && vector.Capacity == 0
		&& !vector.IsAllocated);
	Check(what + "SetCapacity(3) after Clear owns three items", vector.SetCapacity(3) && vector.Items != block
		&& vector.Capacity == 3 && vector.IsAllocated);
	vector.Clear();
	Check(what + "Clear frees owned storage", vector.Items == nullptr && vector.Capacity == 0 && !vector.IsAllocated);
	Check(what + "SetCapacity(0) of an empty vector", vector.SetCapacity(0) && vector.Items == nullptr);

	// Slot 0, the deleting destructor: the owned items and the object go.
	int const before = blocksAlive;
	VectorClass<T> * const heap = new VectorClass<T>(5);
	Check(what + "a heap vector with a block of its own", blocksAlive == before + 2);
	delete heap;
	Check(what + "the deleting destructor frees both", blocksAlive == before);
	// A caller's block is not freed.
	VectorClass<T> * const lent = new VectorClass<T>(2, block);
	Check(what + "a heap vector on a caller's block", blocksAlive == before + 1);
	delete lent;
	Check(what + "the deleting destructor leaves the caller's block", blocksAlive == before
		&& block[0] == Item<T>(0));
}

// DynamicVectorClass<T>: slots 0, 2, 3 and 4, and VectorClass's slots 1, 5
// and 6 through the derived class's vtable.
template<class T>
void TestDynamic(char const * type)
{
	std::string const what = std::string("DynamicVectorClass<") + type + ">: ";

	DynamicVectorClass<T> list;
	Check(what + "SetCapacity(4) owns four items and counts none", list.SetCapacity(4) && list.Items != nullptr
		&& list.Capacity == 4 && list.IsAllocated && list.IsInitialized && list.Count == 0);
	list.Items[0] = Item<T>(0);
	list.Items[1] = Item<T>(1);
	list.Items[2] = Item<T>(0);
	list.Items[3] = Item<T>(3);
	list.Count = 3;

	// Slot 4: the first equal item among the first Count.
	Check(what + "FindItemIndex answers the first equal item", list.FindItemIndex(Item<T>(0)) == 0
		&& list.FindItemIndex(Item<T>(1)) == 1);
	Check(what + "FindItemIndex looks at Count items only", list.FindItemIndex(Item<T>(3)) == -1);
	list.Count = 4;
	Check(what + "FindItemIndex reaches the last counted item", list.FindItemIndex(Item<T>(3)) == 3);
	// The initialized flag is not looked at here.
	list.IsInitialized = false;
	Check(what + "FindItemIndex of an uninitialized list", list.FindItemIndex(Item<T>(3)) == 3
		&& list.FindItemIndex(Item<T>(9)) == -1);
	list.IsInitialized = true;

	// Slots 1, 5 and 6 through a base reference.
	VectorClass<T> const & base = list;
	Check(what + "GetItemIndex", base.GetItemIndex(&list.Items[2]) == 2);
	Check(what + "GetItem", base.GetItem(3) == Item<T>(3));
	DynamicVectorClass<T> twin;
	twin.SetCapacity(4);
	for (int i = 0; i < 4; ++i) {
		twin.Items[i] = list.Items[i];
	}
	// The counts are not looked at.
	twin.Count = 1;
	Check(what + "operator== ignores the counts", base == twin);
	twin.Items[0] = Item<T>(6);
	Check(what + "operator== with one item different", !(base == twin));

	// Slot 2: growing keeps the count, shrinking cuts it.
	Check(what + "SetCapacity(8) keeps the items and the count", list.SetCapacity(8) && list.Capacity == 8
		&& list.Count == 4 && list.Items[0] == Item<T>(0) && list.Items[3] == Item<T>(3));
	T block[2] = {Item<T>(8), Item<T>(9)};
	Check(what + "SetCapacity(2, block) cuts the count", list.SetCapacity(2, block) && list.Items == block
		&& list.Capacity == 2 && list.Count == 2 && !list.IsAllocated && block[0] == Item<T>(0)
		&& block[1] == Item<T>(1));

	// Slot 3: no count, no capacity; a caller's block stays in Items.
	list.Clear();
	Check(what + "Clear keeps pointing at a caller's block", list.Items == block && list.Capacity == 0
		&& list.Count == 0 && !list.IsAllocated);
	Check(what + "SetCapacity(3) after Clear", list.SetCapacity(3) && list.IsAllocated);
	list.Count = 3;
	list.Clear();
	Check(what + "Clear frees owned storage", list.Items == nullptr && list.Capacity == 0 && list.Count == 0
		&& !list.IsAllocated && list.CapacityIncrement == 10);

	// Slot 0, the deleting destructor, through the base class.
	int const before = blocksAlive;
	DynamicVectorClass<T> * const heap = new DynamicVectorClass<T>;
	heap->SetCapacity(5);
	Check(what + "a heap list with a block of its own", blocksAlive == before + 2);
	VectorClass<T> * const asBase = heap;
	delete asBase;
	Check(what + "the deleting destructor frees both", blocksAlive == before);
}

} // namespace

int main()
{
	TestVector<TiberiumClass *>("TiberiumClass *");
	TestDynamic<TiberiumClass *>("TiberiumClass *");
	TestVector<TEventClass *>("TEventClass *");
	TestDynamic<TEventClass *>("TEventClass *");
	TestVector<TagTypeClass *>("TagTypeClass *");
	TestDynamic<TagTypeClass *>("TagTypeClass *");
	TestVector<TemporalClass *>("TemporalClass *");
	TestDynamic<TemporalClass *>("TemporalClass *");
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
