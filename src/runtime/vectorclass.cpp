#include "runtime/vectorclass.h"

// The templates above are header-only; these instantiations put the
// converted members into the library so they compile with it.
template class VectorClass<void *>;
template class DynamicVectorClass<void *>;

// gamemd 0x49FB40 CounterClass::Clear()
void CounterClass::Clear()
{
	for (int i = 0; i < Capacity; ++i) {
		Items[i] = 0;
	}
	Total = 0;
}

// gamemd 0x49FAE0 CounterClass::GetItemCount(int)
int CounterClass::GetItemCount(int index)
{
	int count = Capacity;
	if (count <= index) {
		if (!SetCapacity(index + 10, nullptr)) { // slot 2
			return 0;
		}
		// The counts the growth added start at zero.
		for (; count < Capacity; ++count) {
			Items[count] = 0;
		}
	}
	// Unchecked below 0, as in the original.
	return Items[index];
}
