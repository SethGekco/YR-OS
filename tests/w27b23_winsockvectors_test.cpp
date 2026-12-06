// The vector members the executable has for WinsockInterfaceClass::
// WinsockBufferType * (the packet buffer queues), the vtables 0x7F7A1C
// (DynamicVectorClass) and 0x7F7A3C (VectorClass) (wave 27, batch b23).
// Expected values by hand from the disassembly of each address:
// - Clear (0x7B2990) frees an owned block (0x7C8B3D) and nulls Items (a
//   caller's buffer stays pointed at), then drops the owned flag (+0xD) and
//   the capacity (+0x8); DynamicVectorClass's (0x7B2840) zeroes Count
//   (+0x10) first. The initialized flag (+0xC) is not touched.
// - GetItemIndex (0x7B2A00, and its copy 0x7B2870 in the
//   DynamicVectorClass vtable) answers 0 when not initialized, else the
//   byte distance from Items shifted right by 2.
// - GetItem (0x7B2890, both vtables) is Items[index], unchecked.
// - operator== (0x7B28A0) compares the capacities, then every one of the
//   `Capacity` items (Count is not looked at).
// - SetCapacity (0x7B28E0; DynamicVectorClass's 0x7B2A20) with 0 calls Clear
//   through slot 3 (+0xC) and answers true; otherwise it clears the
//   initialized flag, takes the caller's buffer or a new block of
//   capacity * 4 bytes (0x7C8E17; nothing written into it), sets the flag
//   again, answers false when there is no block; copies min(old, new
//   capacity) items when there are old Items, frees an owned old block,
//   stores the block and the capacity, owned only when it is a new one.
//   DynamicVectorClass's then cuts Count to the capacity (after the clear
//   too, not after a failure).
// - FindItemIndex (0x7B29C0) answers 0 when not initialized, else the first
//   index among all `Capacity` items, or -1; DynamicVectorClass's (0x7B2AD0)
//   looks at the first `Count` only and never at the flag.
// - The deleting destructors (0x7B2B00, 0x7B2B50: the same bytes, both
//   storing the VectorClass vtable) free an owned block, then (flag bit 0)
//   the vector itself.
// The program's operator new and delete are replaced to record the blocks
// freed and to fail an allocation on demand.
#include "winsock/winsockinterfaceclass.h"
#include "runtime/vectorclass.h"

#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <new>

using Buffer = WinsockInterfaceClass::WinsockBufferType;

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
std::size_t lastAsked = 0;

Buffer * const M1 = reinterpret_cast<Buffer *>(0x1100);
Buffer * const M2 = reinterpret_cast<Buffer *>(0x2200);
Buffer * const M3 = reinterpret_cast<Buffer *>(0x3300);
Buffer * const Junk = reinterpret_cast<Buffer *>(0x7777);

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
	lastAsked = size;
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

using List = VectorClass<Buffer *>;
using Dynamic = DynamicVectorClass<Buffer *>;

// Slot 3 recorded: the capacity-0 paths must reach it through the vtable.
struct ClearSpy : List
{
	void Clear() override
	{
		++Cleared;
		Capacity = NewCapacity;
	}
	int Cleared = 0;
	int NewCapacity = 0;
};

struct DynamicClearSpy : Dynamic
{
	void Clear() override
	{
		++Cleared;
		Capacity = NewCapacity;
	}
	int Cleared = 0;
	int NewCapacity = 0;
};

// VERIFIES 0x7B2990
// VERIFIES 0x7B2840
void TestClear()
{
	{
		List list;
		list.SetCapacity(2, nullptr);
		void * const block = list.Items;
		list.IsInitialized = true;
		StartRecording();
		list.List::Clear();
		recording = false;
		Check("Clear: the owned block freed", freedCount == 1 && freed[0] == block && list.Items == nullptr);
		Check("Clear: not owned, no capacity, still initialized", !list.IsAllocated && list.Capacity == 0
			&& list.IsInitialized);
	}
	{
		Buffer * buffer[2] = {M1, M2};
		List list(2, buffer);
		StartRecording();
		list.List::Clear();
		recording = false;
		Check("Clear: a caller's buffer kept pointed at", freedCount == 0 && list.Items == buffer
			&& list.Capacity == 0 && !list.IsAllocated);
		list.Items = nullptr;
	}
	{
		Dynamic list;
		list.AddItem(M1);
		list.AddItem(M2);
		void * const block = list.Items;
		list.CapacityIncrement = 7;
		StartRecording();
		list.Dynamic::Clear();
		recording = false;
		Check("dyn Clear: Count 0, the block freed", list.Count == 0 && freedCount == 1 && freed[0] == block
			&& list.Items == nullptr);
		Check("dyn Clear: no capacity, not owned, the increment kept", list.Capacity == 0 && !list.IsAllocated
			&& list.CapacityIncrement == 7 && list.IsInitialized);
	}
	{
		Buffer * buffer[3] = {M1, M2, M3};
		Dynamic list(3, buffer);
		list.Count = 3;
		StartRecording();
		list.Dynamic::Clear();
		recording = false;
		Check("dyn Clear: a caller's buffer kept", freedCount == 0 && list.Items == buffer && list.Count == 0
			&& list.Capacity == 0);
		list.Items = nullptr;
	}
}

// VERIFIES 0x7B2A00
// VERIFIES 0x7B2870
// VERIFIES 0x7B2890
void TestIndexAndItem()
{
	Buffer * buffer[4] = {M1, M2, M3, Junk};
	List list(4, buffer);
	Check("GetItemIndex: the third", list.List::GetItemIndex(&buffer[2]) == 2);
	Check("GetItemIndex: the first", list.List::GetItemIndex(&buffer[0]) == 0);
	list.IsInitialized = false;
	Check("GetItemIndex: not initialized, 0", list.List::GetItemIndex(&buffer[3]) == 0);
	list.IsInitialized = true;

	Dynamic dynamic(4, buffer);
	List const & base = dynamic;
	Check("GetItemIndex (dynamic vtable): the last", base.GetItemIndex(&buffer[3]) == 3);
	dynamic.IsInitialized = false;
	Check("GetItemIndex (dynamic vtable): not initialized, 0", base.GetItemIndex(&buffer[1]) == 0);
	dynamic.IsInitialized = true;

	Check("GetItem: the second", list.List::GetItem(1) == M2);
	Check("GetItem: the fourth (past Count, unchecked)", base.GetItem(3) == Junk);
	list.Items = nullptr;
	dynamic.Items = nullptr;
}

// VERIFIES 0x7B28A0
void TestEquality()
{
	Buffer * a[3] = {M1, M2, M3};
	Buffer * b[3] = {M1, M2, M3};
	Buffer * c[3] = {M1, M2, Junk};
	Buffer * d[2] = {M1, M2};
	List la(3, a);
	List lb(3, b);
	List lc(3, c);
	List ld(2, d);
	Check("==: the same items in other blocks", la.List::operator==(lb));
	Check("==: the last differs", !la.List::operator==(lc));
	Check("==: another capacity", !la.List::operator==(ld));
	// Count is not looked at: the third item past both Counts decides.
	Dynamic da(3, a);
	Dynamic dc(3, c);
	da.Count = 2;
	dc.Count = 2;
	List const & base = da;
	Check("== (dynamic vtable): past Count still compared", !(base == dc));
	List e(0, nullptr);
	List f(0, nullptr);
	e.Items = a;
	Check("==: two empty capacities, the items not read", e.List::operator==(f));
	for (List * l : {&la, &lb, &lc, &ld, &e, &f}) {
		l->Items = nullptr;
	}
	da.Items = nullptr;
	dc.Items = nullptr;
}

// VERIFIES 0x7B28E0
void TestVectorSetCapacity()
{
	{
		ClearSpy spy;
		spy.Capacity = 4;
		spy.IsInitialized = false;
		spy.NewCapacity = 9;
		Check("SetCapacity 0: true", spy.List::SetCapacity(0, nullptr));
		Check("SetCapacity 0: slot 3, the flag untouched", spy.Cleared == 1 && spy.Capacity == 9 && !spy.IsInitialized);
		spy.Capacity = 0;
	}
	{
		// A new block: capacity * pointer size asked, owned.
		List list;
		list.IsInitialized = false;
		Check("SetCapacity new: true", list.List::SetCapacity(3, nullptr));
		Check("SetCapacity new: three pointers asked", lastAsked == 3 * sizeof(Buffer *));
		Check("SetCapacity new: owned, initialized", list.Items != nullptr && list.Capacity == 3 && list.IsAllocated
			&& list.IsInitialized);
		list.Items[0] = M1;
		list.Items[1] = M2;
		list.Items[2] = M3;
		void * const owned = list.Items;
		// Growing into a caller's buffer: the three copied, the rest left
		// as it was (nothing written first), the owned block freed.
		Buffer * buffer[5] = {Junk, Junk, Junk, Junk, Junk};
		StartRecording();
		Check("SetCapacity grow: true", list.List::SetCapacity(5, buffer));
		recording = false;
		Check("SetCapacity grow: copied", buffer[0] == M1 && buffer[1] == M2 && buffer[2] == M3);
		Check("SetCapacity grow: the rest untouched", buffer[3] == Junk && buffer[4] == Junk);
		Check("SetCapacity grow: the old block freed", freedCount == 1 && freed[0] == owned);
		Check("SetCapacity grow: the buffer, not owned", list.Items == buffer && list.Capacity == 5 && !list.IsAllocated);
		// Shrinking a caller's buffer into a new block: two copied, the
		// buffer not freed.
		StartRecording();
		Check("SetCapacity shrink: true", list.List::SetCapacity(2, nullptr));
		recording = false;
		Check("SetCapacity shrink: two copied", list.Items != buffer && list.Items[0] == M1 && list.Items[1] == M2);
		Check("SetCapacity shrink: nothing freed, owned", freedCount == 0 && list.Capacity == 2 && list.IsAllocated);
		// No memory: false, the flag set again, the rest kept.
		void * const kept = list.Items;
		list.IsInitialized = false;
		failNextNothrow = true;
		Check("SetCapacity no memory: false", !list.List::SetCapacity(8, nullptr));
		Check("SetCapacity no memory: initialized, storage kept", list.IsInitialized && list.Items == kept
			&& list.Capacity == 2 && list.IsAllocated);
	}
	{
		// No old storage: nothing copied, the buffer untouched.
		List list;
		Buffer * buffer[2] = {Junk, M3};
		Check("SetCapacity empty: true", list.List::SetCapacity(2, buffer));
		Check("SetCapacity empty: the buffer as it was", buffer[0] == Junk && buffer[1] == M3 && list.Items == buffer
			&& !list.IsAllocated);
		list.Items = nullptr;
		list.Capacity = 0;
	}
	{
		// No old Items but the owned flag set (and a stale capacity): the
		// copy and the free are both skipped (0x7B292A), a new block taken.
		List list;
		list.Capacity = 6;
		list.IsAllocated = true;
		StartRecording();
		Check("SetCapacity null owned: true", list.List::SetCapacity(1, nullptr));
		recording = false;
		Check("SetCapacity null owned: nothing freed, the new block owned", freedCount == 0 && list.Items != nullptr
			&& list.Capacity == 1 && list.IsAllocated && lastAsked == sizeof(Buffer *));
	}
}

// VERIFIES 0x7B2A20
void TestDynamicSetCapacity()
{
	{
		DynamicClearSpy spy;
		spy.Capacity = 5;
		spy.Count = 4;
		spy.NewCapacity = 2;
		Check("dyn SetCapacity 0: true", spy.Dynamic::SetCapacity(0, nullptr));
		Check("dyn SetCapacity 0: slot 3, then Count cut to what it left", spy.Cleared == 1 && spy.Count == 2);
		spy.NewCapacity = 7;
		spy.Count = 3;
		spy.Dynamic::SetCapacity(0, nullptr);
		Check("dyn SetCapacity 0: a Count below the capacity kept", spy.Count == 3);
		spy.Capacity = 0;
		spy.Count = 0;
	}
	{
		Buffer * old[3] = {M1, M2, M3};
		Dynamic list(3, old);
		list.Count = 3;
		Buffer * buffer[2] = {Junk, Junk};
		Check("dyn SetCapacity shrink: true", list.Dynamic::SetCapacity(2, buffer));
		Check("dyn SetCapacity shrink: two copied, Count cut", buffer[0] == M1 && buffer[1] == M2 && list.Count == 2
			&& list.Capacity == 2 && list.Items == buffer && !list.IsAllocated);
		Check("dyn SetCapacity shrink: the old storage kept", old[2] == M3);
		// Growing into a new block: Count kept, owned.
		Check("dyn SetCapacity grow: true", list.Dynamic::SetCapacity(6, nullptr));
		Check("dyn SetCapacity grow: copied, Count kept", list.Items[0] == M1 && list.Items[1] == M2 && list.Count == 2
			&& list.Capacity == 6 && list.IsAllocated && list.IsInitialized);
		// No memory: false and no Count cut.
		list.Count = 9;
		failNextNothrow = true;
		Check("dyn SetCapacity no memory: false", !list.Dynamic::SetCapacity(3, nullptr));
		Check("dyn SetCapacity no memory: Count not cut", list.Count == 9 && list.Capacity == 6);
		list.Count = 0;
	}
}

// VERIFIES 0x7B29C0
// VERIFIES 0x7B2AD0
void TestFind()
{
	Buffer * buffer[4] = {M1, M2, M2, M3};
	List list(4, buffer);
	Check("Find: the first equal", list.List::FindItemIndex(M2) == 1);
	Check("Find: the last", list.List::FindItemIndex(M3) == 3);
	Check("Find: none, -1", list.List::FindItemIndex(Junk) == -1);
	list.IsInitialized = false;
	Check("Find: not initialized, 0", list.List::FindItemIndex(M3) == 0);
	list.Items = nullptr;

	Dynamic dynamic(4, buffer);
	dynamic.Count = 2;
	Check("dyn Find: within Count", dynamic.Dynamic::FindItemIndex(M2) == 1);
	Check("dyn Find: past Count, -1", dynamic.Dynamic::FindItemIndex(M3) == -1);
	dynamic.IsInitialized = false;
	Check("dyn Find: the flag not looked at", dynamic.Dynamic::FindItemIndex(M1) == 0
		&& dynamic.Dynamic::FindItemIndex(M2) == 1);
	dynamic.Count = 0;
	Check("dyn Find: none counted, -1", dynamic.Dynamic::FindItemIndex(M1) == -1);
	dynamic.Items = nullptr;
}

// VERIFIES 0x7B2B00
// VERIFIES 0x7B2B50
void TestDeletingDestructors()
{
	List * const plain = new List;
	plain->SetCapacity(2, nullptr);
	void * const plainItems = plain->Items;
	StartRecording();
	delete plain;
	recording = false;
	Check("~VectorClass: the block, then the vector", freedCount == 2 && freed[0] == plainItems
		&& freed[1] == static_cast<void *>(plain));

	Buffer * buffer[2] = {};
	List * const lent = new List(2, buffer);
	StartRecording();
	delete lent;
	recording = false;
	Check("~VectorClass: a caller's buffer not freed", freedCount == 1 && freed[0] == static_cast<void *>(lent));

	Dynamic * const dynamic = new Dynamic;
	dynamic->AddItem(M1);
	void * const dynamicItems = dynamic->Items;
	List * const asBase = dynamic;
	StartRecording();
	delete asBase; // through the vtable
	recording = false;
	Check("~DynamicVectorClass: the block, then the vector", freedCount == 2 && freed[0] == dynamicItems
		&& freed[1] == static_cast<void *>(dynamic));

	Dynamic * const dynamicLent = new Dynamic(2, buffer);
	StartRecording();
	delete static_cast<List *>(dynamicLent);
	recording = false;
	Check("~DynamicVectorClass: a caller's buffer not freed", freedCount == 1
		&& freed[0] == static_cast<void *>(dynamicLent));
}

} // namespace

int main()
{
	TestClear();
	TestIndexAndItem();
	TestEquality();
	TestVectorSetCapacity();
	TestDynamicSetCapacity();
	TestFind();
	TestDeletingDestructors();
	if (failures == 0) {
		std::printf("w27b23 winsock buffer vectors: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
