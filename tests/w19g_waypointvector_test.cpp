// VectorClass<WaypointClass>'s constructor (wave 19g).
// VERIFIES 0x764760
// Expected values by hand from the pseudocode: nothing for capacity 0; a
// caller's buffer built all zero and kept, not owned; otherwise a new
// block built all zero and owned. The vector's flags: IsInitialized set
// in every case.
#include "map/waypointpathclass.h"
#include "runtime/fixes.h"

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

bool AllZero(WaypointClass const * items, int count)
{
	for (int i = 0; i < count; ++i) {
		if (items[i].X != 0 || items[i].Y != 0 || items[i].Unknown_08 != 0) {
			return false;
		}
	}
	return true;
}

} // namespace

int main()
{
	{
		VectorClass<WaypointClass> empty(0, nullptr);
		Check("empty: no storage", empty.Items == nullptr && empty.Capacity == 0 && empty.IsInitialized
			&& !empty.IsAllocated);
	}
	if constexpr (Fixes::Enabled) {
		// FIX WaypointBufferCookie: by default the count goes in the
		// caller's first 4 bytes and the elements after it (checked in
		// w16u_waypointcap_test).
		WaypointClass buffer[3] = {{1, 2, 3}, {4, 5, 6}, {7, 8, 9}};
		VectorClass<WaypointClass> lent(3, buffer);
		Check("buffer: kept, built all zero, not owned", lent.Items == buffer && lent.Capacity == 3
			&& lent.IsInitialized && !lent.IsAllocated && AllZero(buffer, 3));
	}
	{
		VectorClass<WaypointClass> owned(4, nullptr);
		Check("new block: built all zero, owned", owned.Items != nullptr && owned.Capacity == 4
			&& owned.IsInitialized && owned.IsAllocated && AllZero(owned.Items, 4));
	}
	{
		// Through DynamicVectorClass's default constructor: nothing.
		DynamicVectorClass<WaypointClass> list;
		Check("dynamic default: empty", list.Items == nullptr && list.Capacity == 0 && list.Count == 0
			&& list.CapacityIncrement == 10);
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
