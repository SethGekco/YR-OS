// The palette table's colour vectors (VectorClass<HSVColor>'s GetItem and
// both SetCapacity bodies) and DynamicVectorClass<EventClass *>::AddItem
// (wave 27, batch 20). Expected values by hand from the disassembly:
// GetItem copies the three bytes at Items + index * 3; SetCapacity clears
// through slot 3 for 0, else makes every element of the new block (the
// caller's or a new one) zero first, copies min(old, new capacity)
// elements, frees an owned old block, and records the new block as owned
// only when it is a new one; the DynamicVectorClass body then cuts Count
// to the capacity (also after the clear). AddItem grows a full vector
// through slot 2 by its increment only when the storage is its own (or it
// has none) and the increment is positive.
// VERIFIES 0x627DE0
// VERIFIES 0x6282E0
// VERIFIES 0x6284A0
// VERIFIES 0x63E880
#include "color/colorstruct.h"
#include "convert/colorscheme.h"
#include "runtime/vectorclass.h"

#include <cstdio>
#include <new>

class EventClass;

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Same(HSVColor const & color, int h, int s, int v)
{
	return color.Hue == h && color.Saturation == s && color.Value == v;
}

// Slot 3 recorded: the capacity-0 path must reach it through the vtable.
struct ClearSpy : VectorClass<HSVColor>
{
	void Clear() override
	{
		++Cleared;
		Capacity = NewCapacity;
	}
	int Cleared = 0;
	int NewCapacity = 0;
};

struct DynamicClearSpy : DynamicVectorClass<HSVColor>
{
	void Clear() override
	{
		++Cleared;
		Capacity = NewCapacity;
	}
	int Cleared = 0;
	int NewCapacity = 0;
};

// Slot 2 recorded for AddItem's growth.
struct GrowSpy : DynamicVectorClass<EventClass *>
{
	bool SetCapacity(int capacity, EventClass ** items) override
	{
		++Asked;
		AskedCapacity = capacity;
		AskedItems = items;
		if (!Allow) {
			return false;
		}
		return DynamicVectorClass<EventClass *>::SetCapacity(capacity, items);
	}
	int Asked = 0;
	int AskedCapacity = -1;
	EventClass ** AskedItems = reinterpret_cast<EventClass **>(1);
	bool Allow = true;
};

void TestGetItem()
{
	HSVColor block[3] = {{1, 2, 3}, {4, 5, 6}, {7, 8, 9}};
	VectorClass<HSVColor> list(3, block);
	Check("GetItem: the second colour", Same(list.VectorClass<HSVColor>::GetItem(1), 4, 5, 6));
	Check("GetItem: the last colour", Same(list.VectorClass<HSVColor>::GetItem(2), 7, 8, 9));
	// The DynamicVectorClass vtable's slot 6 is the same function.
	DynamicVectorClass<HSVColor> dynamic(3, block);
	VectorClass<HSVColor> const & base = dynamic;
	Check("GetItem: through the dynamic vtable", Same(base.GetItem(0), 1, 2, 3));
	list.Items = nullptr;
	dynamic.Items = nullptr;
}

void TestVectorSetCapacity()
{
	// 0: slot 3, true, nothing else touched.
	{
		ClearSpy spy;
		spy.Capacity = 4;
		spy.IsInitialized = false;
		spy.NewCapacity = 9;
		Check("vector 0: true", spy.VectorClass<HSVColor>::SetCapacity(0, nullptr));
		Check("vector 0: cleared through slot 3", spy.Cleared == 1 && spy.Capacity == 9);
		Check("vector 0: the flag untouched", !spy.IsInitialized);
		spy.Capacity = 0;
	}
	// Growing into the caller's buffer: it is made zero first, the two old
	// colours copied over, the third left zero; the old block was owned.
	{
		VectorClass<HSVColor> list(0, nullptr);
		list.Items = static_cast<HSVColor *>(::operator new(2 * sizeof(HSVColor)));
		list.Items[0] = HSVColor{1, 2, 3};
		list.Items[1] = HSVColor{4, 5, 6};
		list.Capacity = 2;
		list.IsAllocated = true;
		list.IsInitialized = false;
		HSVColor buffer[3] = {{9, 9, 9}, {9, 9, 9}, {9, 9, 9}};
		Check("vector grow: true", list.VectorClass<HSVColor>::SetCapacity(3, buffer));
		Check("vector grow: the caller's buffer used", list.Items == buffer && list.Capacity == 3);
		Check("vector grow: the old colours copied", Same(buffer[0], 1, 2, 3) && Same(buffer[1], 4, 5, 6));
		Check("vector grow: the rest made zero", Same(buffer[2], 0, 0, 0));
		Check("vector grow: not owned, initialized", !list.IsAllocated && list.IsInitialized);
		list.Items = nullptr;
		list.Capacity = 0;
	}
	// Shrinking an unowned list into a new block: one colour copied, the
	// old storage left as it was, the new block owned.
	{
		HSVColor old[3] = {{1, 2, 3}, {4, 5, 6}, {7, 8, 9}};
		VectorClass<HSVColor> list(3, old);
		Check("vector shrink: true", list.VectorClass<HSVColor>::SetCapacity(1, nullptr));
		Check("vector shrink: a new block", list.Items != old && list.Items != nullptr && list.Capacity == 1);
		Check("vector shrink: one colour copied", Same(list.Items[0], 1, 2, 3));
		Check("vector shrink: the old storage kept", Same(old[1], 4, 5, 6) && Same(old[2], 7, 8, 9));
		Check("vector shrink: owned", list.IsAllocated);
	}
	// An empty list given a buffer: every element made zero.
	{
		VectorClass<HSVColor> list(0, nullptr);
		HSVColor buffer[2] = {{5, 5, 5}, {6, 6, 6}};
		Check("vector empty: true", list.VectorClass<HSVColor>::SetCapacity(2, buffer));
		Check("vector empty: all zero", Same(buffer[0], 0, 0, 0) && Same(buffer[1], 0, 0, 0)
			&& list.Items == buffer && list.Capacity == 2 && !list.IsAllocated);
		list.Items = nullptr;
		list.Capacity = 0;
	}
}

void TestDynamicSetCapacity()
{
	// 0: slot 3, then the count cut to whatever capacity the clear left.
	{
		DynamicClearSpy spy;
		spy.Capacity = 5;
		spy.Count = 3;
		spy.NewCapacity = 1;
		Check("dynamic 0: true", spy.DynamicVectorClass<HSVColor>::SetCapacity(0, nullptr));
		Check("dynamic 0: cleared through slot 3", spy.Cleared == 1);
		Check("dynamic 0: the count cut after the clear", spy.Count == 1);
		spy.Capacity = 0;
		spy.Count = 0;
	}
	// Shrinking into the caller's buffer: zero first, two colours copied,
	// the count cut to two.
	{
		DynamicVectorClass<HSVColor> list(0, nullptr);
		HSVColor old[3] = {{1, 2, 3}, {4, 5, 6}, {7, 8, 9}};
		list.Items = old;
		list.Capacity = 3;
		list.Count = 3;
		list.IsAllocated = false;
		HSVColor buffer[2] = {{9, 9, 9}, {9, 9, 9}};
		Check("dynamic shrink: true", list.DynamicVectorClass<HSVColor>::SetCapacity(2, buffer));
		Check("dynamic shrink: copied", list.Items == buffer && Same(buffer[0], 1, 2, 3) && Same(buffer[1], 4, 5, 6));
		Check("dynamic shrink: count cut", list.Count == 2 && list.Capacity == 2);
		list.Items = nullptr;
		list.Capacity = 0;
		list.Count = 0;
	}
	// Growing into the caller's buffer: the new elements zero, the count
	// kept.
	{
		DynamicVectorClass<HSVColor> list(0, nullptr);
		HSVColor old[1] = {{1, 2, 3}};
		list.Items = old;
		list.Capacity = 1;
		list.Count = 1;
		list.IsInitialized = false;
		HSVColor buffer[4] = {{9, 9, 9}, {9, 9, 9}, {9, 9, 9}, {9, 9, 9}};
		Check("dynamic grow: true", list.DynamicVectorClass<HSVColor>::SetCapacity(4, buffer));
		Check("dynamic grow: copied, the rest zero", Same(buffer[0], 1, 2, 3) && Same(buffer[1], 0, 0, 0)
			&& Same(buffer[2], 0, 0, 0) && Same(buffer[3], 0, 0, 0));
		Check("dynamic grow: count kept, flags", list.Count == 1 && list.Capacity == 4 && !list.IsAllocated
			&& list.IsInitialized);
		list.Items = nullptr;
		list.Capacity = 0;
		list.Count = 0;
	}
}

void TestAddItem()
{
	EventClass * const a = reinterpret_cast<EventClass *>(0x100);
	EventClass * const b = reinterpret_cast<EventClass *>(0x200);
	EventClass * storage[2] = {};

	// Room: stored at Count, no growth asked.
	{
		GrowSpy list;
		list.Items = storage;
		list.Capacity = 2;
		list.Count = 0;
		Check("add room: true", list.DynamicVectorClass<EventClass *>::AddItem(a));
		Check("add room: stored", storage[0] == a && list.Count == 1 && list.Asked == 0);
		list.Items = nullptr;
		list.Capacity = 0;
	}
	// Full on a caller's buffer: false, nothing asked.
	{
		GrowSpy list;
		list.Items = storage;
		list.Capacity = 2;
		list.Count = 2;
		list.IsAllocated = false;
		list.CapacityIncrement = 10;
		Check("add caller's buffer full: false", !list.DynamicVectorClass<EventClass *>::AddItem(b));
		Check("add caller's buffer full: no growth", list.Asked == 0 && list.Count == 2);
		list.Items = nullptr;
		list.Capacity = 0;
	}
	// No storage at all: grows by the increment through slot 2.
	{
		GrowSpy list;
		list.CapacityIncrement = 3;
		Check("add empty: true", list.DynamicVectorClass<EventClass *>::AddItem(b));
		Check("add empty: slot 2 with 0 + 3 and no buffer", list.Asked == 1 && list.AskedCapacity == 3
			&& list.AskedItems == nullptr);
		Check("add empty: stored", list.Count == 1 && list.Items != nullptr && list.Items[0] == b);
	}
	// Owned and full with no increment: false.
	{
		GrowSpy list;
		list.CapacityIncrement = 1;
		list.DynamicVectorClass<EventClass *>::AddItem(a);
		list.CapacityIncrement = 0;
		int const asked = list.Asked;
		Check("add no increment: false", !list.DynamicVectorClass<EventClass *>::AddItem(b));
		Check("add no increment: no growth", list.Asked == asked && list.Count == 1);
	}
	// Owned and full, the growth refused: false, nothing stored.
	{
		GrowSpy list;
		list.CapacityIncrement = 1;
		list.DynamicVectorClass<EventClass *>::AddItem(a);
		list.CapacityIncrement = 4;
		list.Allow = false;
		Check("add refused: false", !list.DynamicVectorClass<EventClass *>::AddItem(b));
		Check("add refused: asked for 1 + 4", list.AskedCapacity == 5 && list.Count == 1 && list.Capacity == 1);
	}
}

} // namespace

int main()
{
	TestGetItem();
	TestVectorSetCapacity();
	TestDynamicSetCapacity();
	TestAddItem();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
