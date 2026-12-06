// The twelve vector bodies the executable holds for EMPulseClass *
// (VectorClass's vtable 0x7E875C, DynamicVectorClass's 0x7E873C; wave 27,
// batch b12), called by their qualified names (each sits in a vtable
// only). Expected values by hand from the disassembly:
// - 0x4C5BB0, GetItem (slot 6): the word at Items + index * 4, unchecked.
// - 0x4C5BC0, operator== (slot 1): false for different Capacity; else
//   every one of the Capacity items compared as words, false at the first
//   difference, true after the last (at once for a Capacity of 0 or less).
//   Nothing else is read (a DynamicVectorClass's Count neither).
// - 0x4C5C00, VectorClass SetCapacity (slot 2): 0 calls slot 3 (+0x0C) and
//   answers true, nothing else touched. Otherwise IsInitialized (+0x0C)
//   0; the caller's block, or operator new of capacity * 4 bytes; then
//   IsInitialized 1 (also when the block is null); false for a null
//   block. Else, when Items is not null, the first min(capacity, Capacity)
//   items copied and the old storage freed when IsAllocated (+0x0D); then
//   Items the block, Capacity the capacity, IsAllocated whether no block
//   was given; true.
// - 0x4C5D40, DynamicVectorClass SetCapacity (slot 2): the same, and after
//   either the slot 3 call or the new block, Count (+0x10) cut to the
//   Capacity when above it. The refused block answers false before the
//   cut.
// - 0x4C5CB0, VectorClass Clear (slot 3): Items freed and nulled when not
//   null and IsAllocated; IsAllocated 0, Capacity 0. IsInitialized not
//   touched; a caller's block stays in Items.
// - 0x4C5B60, DynamicVectorClass Clear (slot 3): Count 0 first, then the
//   same. CapacityIncrement not touched.
// - 0x4C5CE0, VectorClass FindItemIndex (slot 4): 0 when IsInitialized is
//   0; else the index of the first of the Capacity items equal to the
//   given word, or -1.
// - 0x4C5DF0, DynamicVectorClass FindItemIndex (slot 4): the first of the
//   Count items equal, or -1; the flag is not read, nor the items past
//   Count.
// - 0x4C5D20 and 0x4C5B90 (the same bytes in both vtables), GetItemIndex
//   (slot 5): 0 when IsInitialized is 0; else the byte distance from Items
//   shifted right by 2 (the element index).
// - 0x4C5E20 and 0x4C5E70 (the same bytes; the derived one stores the base
//   vtable, it has nothing of its own), the deleting destructors (slot 0):
//   the storage freed when Items is not null and IsAllocated, then the
//   object when the flag's bit 0 is set.
// The element size is 8 here (a 64-bit build): blocks are asked for
// capacity * sizeof(EMPulseClass *). The pulses are made-up addresses that
// are never followed. The allocator is replaced to record what is asked,
// refused and freed.
#include "empulse/empulseclass.h"
#include "runtime/vectorclass.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <new>

namespace {

bool recording = false;
bool refuse = false;
std::size_t asked[8];
int askedCount = 0;
void * freed[8];
int freedCount = 0;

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
	if (recording && askedCount < 8) {
		asked[askedCount++] = size;
	}
	if (refuse) {
		return nullptr;
	}
	return std::malloc(size != 0 ? size : 1);
}

void operator delete(void * block) noexcept
{
	if (recording && freedCount < 8) {
		freed[freedCount++] = block;
	}
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	operator delete(block);
}

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

using Pulses = VectorClass<EMPulseClass *>;
using PulseList = DynamicVectorClass<EMPulseClass *>;
constexpr std::size_t Word = sizeof(EMPulseClass *);

EMPulseClass * Pulse(int n)
{
	return reinterpret_cast<EMPulseClass *>(static_cast<std::uintptr_t>(0x2000 + n * 0x10));
}

void Record()
{
	askedCount = 0;
	freedCount = 0;
	recording = true;
}

void StopRecording()
{
	recording = false;
}

// Slot 3 as SetCapacity sees it, counted: VectorClass's own Clear.
struct CountingPulses : Pulses
{
	using Pulses::Pulses;
	void Clear() override
	{
		++Clears;
		Pulses::Clear();
	}
	int Clears = 0;
};

// Slot 3 for DynamicVectorClass's SetCapacity, counted; this one leaves
// Count alone (VectorClass's work), so the cut after it shows.
struct CountingList : PulseList
{
	void Clear() override
	{
		++Clears;
		Pulses::Clear();
	}
	int Clears = 0;
};

// VERIFIES 0x4C5BB0
void TestGetItem()
{
	EMPulseClass * buffer[5] = {Pulse(0), Pulse(1), Pulse(2), Pulse(3), Pulse(4)};
	Pulses pulses(2, buffer + 1);
	Check("GetItem: item 0", pulses.Pulses::GetItem(0) == Pulse(1));
	Check("GetItem: item 1", pulses.Pulses::GetItem(1) == Pulse(2));
	Check("GetItem: past the capacity, unchecked", pulses.Pulses::GetItem(3) == Pulse(4));
	Check("GetItem: index -1, unchecked", pulses.Pulses::GetItem(-1) == Pulse(0));
	pulses.IsInitialized = false;
	Check("GetItem: the flag not read", pulses.Pulses::GetItem(1) == Pulse(2));
	pulses.Items = nullptr;
	// Slot 6 of DynamicVectorClass's vtable is the same entry.
	PulseList list(3, buffer);
	list.Count = 1;
	Pulses const & base = list;
	Check("GetItem: through the DynamicVectorClass vtable, past Count", base.GetItem(2) == Pulse(2));
	list.Items = nullptr;
}

// VERIFIES 0x4C5BC0
void TestEquality()
{
	EMPulseClass * left[4] = {Pulse(0), Pulse(1), Pulse(2), Pulse(7)};
	EMPulseClass * right[4] = {Pulse(0), Pulse(1), Pulse(2), Pulse(8)};
	Pulses a(3, left);
	Pulses b(3, right);
	Check("==: three equal items, the fourth past the capacity", a.Pulses::operator==(b) && b.Pulses::operator==(a));
	right[2] = Pulse(9);
	Check("==: the last item differs", !a.Pulses::operator==(b));
	right[2] = Pulse(2);
	right[0] = nullptr;
	Check("==: the first item differs", !a.Pulses::operator==(b));
	right[0] = Pulse(0);
	b.Capacity = 4;
	Check("==: different capacities", !a.Pulses::operator==(b) && !b.Pulses::operator==(a));
	b.Capacity = 3;
	b.IsInitialized = false;
	b.IsAllocated = true;
	Check("==: the flags not read", a.Pulses::operator==(b));
	b.IsAllocated = false;
	a.Capacity = -2;
	b.Capacity = -2;
	right[0] = Pulse(5);
	Check("==: a negative capacity compares nothing", a.Pulses::operator==(b));
	a.Items = nullptr;
	b.Items = nullptr;
	a.Capacity = 0;
	b.Capacity = 0;
	// Two lists with different counts: equal.
	EMPulseClass * one[2] = {Pulse(3), Pulse(4)};
	EMPulseClass * two[2] = {Pulse(3), Pulse(4)};
	PulseList x(2, one);
	PulseList y(2, two);
	x.Count = 0;
	y.Count = 2;
	Pulses const & baseX = x;
	Check("==: a DynamicVectorClass's Count not read", baseX.operator==(y));
	x.Items = nullptr;
	y.Items = nullptr;
}

// VERIFIES 0x4C5C00
void TestSetCapacity()
{
	{
		CountingPulses pulses(3, nullptr);
		EMPulseClass ** const items = pulses.Items;
		pulses.IsInitialized = false;
		Record();
		bool const ok = pulses.Pulses::SetCapacity(0, nullptr);
		StopRecording();
		Check("0: true, slot 3 once", ok && pulses.Clears == 1);
		Check("0: Clear's work", freedCount == 1 && freed[0] == items && pulses.Items == nullptr
			&& pulses.Capacity == 0 && !pulses.IsAllocated);
		Check("0: nothing asked, IsInitialized left off", askedCount == 0 && !pulses.IsInitialized);
	}
	{
		Pulses pulses(3, nullptr);
		for (int i = 0; i < 3; ++i) {
			pulses.Items[i] = Pulse(i);
		}
		EMPulseClass ** const old = pulses.Items;
		pulses.IsInitialized = false;
		Record();
		bool const ok = pulses.Pulses::SetCapacity(5, nullptr);
		StopRecording();
		Check("3 to 5: true, 5 words asked", ok && askedCount == 1 && asked[0] == 5 * Word);
		Check("3 to 5: the three items copied", pulses.Items != old && pulses.Items[0] == Pulse(0)
			&& pulses.Items[1] == Pulse(1) && pulses.Items[2] == Pulse(2));
		Check("3 to 5: the old block freed once", freedCount == 1 && freed[0] == old);
		Check("3 to 5: owned, initialized", pulses.Capacity == 5 && pulses.IsAllocated && pulses.IsInitialized);
	}
	{
		Pulses pulses(5, nullptr);
		for (int i = 0; i < 5; ++i) {
			pulses.Items[i] = Pulse(i);
		}
		EMPulseClass ** const old = pulses.Items;
		EMPulseClass * block[3] = {Pulse(20), Pulse(21), Pulse(22)};
		Record();
		bool const ok = pulses.Pulses::SetCapacity(2, block);
		StopRecording();
		Check("5 to 2 in a block: true, nothing asked", ok && askedCount == 0);
		Check("5 to 2 in a block: two copied, the third word untouched", block[0] == Pulse(0) && block[1] == Pulse(1)
			&& block[2] == Pulse(22));
		Check("5 to 2 in a block: the old storage freed", freedCount == 1 && freed[0] == old);
		Check("5 to 2 in a block: taken, not owned", pulses.Items == block && pulses.Capacity == 2
			&& !pulses.IsAllocated);
		// From the caller's block to another: the old one not freed.
		EMPulseClass * next[4] = {Pulse(30), Pulse(31), Pulse(32), Pulse(33)};
		Record();
		bool const again = pulses.Pulses::SetCapacity(4, next);
		StopRecording();
		Check("2 to 4, lent to lent: two copied, nothing freed", again && next[0] == Pulse(0) && next[1] == Pulse(1)
			&& next[2] == Pulse(32) && freedCount == 0 && pulses.Items == next && !pulses.IsAllocated);
		pulses.Items = nullptr;
	}
	{
		// A caller's block left in Items with Capacity 0: nothing copied.
		EMPulseClass * lent[2] = {Pulse(1), Pulse(2)};
		Pulses pulses(2, lent);
		pulses.Pulses::Clear();
		EMPulseClass * block[2] = {Pulse(40), Pulse(41)};
		Record();
		bool const ok = pulses.Pulses::SetCapacity(2, block);
		StopRecording();
		Check("after Clear: nothing copied from the stale block", ok && block[0] == Pulse(40) && freedCount == 0
			&& pulses.Items == block);
		pulses.Items = nullptr;
	}
	{
		Pulses pulses(3, nullptr);
		pulses.Items[0] = Pulse(1);
		EMPulseClass ** const old = pulses.Items;
		pulses.IsInitialized = false;
		Record();
		refuse = true;
		bool const ok = pulses.Pulses::SetCapacity(6, nullptr);
		refuse = false;
		StopRecording();
		Check("refused: false, 6 words asked", !ok && askedCount == 1 && asked[0] == 6 * Word);
		Check("refused: IsInitialized turned on", pulses.IsInitialized);
		Check("refused: the storage kept", pulses.Items == old && pulses.Capacity == 3 && pulses.IsAllocated
			&& pulses.Items[0] == Pulse(1) && freedCount == 0);
	}
}

// VERIFIES 0x4C5D40
void TestListSetCapacity()
{
	{
		// 0: slot 3, then Count cut to the Capacity slot 3 left.
		CountingList list;
		list.PulseList::SetCapacity(4, nullptr);
		EMPulseClass ** const items = list.Items;
		list.Count = 3;
		Record();
		bool const ok = list.PulseList::SetCapacity(0, nullptr);
		StopRecording();
		Check("list 0: true, slot 3 once", ok && list.Clears == 1);
		Check("list 0: the block freed", freedCount == 1 && freed[0] == items && list.Items == nullptr
			&& list.Capacity == 0);
		Check("list 0: Count cut to 0 after slot 3", list.Count == 0);
	}
	{
		// Shrinking: min(new, Capacity) items copied (not Count), Count cut.
		PulseList list(5, nullptr);
		for (int i = 0; i < 5; ++i) {
			list.Items[i] = Pulse(i);
		}
		list.Count = 1; // fewer than are copied
		list.CapacityIncrement = 7;
		EMPulseClass ** const old = list.Items;
		Record();
		bool const ok = list.PulseList::SetCapacity(3, nullptr);
		StopRecording();
		Check("list 5 to 3: true, 3 words asked", ok && askedCount == 1 && asked[0] == 3 * Word);
		Check("list 5 to 3: three items copied (the capacity's, not Count's)", list.Items != old
			&& list.Items[0] == Pulse(0) && list.Items[1] == Pulse(1) && list.Items[2] == Pulse(2));
		Check("list 5 to 3: old freed, owned", freedCount == 1 && freed[0] == old && list.Capacity == 3
			&& list.IsAllocated && list.IsInitialized);
		Check("list 5 to 3: a Count below the capacity kept", list.Count == 1 && list.CapacityIncrement == 7);
		list.Count = 3;
		EMPulseClass * block[2] = {Pulse(50), Pulse(51)};
		EMPulseClass ** const owned = list.Items;
		Record();
		bool const cut = list.PulseList::SetCapacity(2, block);
		StopRecording();
		Check("list 3 to 2 in a block: Count cut to 2", cut && list.Count == 2 && list.Items == block
			&& !list.IsAllocated && block[0] == Pulse(0) && block[1] == Pulse(1) && freedCount == 1
			&& freed[0] == owned);
		list.Items = nullptr;
	}
	{
		// Refused: false before the cut.
		PulseList list(3, nullptr);
		list.Count = 3;
		EMPulseClass ** const old = list.Items;
		list.IsInitialized = false;
		Record();
		refuse = true;
		bool const ok = list.PulseList::SetCapacity(8, nullptr);
		refuse = false;
		StopRecording();
		Check("list refused: false, IsInitialized on", !ok && list.IsInitialized && askedCount == 1
			&& asked[0] == 8 * Word);
		Check("list refused: storage and Count kept", list.Items == old && list.Capacity == 3 && list.IsAllocated
			&& list.Count == 3 && freedCount == 0);
		// A Count above the capacity (never in the game) is not cut when
		// refused either; it is after a capacity of the same size.
		list.Count = 9;
		refuse = true;
		bool const again = list.PulseList::SetCapacity(4, nullptr);
		refuse = false;
		Check("list refused: a large Count kept", !again && list.Count == 9);
		bool const grown = list.PulseList::SetCapacity(4, nullptr);
		Check("list grown: the large Count cut to 4", grown && list.Count == 4 && list.Capacity == 4);
	}
}

// VERIFIES 0x4C5CB0
void TestClear()
{
	{
		Pulses pulses(3, nullptr);
		EMPulseClass ** const items = pulses.Items;
		pulses.IsInitialized = false;
		Record();
		pulses.Pulses::Clear();
		StopRecording();
		Check("Clear, owned: the block freed once", freedCount == 1 && freed[0] == items);
		Check("Clear, owned: Items null, no capacity, not owned, flag off kept", pulses.Items == nullptr
			&& pulses.Capacity == 0 && !pulses.IsAllocated && !pulses.IsInitialized);
	}
	{
		EMPulseClass * lent[2] = {Pulse(1), Pulse(2)};
		Pulses pulses(2, lent);
		Record();
		pulses.Pulses::Clear();
		StopRecording();
		Check("Clear, lent: nothing freed, the block stays", freedCount == 0 && pulses.Items == lent
			&& pulses.Capacity == 0 && !pulses.IsAllocated && pulses.IsInitialized);
		pulses.Items = nullptr;
	}
	{
		Pulses pulses;
		pulses.Capacity = 7;
		pulses.IsAllocated = true;
		Record();
		pulses.Pulses::Clear();
		StopRecording();
		Check("Clear, null Items owned: no call, cleared", freedCount == 0 && !pulses.IsAllocated
			&& pulses.Capacity == 0);
	}
}

// VERIFIES 0x4C5B60
void TestListClear()
{
	{
		PulseList list(4, nullptr);
		list.Count = 3;
		list.CapacityIncrement = 6;
		EMPulseClass ** const items = list.Items;
		list.IsInitialized = false;
		Record();
		list.PulseList::Clear();
		StopRecording();
		Check("list Clear, owned: freed once", freedCount == 1 && freed[0] == items);
		Check("list Clear, owned: Count 0, Items null, no capacity, not owned", list.Count == 0
			&& list.Items == nullptr && list.Capacity == 0 && !list.IsAllocated);
		Check("list Clear, owned: increment and flag kept", list.CapacityIncrement == 6 && !list.IsInitialized);
	}
	{
		EMPulseClass * lent[3] = {Pulse(1), Pulse(2), Pulse(3)};
		PulseList list(3, lent);
		list.Count = 2;
		Record();
		list.PulseList::Clear();
		StopRecording();
		Check("list Clear, lent: nothing freed, the block stays, Count 0", freedCount == 0 && list.Items == lent
			&& list.Capacity == 0 && list.Count == 0 && lent[1] == Pulse(2));
		list.Items = nullptr;
	}
}

// VERIFIES 0x4C5CE0
void TestFindItemIndex()
{
	EMPulseClass * buffer[5] = {Pulse(3), Pulse(1), nullptr, Pulse(1), Pulse(9)};
	Pulses pulses(4, buffer);
	Check("Find: the first", pulses.Pulses::FindItemIndex(Pulse(3)) == 0);
	Check("Find: the first of two equal", pulses.Pulses::FindItemIndex(Pulse(1)) == 1);
	Check("Find: a null item", pulses.Pulses::FindItemIndex(nullptr) == 2);
	Check("Find: past the capacity not read", pulses.Pulses::FindItemIndex(Pulse(9)) == -1);
	Check("Find: a stranger", pulses.Pulses::FindItemIndex(Pulse(7)) == -1);
	pulses.IsInitialized = false;
	Check("Find: 0 when not initialized", pulses.Pulses::FindItemIndex(Pulse(7)) == 0
		&& pulses.Pulses::FindItemIndex(Pulse(1)) == 0);
	pulses.Items = nullptr;
}

// VERIFIES 0x4C5DF0
void TestListFindItemIndex()
{
	EMPulseClass * buffer[5] = {Pulse(3), Pulse(1), nullptr, Pulse(1), Pulse(9)};
	PulseList list(5, buffer);
	list.Count = 4;
	Check("list Find: the first", list.PulseList::FindItemIndex(Pulse(3)) == 0);
	Check("list Find: the first of two equal", list.PulseList::FindItemIndex(Pulse(1)) == 1);
	Check("list Find: a null item", list.PulseList::FindItemIndex(nullptr) == 2);
	Check("list Find: past Count not read (within the capacity)", list.PulseList::FindItemIndex(Pulse(9)) == -1);
	list.IsInitialized = false;
	Check("list Find: the flag not read", list.PulseList::FindItemIndex(Pulse(1)) == 1
		&& list.PulseList::FindItemIndex(Pulse(7)) == -1);
	list.Count = 0;
	Check("list Find: Count 0", list.PulseList::FindItemIndex(Pulse(3)) == -1);
	list.Items = nullptr;
}

// VERIFIES 0x4C5D20
// VERIFIES 0x4C5B90
void TestGetItemIndex()
{
	EMPulseClass * buffer[6] = {};
	Pulses pulses(4, buffer + 1);
	Check("Index: the first", pulses.Pulses::GetItemIndex(&buffer[1]) == 0);
	Check("Index: the third", pulses.Pulses::GetItemIndex(&buffer[3]) == 2);
	Check("Index: one past the end", pulses.Pulses::GetItemIndex(&buffer[5]) == 4);
	pulses.IsInitialized = false;
	Check("Index: 0 when not initialized", pulses.Pulses::GetItemIndex(&buffer[4]) == 0);
	pulses.Items = nullptr;
	// The DynamicVectorClass vtable's copy (slot 5): the same, Count not read.
	PulseList list(4, buffer);
	list.Count = 1;
	Pulses const & base = list;
	Check("list Index: the fourth, past Count", base.GetItemIndex(&buffer[3]) == 3);
	list.IsInitialized = false;
	Check("list Index: 0 when not initialized", base.GetItemIndex(&buffer[3]) == 0);
	list.Items = nullptr;
}

// VERIFIES 0x4C5E20
// VERIFIES 0x4C5E70
void TestDeletingDestructors()
{
	{
		Pulses * const pulses = new Pulses(3, nullptr);
		EMPulseClass ** const items = pulses->Items;
		void * const self = pulses;
		Record();
		delete pulses;
		StopRecording();
		Check("delete: the storage, then the object", freedCount == 2 && freed[0] == items && freed[1] == self);
	}
	{
		EMPulseClass * lent[2] = {Pulse(1), Pulse(2)};
		Pulses * const pulses = new Pulses(2, lent);
		void * const self = pulses;
		Record();
		delete pulses;
		StopRecording();
		Check("delete: a lent block not freed", freedCount == 1 && freed[0] == self && lent[0] == Pulse(1));
	}
	{
		PulseList * const list = new PulseList(4, nullptr);
		list->Count = 2;
		EMPulseClass ** const items = list->Items;
		void * const self = list;
		Pulses * const base = list;
		Record();
		delete base;
		StopRecording();
		Check("list delete: the storage, then the object", freedCount == 2 && freed[0] == items && freed[1] == self);
	}
	{
		PulseList * const list = new PulseList;
		void * const self = list;
		Record();
		delete list;
		StopRecording();
		Check("list delete: no storage, the object alone", freedCount == 1 && freed[0] == self);
	}
}

} // namespace

int main()
{
	TestGetItem();
	TestEquality();
	TestSetCapacity();
	TestListSetCapacity();
	TestClear();
	TestListClear();
	TestFindItemIndex();
	TestListFindItemIndex();
	TestGetItemIndex();
	TestDeletingDestructors();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
