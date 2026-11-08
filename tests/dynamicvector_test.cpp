// VERIFIES 0x477D20 and VERIFIES 0x42F7C0 (VectorClass<T>::Clear),
// VERIFIES 0x478720 (VectorClass<T>::operator=), VERIFIES 0x40BD00
// (VectorClass<T>::VectorClass), VERIFIES 0x477E10
// (DynamicVectorClass<T>::SetCapacity), VERIFIES 0x40B640
// (DynamicVectorClass<T>::Clear), VERIFIES 0x40BB90
// (DynamicVectorClass<T>::FindItemIndex), VERIFIES 0x477EC0 and
// VERIFIES 0x439030 (DynamicVectorClass<T>::AddItem). Expected states worked out by hand
// from the pseudocode's branches.
#include "runtime/vectorclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	// VectorClass::Clear on owned and on supplied storage
	{
		VectorClass<int> owned(4);
		Check("ctor allocates", owned.Items != nullptr && owned.IsAllocated && owned.Capacity == 4);
		owned.Clear();
		Check("clear frees", owned.Items == nullptr && !owned.IsAllocated && owned.Capacity == 0);

		int storage[3] = {1, 2, 3};
		VectorClass<int> supplied(3, storage);
		Check("ctor takes storage", supplied.Items == storage && !supplied.IsAllocated);
		supplied.Clear();
		Check("quirk: supplied storage stays pointed at", supplied.Items == storage && supplied.Capacity == 0 && !supplied.IsAllocated);
	}

	// operator=
	{
		VectorClass<int> source(3);
		source.Items[0] = 7;
		source.Items[1] = 8;
		source.Items[2] = 9;
		VectorClass<int> copy;
		copy = source;
		Check("copy has its own block", copy.Items != nullptr && copy.Items != source.Items && copy.IsAllocated);
		Check("copy has the capacity and values", copy.Capacity == 3 && copy.Items[0] == 7 && copy.Items[1] == 8 && copy.Items[2] == 9);
		int * before = copy.Items;
		copy = copy;
		Check("self assignment changes nothing", copy.Items == before && copy.Capacity == 3);
		VectorClass<int> empty;
		copy = empty;
		Check("copy of an empty vector", copy.Items == nullptr && copy.Capacity == 0 && !copy.IsAllocated);
	}

	// DynamicVectorClass: AddItem grows by the increment, FindItemIndex,
	// SetCapacity keeps and clamps, Clear drops the count.
	{
		DynamicVectorClass<int> v;
		Check("empty: not found", v.FindItemIndex(5) == -1);
		Check("add to empty grows", v.AddItem(5) && v.Capacity == 10 && v.Count == 1 && v.IsAllocated && v.Items[0] == 5);
		for (int i = 1; i <= 10; ++i) {
			v.AddItem(i * 100);
		}
		Check("eleven items grow to 20", v.Count == 11 && v.Capacity == 20 && v.Items[10] == 1000);
		Check("find first", v.FindItemIndex(5) == 0);
		Check("find last", v.FindItemIndex(1000) == 10);
		Check("find missing", v.FindItemIndex(42) == -1);
		Check("remove first", v.RemoveItem(0) && v.Count == 10 && v.Items[0] == 100);

		Check("shrink keeps the first items and clamps the count", v.SetCapacity(2) && v.Capacity == 2 && v.Count == 2 && v.Items[0] == 100 && v.Items[1] == 200);
		Check("add when full grows again", v.AddItem(300) && v.Capacity == 12 && v.Count == 3);

		v.CapacityIncrement = 0;
		v.SetCapacity(3);
		Check("no increment: full vector refuses", !v.AddItem(400) && v.Count == 3);
		v.CapacityIncrement = 10;

		Check("capacity 0 clears", v.SetCapacity(0) && v.Count == 0 && v.Capacity == 0 && v.Items == nullptr && !v.IsAllocated);

		int storage[3] = {0, 0, 0};
		Check("supplied storage is not owned", v.SetCapacity(3, storage) && v.Items == storage && !v.IsAllocated && v.Capacity == 3);
		v.AddItem(1);
		v.AddItem(2);
		v.AddItem(3);
		Check("fills the supplied storage", v.Count == 3 && storage[2] == 3);
		Check("quirk: full supplied storage cannot grow", !v.AddItem(4) && v.Count == 3);
		Check("grow from supplied storage copies", v.SetCapacity(5) && v.IsAllocated && v.Items != storage && v.Items[0] == 1 && v.Items[2] == 3 && v.Count == 3);

		v.Clear();
		Check("dynamic clear", v.Count == 0 && v.Capacity == 0 && v.Items == nullptr && !v.IsAllocated);
	}

	// A DynamicVectorClass assigned from a VectorClass drops its Count
	// through the virtual Clear.
	{
		DynamicVectorClass<int> target;
		target.AddItem(1);
		target.AddItem(2);
		VectorClass<int> source(1);
		source.Items[0] = 9;
		// The derived class's own (compiler-made) operator= hides the base
		// one in C++; the executable's function is VectorClass's.
		target.VectorClass<int>::operator=(source);
		Check("assignment clears the count", target.Count == 0 && target.Capacity == 1 && target.Items[0] == 9);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
