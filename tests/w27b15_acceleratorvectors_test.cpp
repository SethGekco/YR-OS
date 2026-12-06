// The vector members the executable has for AcceleratorTracker (8-byte
// elements: the accelerator table at +0x00, the window at +0x04), the
// vtables 0x7EECCC (DynamicVectorClass) and 0x7EECEC (VectorClass). Expected
// values by hand from the disassembly of each address:
// - SetCapacity (both) builds every element of the new storage as zeroes
//   (both words), a caller's buffer as well as a new block, before the old
//   items (min of the old and new capacity) are copied over; capacity 0
//   calls Clear through the vtable (slot 3, +0x0C) and answers true; a
//   failed allocation answers false with the initialized flag set again.
//   DynamicVectorClass's then cuts Count to the capacity, on the Clear path
//   too but not after a failure.
// - Clear frees an owned block and nulls Items (a caller's buffer stays
//   pointed at), drops the owned flag and the capacity; DynamicVectorClass's
//   zeroes Count first.
// - operator== compares the capacities, then both words of every one of
//   the `Capacity` items.
// - VectorClass's FindItemIndex answers 0 when not initialized, else the
//   first index among all `Capacity` items with both words equal, or -1;
//   DynamicVectorClass's looks at the first `Count` only and never at the
//   initialized flag.
// - GetItemIndex (both copies have the same bytes) answers 0 when not
//   initialized, else the byte distance from Items shifted right by 3.
// - The deleting destructors free an owned block, then (flag bit 0) the
//   vector itself.
// The program's operator new and delete are replaced to record the blocks
// freed and to fail an allocation on demand.
#include "ui/inputmanagerclass.h"

#include <cstdio>
#include <cstdlib>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool failNextNothrow = false;
bool recording = false;
void * freed[8] = {};
int freedCount = 0;

void * const A1 = reinterpret_cast<void *>(0x1100);
void * const A2 = reinterpret_cast<void *>(0x2200);
void * const A3 = reinterpret_cast<void *>(0x3300);
void * const W1 = reinterpret_cast<void *>(0x1110);
void * const W2 = reinterpret_cast<void *>(0x2210);
void * const W3 = reinterpret_cast<void *>(0x3310);
void * const Junk = reinterpret_cast<void *>(0x7777);

bool Is(AcceleratorTracker const & item, void * accelerator, void * window)
{
	return item.Accelerator == accelerator && item.Window == window;
}

void StartRecording()
{
	recording = true;
	freedCount = 0;
}

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		std::abort();
	}
	return block;
}

void * operator new(std::size_t size, std::nothrow_t const &) noexcept
{
	if (failNextNothrow) {
		failNextNothrow = false;
		return nullptr;
	}
	return std::malloc(size != 0 ? size : 1);
}

void operator delete(void * block) noexcept
{
	if (block != nullptr && recording && freedCount < 8) {
		freed[freedCount++] = block;
	}
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	operator delete(block);
}

namespace {

// VERIFIES 0x5D55A0
void TestDynamicSetCapacity()
{
	DynamicVectorClass<AcceleratorTracker> v;
	Check("dyn SetCapacity: new block", v.SetCapacity(3, nullptr) && v.Capacity == 3 && v.IsAllocated
		&& v.IsInitialized && v.Count == 0 && v.Items != nullptr);
	Check("dyn SetCapacity: new block zeroed", Is(v.Items[0], nullptr, nullptr) && Is(v.Items[1], nullptr, nullptr)
		&& Is(v.Items[2], nullptr, nullptr));
	v.Items[0] = AcceleratorTracker{A1, W1};
	v.Items[1] = AcceleratorTracker{A2, W2};
	v.Items[2] = AcceleratorTracker{A3, W3};
	v.Count = 3;
	AcceleratorTracker * const owned = v.Items;

	// A caller's buffer: zeroed over its whole length, then the three items.
	AcceleratorTracker buffer[5];
	for (AcceleratorTracker & item : buffer) {
		item = AcceleratorTracker{Junk, Junk};
	}
	StartRecording();
	Check("dyn SetCapacity: caller's buffer", v.SetCapacity(5, buffer) && v.Items == buffer && v.Capacity == 5
		&& !v.IsAllocated && v.Count == 3);
	recording = false;
	Check("dyn SetCapacity: the owned block freed", freedCount == 1 && freed[0] == owned);
	Check("dyn SetCapacity: items copied", Is(buffer[0], A1, W1) && Is(buffer[1], A2, W2) && Is(buffer[2], A3, W3));
	Check("dyn SetCapacity: the caller's buffer built as zeroes", Is(buffer[3], nullptr, nullptr)
		&& Is(buffer[4], nullptr, nullptr));

	// Smaller: two kept, Count cut to 2, the caller's buffer not freed.
	StartRecording();
	Check("dyn SetCapacity: smaller", v.SetCapacity(2, nullptr) && v.Items != buffer && v.Capacity == 2
		&& v.IsAllocated && v.Count == 2 && Is(v.Items[0], A1, W1) && Is(v.Items[1], A2, W2));
	recording = false;
	Check("dyn SetCapacity: a caller's buffer is not freed", freedCount == 0);

	// A failed allocation: false, nothing changed, the flag set again.
	v.IsInitialized = false;
	failNextNothrow = true;
	Check("dyn SetCapacity: no memory", !v.SetCapacity(4, nullptr) && v.IsInitialized && v.Capacity == 2
		&& v.Count == 2 && v.IsAllocated && Is(v.Items[1], A2, W2));

	// Zero: Clear through the vtable (Count 0), true; the flag untouched.
	v.IsInitialized = false;
	AcceleratorTracker * const last = v.Items;
	StartRecording();
	Check("dyn SetCapacity 0: cleared", v.SetCapacity(0, nullptr) && v.Items == nullptr && v.Capacity == 0
		&& !v.IsAllocated && v.Count == 0 && !v.IsInitialized);
	recording = false;
	Check("dyn SetCapacity 0: the block freed", freedCount == 1 && freed[0] == last);
}

// VERIFIES 0x5D5410
void TestVectorSetCapacity()
{
	// Called on a DynamicVectorClass: no Count cut, but Clear through the
	// vtable is DynamicVectorClass's.
	DynamicVectorClass<AcceleratorTracker> v;
	Check("vec SetCapacity: new block", v.VectorClass<AcceleratorTracker>::SetCapacity(4, nullptr) && v.Capacity == 4
		&& v.IsAllocated && v.IsInitialized && Is(v.Items[0], nullptr, nullptr) && Is(v.Items[3], nullptr, nullptr));
	v.Items[0] = AcceleratorTracker{A1, W1};
	v.Items[1] = AcceleratorTracker{A2, W2};
	v.Items[2] = AcceleratorTracker{A3, W3};
	v.Count = 3;
	AcceleratorTracker buffer[2] = {AcceleratorTracker{Junk, Junk}, AcceleratorTracker{Junk, Junk}};
	AcceleratorTracker * const owned = v.Items;
	StartRecording();
	Check("vec SetCapacity: caller's buffer, smaller", v.VectorClass<AcceleratorTracker>::SetCapacity(2, buffer)
		&& v.Items == buffer && v.Capacity == 2 && !v.IsAllocated && v.Count == 3);
	recording = false;
	Check("vec SetCapacity: two kept", Is(buffer[0], A1, W1) && Is(buffer[1], A2, W2));
	Check("vec SetCapacity: the owned block freed", freedCount == 1 && freed[0] == owned);

	AcceleratorTracker big[4] = {AcceleratorTracker{Junk, Junk}, AcceleratorTracker{Junk, Junk},
		AcceleratorTracker{Junk, Junk}, AcceleratorTracker{Junk, Junk}};
	Check("vec SetCapacity: larger caller's buffer", v.VectorClass<AcceleratorTracker>::SetCapacity(4, big)
		&& v.Items == big && Is(big[0], A1, W1) && Is(big[1], A2, W2) && Is(big[2], nullptr, nullptr)
		&& Is(big[3], nullptr, nullptr));
	Check("vec SetCapacity: the old caller's buffer kept", Is(buffer[0], A1, W1) && Is(buffer[1], A2, W2));

	v.IsInitialized = false;
	failNextNothrow = true;
	Check("vec SetCapacity: no memory", !v.VectorClass<AcceleratorTracker>::SetCapacity(8, nullptr)
		&& v.IsInitialized && v.Items == big && v.Capacity == 4 && !v.IsAllocated);

	Check("vec SetCapacity 0: DynamicVectorClass's Clear", v.VectorClass<AcceleratorTracker>::SetCapacity(0, nullptr)
		&& v.Count == 0 && v.Capacity == 0 && v.Items == big && !v.IsAllocated);

	// On a plain VectorClass: Clear is VectorClass's.
	VectorClass<AcceleratorTracker> plain;
	Check("vec SetCapacity: plain", plain.SetCapacity(2, nullptr) && plain.IsAllocated && plain.Capacity == 2
		&& Is(plain.Items[1], nullptr, nullptr));
	Check("vec SetCapacity 0: plain", plain.SetCapacity(0, nullptr) && plain.Items == nullptr && plain.Capacity == 0
		&& !plain.IsAllocated);
}

// VERIFIES 0x5D5500
// VERIFIES 0x5D50E0
void TestClears()
{
	DynamicVectorClass<AcceleratorTracker> v;
	v.AddItem(AcceleratorTracker{A1, W1});
	AcceleratorTracker * const owned = v.Items;
	StartRecording();
	v.VectorClass<AcceleratorTracker>::Clear();
	recording = false;
	Check("vec Clear: owned block freed, Count kept", freedCount == 1 && freed[0] == owned && v.Items == nullptr
		&& v.Capacity == 0 && !v.IsAllocated && v.Count == 1 && v.IsInitialized);

	AcceleratorTracker buffer[3] = {};
	v.SetCapacity(3, buffer);
	v.Count = 2;
	StartRecording();
	v.VectorClass<AcceleratorTracker>::Clear();
	recording = false;
	Check("vec Clear: a caller's buffer stays", freedCount == 0 && v.Items == buffer && v.Capacity == 0
		&& !v.IsAllocated && v.Count == 2);

	v.Count = 2;
	v.Capacity = 3;
	v.IsAllocated = false;
	v.Clear();
	Check("dyn Clear: a caller's buffer stays, Count 0", v.Items == buffer && v.Capacity == 0 && !v.IsAllocated
		&& v.Count == 0);

	v.AddItem(AcceleratorTracker{A2, W2});
	v.AddItem(AcceleratorTracker{A3, W3});
	AcceleratorTracker * const block = v.Items;
	Check("dyn Clear: grew a block", block != buffer && v.IsAllocated && v.Count == 2);
	StartRecording();
	v.Clear();
	recording = false;
	Check("dyn Clear: owned block freed", freedCount == 1 && freed[0] == block && v.Items == nullptr
		&& v.Capacity == 0 && !v.IsAllocated && v.Count == 0 && v.CapacityIncrement == 10);
}

// VERIFIES 0x5D53B0
void TestEquality()
{
	VectorClass<AcceleratorTracker> a;
	VectorClass<AcceleratorTracker> b;
	Check("== : both empty", a == b);
	a.SetCapacity(3, nullptr);
	b.SetCapacity(3, nullptr);
	a.Items[0] = AcceleratorTracker{A1, W1};
	b.Items[0] = AcceleratorTracker{A1, W1};
	a.Items[2] = AcceleratorTracker{A3, W3};
	b.Items[2] = AcceleratorTracker{A3, W3};
	Check("== : equal over the capacity", a == b && b == a);
	b.Items[2].Window = W2;
	Check("== : the window differs", !(a == b));
	b.Items[2].Window = W3;
	b.Items[2].Accelerator = A2;
	Check("== : the table differs", !(a == b));
	b.Items[2].Accelerator = A3;
	b.SetCapacity(2, nullptr);
	Check("== : capacities differ", !(a == b));

	// Count is not looked at.
	DynamicVectorClass<AcceleratorTracker> c;
	DynamicVectorClass<AcceleratorTracker> d;
	c.AddItem(AcceleratorTracker{A1, W1});
	d.AddItem(AcceleratorTracker{A1, W1});
	d.Count = 7;
	Check("== : Count not compared", c.VectorClass<AcceleratorTracker>::operator==(d));
}

// VERIFIES 0x5D5530
void TestVectorFind()
{
	DynamicVectorClass<AcceleratorTracker> v;
	v.AddItem(AcceleratorTracker{A1, W1});
	v.AddItem(AcceleratorTracker{A2, W2});
	v.Items[5] = AcceleratorTracker{A3, W3};
	auto const find = [&](void * accelerator, void * window) {
		return v.VectorClass<AcceleratorTracker>::FindItemIndex(AcceleratorTracker{accelerator, window});
	};
	Check("vec Find: first", find(A1, W1) == 0);
	Check("vec Find: second", find(A2, W2) == 1);
	Check("vec Find: past Count, within the capacity", find(A3, W3) == 5);
	Check("vec Find: a grown slot is zeroes", find(nullptr, nullptr) == 2);
	Check("vec Find: the table alone is not enough", find(A2, W1) == -1);
	Check("vec Find: the window alone is not enough", find(A1, W2) == -1);
	v.IsInitialized = false;
	Check("vec Find: not initialized, 0", find(A2, W2) == 0 && find(Junk, Junk) == 0);
}

// VERIFIES 0x5D56A0
void TestDynamicFind()
{
	DynamicVectorClass<AcceleratorTracker> v;
	v.AddItem(AcceleratorTracker{A1, W1});
	v.AddItem(AcceleratorTracker{A2, W2});
	v.Items[5] = AcceleratorTracker{A3, W3};
	Check("dyn Find: in Count", v.FindItemIndex(AcceleratorTracker{A2, W2}) == 1);
	Check("dyn Find: past Count, -1", v.FindItemIndex(AcceleratorTracker{A3, W3}) == -1);
	Check("dyn Find: both words", v.FindItemIndex(AcceleratorTracker{A1, W2}) == -1);
	v.IsInitialized = false;
	Check("dyn Find: the flag not looked at", v.FindItemIndex(AcceleratorTracker{A2, W2}) == 1);
	v.Count = 0;
	Check("dyn Find: Count 0, -1", v.FindItemIndex(AcceleratorTracker{A1, W1}) == -1);
}

// VERIFIES 0x5D5580
// VERIFIES 0x5D5110
void TestGetItemIndex()
{
	// 0x5D5580 sits in VectorClass's vtable, 0x5D5110 in DynamicVectorClass's;
	// the same bytes.
	VectorClass<AcceleratorTracker> plain;
	plain.SetCapacity(4, nullptr);
	VectorClass<AcceleratorTracker> const & asPlain = plain;
	Check("GetItemIndex (vec): 3", asPlain.GetItemIndex(&plain.Items[3]) == 3);
	Check("GetItemIndex (vec): 0", asPlain.GetItemIndex(&plain.Items[0]) == 0);
	plain.IsInitialized = false;
	Check("GetItemIndex (vec): not initialized", asPlain.GetItemIndex(&plain.Items[3]) == 0);

	DynamicVectorClass<AcceleratorTracker> dynamic;
	dynamic.AddItem(AcceleratorTracker{A1, W1});
	VectorClass<AcceleratorTracker> const & asBase = dynamic;
	Check("GetItemIndex (dyn): 7", asBase.GetItemIndex(&dynamic.Items[7]) == 7);
	dynamic.IsInitialized = false;
	Check("GetItemIndex (dyn): not initialized", asBase.GetItemIndex(&dynamic.Items[7]) == 0);
}

// VERIFIES 0x5D5780
// VERIFIES 0x5D57D0
void TestDeletingDestructors()
{
	VectorClass<AcceleratorTracker> * const plain = new VectorClass<AcceleratorTracker>;
	plain->SetCapacity(2, nullptr);
	void * const plainItems = plain->Items;
	StartRecording();
	delete plain;
	recording = false;
	Check("~VectorClass: the block, then the vector", freedCount == 2 && freed[0] == plainItems
		&& freed[1] == static_cast<void *>(plain));

	AcceleratorTracker buffer[2] = {};
	VectorClass<AcceleratorTracker> * const lent = new VectorClass<AcceleratorTracker>;
	lent->SetCapacity(2, buffer);
	StartRecording();
	delete lent;
	recording = false;
	Check("~VectorClass: a caller's buffer is not freed", freedCount == 1 && freed[0] == static_cast<void *>(lent));

	DynamicVectorClass<AcceleratorTracker> * const dynamic = new DynamicVectorClass<AcceleratorTracker>;
	dynamic->AddItem(AcceleratorTracker{A1, W1});
	void * const dynamicItems = dynamic->Items;
	VectorClass<AcceleratorTracker> * const asBase = dynamic;
	StartRecording();
	delete asBase; // through the vtable
	recording = false;
	Check("~DynamicVectorClass: the block, then the vector", freedCount == 2 && freed[0] == dynamicItems
		&& freed[1] == static_cast<void *>(dynamic));

	DynamicVectorClass<AcceleratorTracker> * const dynamicLent = new DynamicVectorClass<AcceleratorTracker>;
	dynamicLent->SetCapacity(2, buffer);
	StartRecording();
	delete dynamicLent;
	recording = false;
	Check("~DynamicVectorClass: a caller's buffer is not freed", freedCount == 1
		&& freed[0] == static_cast<void *>(dynamicLent));
}

} // namespace

int main()
{
	TestDynamicSetCapacity();
	TestVectorSetCapacity();
	TestClears();
	TestEquality();
	TestVectorFind();
	TestDynamicFind();
	TestGetItemIndex();
	TestDeletingDestructors();
	if (failures == 0) {
		std::printf("w27b15 accelerator vectors: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
