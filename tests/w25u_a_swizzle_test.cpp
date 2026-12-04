// The swizzle manager's sort comparator 0x6CF320 (wave 25b, the code
// between the functions: ResolvePointers pushes it to qsort as an
// immediate, so no call names it), through ResolvePointers: requests and
// announcements made in scrambled orders resolve only when both lists are
// sorted by id. Expected values by hand from the pseudocode.
// VERIFIES 0x6CF320
#include "swizzle/swizzlemanagerclass.h"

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
	SwizzleManagerClass manager;
	int objects[5] = {1, 2, 3, 4, 5};
	// Saved pointers: the ids 0x5000, 0x1000, 0x4000, 0x2000, 0x3000 and
	// 0x1000 again, requested in that order.
	void * saved[6] = {
		reinterpret_cast<void *>(0x5000), reinterpret_cast<void *>(0x1000), reinterpret_cast<void *>(0x4000),
		reinterpret_cast<void *>(0x2000), reinterpret_cast<void *>(0x3000), reinterpret_cast<void *>(0x1000)};
	for (void *& pointer : saved) {
		manager.Swizzle(&pointer);
	}
	Check("requests recorded", manager.Swizzles_Old.Count == 6 && saved[0] == nullptr);
	// Announced in another order: 0x3000, 0x5000, 0x1000, 0x2000, 0x4000.
	manager.Here_I_Am(0x3000, &objects[2]);
	manager.Here_I_Am(0x5000, &objects[4]);
	manager.Here_I_Am(0x1000, &objects[0]);
	manager.Here_I_Am(0x2000, &objects[1]);
	manager.Here_I_Am(0x4000, &objects[3]);
	Check("reset", manager.Reset() == SwizzleManagerClass::S_OK_);
	Check("every pointer resolved after the sort", saved[0] == &objects[4] && saved[1] == &objects[0]
		&& saved[2] == &objects[3] && saved[3] == &objects[1] && saved[4] == &objects[2] && saved[5] == &objects[0]);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w25u_a_swizzle: all checks passed\n");
	return 0;
}
