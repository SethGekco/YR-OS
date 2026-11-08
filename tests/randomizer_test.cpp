// VERIFIES 0x65C6D0 (Randomizer::Randomizer), VERIFIES 0x65C780
// (Randomizer::Random) and VERIFIES 0x65C7E0 (Randomizer::RandomRanged).
// Expected values come from a Python model of the pseudocode written
// step by step (32-bit wrap, arithmetic shifts, the two data tables).
#include "runtime/randomizer.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, long long got, long long want)
{
	if (got != want) {
		std::printf("FAIL %s: got %lld (0x%llx) want %lld (0x%llx)\n", what, got, got, want, want);
		++failures;
	}
}

} // namespace

int main()
{
	{
		Randomizer r(0);
		Check("seed 0 Next1", r.Next1, 0);
		Check("seed 0 Next2", r.Next2, 0x67);
		Check("seed 0 Disabled", r.Disabled, 0);
		Check("seed 0 Table[0]", r.Table[0], 0xad2eaa18u);
		Check("seed 0 Table[1]", r.Table[1], 0x667051bbu);
		Check("seed 0 Table[2]", r.Table[2], 0xbeb8385du);
		Check("seed 0 Table[3]", r.Table[3], 0x1293a6d6u);
		Check("seed 0 Table[4]", r.Table[4], 0x9a1c341du);
		Check("seed 0 Table[249]", r.Table[249], 0xd72e1536u);
		Check("seed 0 draw 1", static_cast<unsigned>(r.Random()), 0x49466cf3u);
		Check("seed 0 draw 2", static_cast<unsigned>(r.Random()), 0x6a2b5556u);
		Check("seed 0 draw 3", static_cast<unsigned>(r.Random()), 0x9089e025u);
		Check("seed 0 draw 4", static_cast<unsigned>(r.Random()), 0x9cefdb3bu);
		Check("seed 0 draw 5", static_cast<unsigned>(r.Random()), 0x06c7fb77u);
	}
	{
		Randomizer r(12345);
		Check("seed 12345 Table[0]", r.Table[0], 0xb5c0f4f8u);
		Check("seed 12345 Table[1]", r.Table[1], 0xad33d610u);
		Check("seed 12345 Table[2]", r.Table[2], 0xba1f05a5u);
		Check("seed 12345 draw 1", static_cast<unsigned>(r.Random()), 0xb199a861u);
		Check("seed 12345 draw 2", static_cast<unsigned>(r.Random()), 0x0b1f693au);
		Check("seed 12345 draw 3", static_cast<unsigned>(r.Random()), 0x6c0e0ff6u);
		Check("seed 12345 draw 4", static_cast<unsigned>(r.Random()), 0x9eeb6281u);
	}
	{
		Randomizer r(12345);
		int const want[8] = {2, 3, 2, 6, 4, 2, 6, 5};
		for (int i = 0; i < 8; ++i) {
			Check("ranged(1, 6)", r.RandomRanged(1, 6), want[i]);
		}
	}
	{
		Randomizer r(12345);
		int const want[4] = {97, 58, 1, 39};
		for (int i = 0; i < 4; ++i) {
			Check("ranged(100, 0) swaps its bounds", r.RandomRanged(100, 0), want[i]);
		}
	}
	{
		Randomizer r(12345);
		Check("ranged(-5, -5) draws nothing", r.RandomRanged(-5, -5), -5);
		Check("state untouched by equal bounds", r.Next1, 0);
		int const want[4] = {-9, -9, -3, -5};
		for (int i = 0; i < 4; ++i) {
			Check("ranged(-10, 10)", r.RandomRanged(-10, 10), want[i]);
		}
	}
	{
		// The indices wrap at 250: after 250 draws Next1 is back at 0 and Next2
		// at 103 (0x67 + 250 - 250).
		Randomizer r(7);
		for (int i = 0; i < 250; ++i) {
			r.Random();
		}
		Check("wrap Next1", r.Next1, 0);
		Check("wrap Next2", r.Next2, 103);
		Check("draw after wrap", static_cast<unsigned>(r.Random()), 0x68d666dau);
	}
	{
		Randomizer r(7);
		r.Disabled = true;
		Check("disabled Random", r.Random(), 0);
		Check("disabled ranged gives the minimum", r.RandomRanged(3, 9), 3);
		Check("disabled leaves the table alone", r.Next1, 0);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
