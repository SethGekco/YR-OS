#pragma once

// Shared by tests/w10v_vectors_<n>_test.cpp: the checks behind the vector
// instantiations claimed in wave 9. tools/vectors.py showed each of those
// functions to be, after normalizing addresses (and the element size where
// the template's body depends on it), the pseudocode of an instantiation
// the templates of runtime/vectorclass.h were converted from;
// ledger/vectors.tsv names the reference of each. The checks pin the
// template's behavior for the element type: construct, add, find, grow,
// clear, compare, and destroy through the base class. Expected values are
// worked out by hand from the template bodies. Pointer elements are made-up
// addresses that are never followed.
//
// The global operator new and delete are replaced here to count the blocks
// alive, which is how the deleting destructors are watched: include this
// header in one file of a test executable only.
#include "runtime/vectorclass.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <string>
#include <type_traits>

namespace w10v
{
inline int blocksAlive = 0;
inline int failures = 0;
}

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		std::abort();
	}
	++w10v::blocksAlive;
	return block;
}

void * operator new(std::size_t size, std::nothrow_t const &) noexcept
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block != nullptr) {
		++w10v::blocksAlive;
	}
	return block;
}

void operator delete(void * block) noexcept
{
	if (block != nullptr) {
		--w10v::blocksAlive;
		std::free(block);
	}
}

void operator delete(void * block, std::size_t) noexcept
{
	operator delete(block);
}

namespace w10v
{

inline void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what.c_str());
		++failures;
	}
}

inline int Finish()
{
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}

// The n-th stand-in element: an address nothing lives at, or the number
// n + 1.
template<class T>
T Item(int n)
{
	if constexpr (std::is_pointer_v<T>) {
		return reinterpret_cast<T>(static_cast<std::uintptr_t>(0x1000 + n * 0x10));
	} else {
		return static_cast<T>(n + 1);
	}
}

// VectorClass<T>, slots 0 to 6, for a pointer or a number.
template<class T>
void TestVector(char const * type)
{
	std::string const what = std::string("VectorClass<") + type + ">: ";

	// The constructor: a capacity is a block of the vector's own.
	VectorClass<T> made(3);
	Check(what + "a constructed capacity is a block of its own", made.Items != nullptr && made.Capacity == 3
		&& made.IsAllocated && made.IsInitialized);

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
	bool const both = blocksAlive == before + 2;
	delete heap;
	bool const freed = blocksAlive == before;
	Check(what + "a heap vector with a block of its own", both);
	Check(what + "the deleting destructor frees both", freed);
	// A caller's block is not freed.
	VectorClass<T> * const lent = new VectorClass<T>(2, block);
	bool const one = blocksAlive == before + 1;
	delete lent;
	bool const left = blocksAlive == before;
	Check(what + "a heap vector on a caller's block", one);
	Check(what + "the deleting destructor leaves the caller's block", left && block[0] == Item<T>(0));
}

// DynamicVectorClass<T> for a pointer or a number: slots 0, 2, 3 and 4,
// VectorClass's slots 1, 5 and 6 through the derived class's vtable, and
// AddItem's growth through slot 2.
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

	// AddItem: an empty list grows by CapacityIncrement (10) through slot 2,
	// and by ten more when those are used up; the items move along.
	DynamicVectorClass<T> grown;
	bool added = true;
	for (int i = 0; i < 11; ++i) {
		added = grown.AddItem(Item<T>(i)) && added;
	}
	Check(what + "eleven AddItem calls grow the list twice", added && grown.Count == 11 && grown.Capacity == 20
		&& grown.IsAllocated && grown.Items[0] == Item<T>(0) && grown.Items[10] == Item<T>(10));
	Check(what + "FindItemIndex finds an added item", grown.FindItemIndex(Item<T>(10)) == 10
		&& grown.FindItemIndex(Item<T>(11)) == -1);

	// Slot 0, the deleting destructor, through the base class.
	int const before = blocksAlive;
	DynamicVectorClass<T> * const heap = new DynamicVectorClass<T>;
	heap->SetCapacity(5);
	bool const both = blocksAlive == before + 2;
	VectorClass<T> * const asBase = heap;
	delete asBase;
	bool const freed = blocksAlive == before;
	Check(what + "a heap list with a block of its own", both);
	Check(what + "the deleting destructor frees both", freed);
}

// VectorClass<T> for any other element (a struct, a bool): the slots whose
// bodies do not look at an item, which are the ones the executable shares
// with the template for such a type: 0 (the deleting destructor), 3 (Clear)
// and 5 (GetItemIndex). The storage is never read, so the items need no
// values.
template<class T>
void TestVectorStorage(char const * type)
{
	std::string const what = std::string("VectorClass<") + type + ">: ";

	VectorClass<T> owned(3);
	Check(what + "three owned items to start with", owned.Items != nullptr && owned.Capacity == 3
		&& owned.IsAllocated && owned.IsInitialized);

	// Slot 5, GetItemIndex: the distance from the first item in items; 0
	// when not initialized.
	Check(what + "GetItemIndex", owned.GetItemIndex(&owned.Items[2]) == 2 && owned.GetItemIndex(&owned.Items[0]) == 0);
	owned.IsInitialized = false;
	Check(what + "GetItemIndex of an uninitialized vector", owned.GetItemIndex(&owned.Items[2]) == 0);
	owned.IsInitialized = true;

	// Slot 3, Clear: owned storage is freed; a caller's block stays in Items.
	owned.Clear();
	Check(what + "Clear frees owned storage", owned.Items == nullptr && owned.Capacity == 0 && !owned.IsAllocated);
	T block[2] = {};
	VectorClass<T> lent(2, block);
	Check(what + "GetItemIndex in a caller's block", lent.GetItemIndex(&block[1]) == 1);
	lent.Clear();
	Check(what + "Clear keeps pointing at a caller's block", lent.Items == block && lent.Capacity == 0
		&& !lent.IsAllocated);

	// Slot 0, the deleting destructor: the owned items and the object go; a
	// caller's block is not freed.
	int const before = blocksAlive;
	VectorClass<T> * const heap = new VectorClass<T>(5);
	bool const both = blocksAlive == before + 2;
	delete heap;
	bool const freed = blocksAlive == before;
	VectorClass<T> * const onBlock = new VectorClass<T>(2, block);
	bool const one = blocksAlive == before + 1;
	delete onBlock;
	bool const left = blocksAlive == before;
	Check(what + "a heap vector with a block of its own", both);
	Check(what + "the deleting destructor frees both", freed);
	Check(what + "a heap vector on a caller's block", one);
	Check(what + "the deleting destructor leaves the caller's block", left);
}

// DynamicVectorClass<T> for any other element: slots 0 and 3, and
// VectorClass's slot 5 through the derived class's vtable. A type that can
// be copied byte by byte is also added to the list, which grows through
// slot 2; any other is never copied into the raw storage.
template<class T>
void TestDynamicStorage(char const * type)
{
	std::string const what = std::string("DynamicVectorClass<") + type + ">: ";

	DynamicVectorClass<T> list;
	if constexpr (std::is_trivially_copyable_v<T>) {
		// AddItem: an empty list grows by CapacityIncrement (10), then by ten
		// more.
		bool added = true;
		for (int i = 0; i < 11; ++i) {
			added = list.AddItem(T{}) && added;
		}
		Check(what + "eleven AddItem calls grow the list twice", added && list.Count == 11 && list.Capacity == 20
			&& list.IsAllocated);
	} else {
		Check(what + "SetCapacity(20) owns twenty items", list.SetCapacity(20) && list.Capacity == 20
			&& list.IsAllocated && list.Count == 0);
		list.Count = 11;
	}

	// Slot 5 through a base reference.
	VectorClass<T> const & base = list;
	Check(what + "GetItemIndex", base.GetItemIndex(&list.Items[7]) == 7 && base.GetItemIndex(&list.Items[0]) == 0);

	// Slot 3: no count, no capacity; a caller's block stays in Items.
	list.Clear();
	Check(what + "Clear frees owned storage", list.Items == nullptr && list.Capacity == 0 && list.Count == 0
		&& !list.IsAllocated && list.CapacityIncrement == 10);
	T block[2] = {};
	DynamicVectorClass<T> lent;
	Check(what + "a caller's block to start with", lent.SetCapacity(2, block) && lent.Items == block
		&& !lent.IsAllocated);
	lent.Count = 2;
	lent.Clear();
	Check(what + "Clear keeps pointing at a caller's block", lent.Items == block && lent.Capacity == 0
		&& lent.Count == 0 && !lent.IsAllocated);

	// Slot 0, the deleting destructor, through the base class.
	int const before = blocksAlive;
	DynamicVectorClass<T> * const heap = new DynamicVectorClass<T>;
	heap->SetCapacity(5);
	bool const both = blocksAlive == before + 2;
	VectorClass<T> * const asBase = heap;
	delete asBase;
	bool const freed = blocksAlive == before;
	Check(what + "a heap list with a block of its own", both);
	Check(what + "the deleting destructor frees both", freed);
}

} // namespace w10v
