// The C runtime's random numbers (wave 22a foundation): rand (0x7CB4AA)
// and srand (0x7CB49D), MSVC's generator (state * 0x343FD + 0x269EC3,
// bits 16 to 30 answered). Expected values from a small Python model of
// the disassembly's two instructions (they are MSVC's well-known sequence
// for seed 1: 41, 18467, 6334, ...).
// VERIFIES 0x7CB4AA
// VERIFIES 0x7CB49D
#include "runtime/crtrand.h"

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
	// A thread starts at state 1.
	Check("start: 41", CRT_rand() == 41);
	Check("then 18467", CRT_rand() == 18467);
	// Seed 1 again: the same sequence.
	CRT_srand(1);
	int const ones[5] = {41, 18467, 6334, 26500, 19169};
	bool same = true;
	for (int value : ones) {
		same = same && CRT_rand() == value;
	}
	Check("seed 1", same);
	// Seed 0: state 0x269EC3 first, 38 (0x26); then 7719.
	CRT_srand(0);
	Check("seed 0", CRT_rand() == 38 && CRT_rand() == 7719);
	// A seed with its top bit set: the state wraps at 2^32; never above
	// 0x7FFF.
	CRT_srand(0xFFFFFFFFu);
	int const top = CRT_rand();
	Check("seed 0xFFFFFFFF", top == 35);
	bool inRange = true;
	for (int i = 0; i < 1000; ++i) {
		int const value = CRT_rand();
		inRange = inRange && value >= 0 && value <= 0x7FFF;
	}
	Check("0 to 0x7FFF", inRange);
	if (failures == 0) {
		std::printf("w22a crtrand: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
