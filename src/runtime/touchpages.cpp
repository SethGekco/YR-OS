#include "runtime/touchpages.h"

#include <cstdint>

// gamemd 0x777160 Touch_Pages(void const *, int) (?)
int Touch_Pages(void const * base, int size)
{
	int const inPage = static_cast<int>(reinterpret_cast<std::uintptr_t>(base) & 0xFFF);
	int rest = size - inPage;
	// Quirk kept: the offset added, not taken off.
	signed char const volatile * const start = static_cast<signed char const volatile *>(base) + inPage;
	if (rest < 1) {
		return 0;
	}
	rest -= rest & 0xFFF;
	if (rest < 1) {
		return 0;
	}
	int sum = 0;
	int offset = 0x10000;
	if (rest <= offset) {
		return sum;
	}
	do {
		int const high = start[offset]; // movsx
		int const low = start[offset - 0x10000];
		sum = high + sum + low;
		offset += 0x1000;
	} while (offset < rest);
	return sum;
}
