// VERIFIES 0x42FCB0 and VERIFIES 0x477BE0 (VectorClass<T>::VectorClass) and
// VERIFIES 0x45ADD0 (DynamicVectorClass<T>::RemoveItem). Expected states
// worked out by hand from the pseudocode.
#include "runtime/vectorclass.h"

#include <cstdio>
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

} // namespace

int main()
{
	{
		VectorClass<int> empty(0);
		Check("empty: no items", empty.Items == nullptr && empty.Capacity == 0);
		Check("empty: flags", empty.IsInitialized && !empty.IsAllocated);
	}
	{
		int storage[3] = {1, 2, 3};
		VectorClass<int> borrowed(3, storage);
		Check("borrowed: uses the given block", borrowed.Items == storage && borrowed.Capacity == 3);
		Check("borrowed: not owned", borrowed.IsInitialized && !borrowed.IsAllocated);
	}
	{
		VectorClass<int> owned(4);
		Check("owned: allocated", owned.Items != nullptr && owned.Capacity == 4);
		Check("owned: flags", owned.IsInitialized && owned.IsAllocated);
		::operator delete(owned.Items); // the destructor is not converted yet
		owned.Items = nullptr;
	}
	{
		int storage[6] = {10, 11, 12, 13, 14, 15};
		DynamicVectorClass<int> v;
		v.Items = storage;
		v.Capacity = 6;
		v.Count = 5;

		Check("remove in the middle", v.RemoveItem(1));
		Check("count after remove", v.Count == 4);
		Check("items shifted", storage[0] == 10 && storage[1] == 12 && storage[2] == 13 && storage[3] == 14);
		Check("slot past the end untouched", storage[4] == 14);

		Check("remove at count fails", !v.RemoveItem(4));
		Check("count unchanged", v.Count == 4);

		Check("remove last", v.RemoveItem(3));
		Check("count after removing last", v.Count == 3);
		Check("no shift when removing last", storage[2] == 13 && storage[3] == 14);

		Check("remove from empty fails", !DynamicVectorClass<int>().RemoveItem(0));
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
