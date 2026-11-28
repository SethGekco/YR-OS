// VERIFIES 0x4CAC40 (Math::sqrt). Expected bit patterns come from a Python
// model of the pseudocode over the executable's table (the table itself was
// checked entry for entry against re/gamemd-spawn.exe).
#include "runtime/math.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

unsigned Bits(float value)
{
	unsigned bits;
	std::memcpy(&bits, &value, sizeof(bits));
	return bits;
}

void Check(char const * what, double input, unsigned want)
{
	unsigned const got = Bits(static_cast<float>(Math::sqrt(input)));
	if (got != want) {
		std::printf("FAIL %s: sqrt(%g) got %08x want %08x\n", what, input, got, want);
		++failures;
	}
}

} // namespace

int main()
{
	Check("zero", 0.0, 0x00000000u);
	Check("negative zero", -0.0, 0x00000000u);
	Check("one", 1.0, 0x3f800000u);
	Check("four", 4.0, 0x40000000u);
	Check("nine", 9.0, 0x40400000u);
	Check("two", 2.0, 0x3fb504f3u);
	Check("three", 3.0, 0x3fddb3d7u);
	Check("quarter (odd exponent)", 0.25, 0x3f000000u);
	Check("half (odd exponent)", 0.5, 0x3f3504f3u);
	Check("hundred", 100.0, 0x41200000u);
	Check("million", 1000000.0, 0x447a0000u);
	Check("65536", 65536.0, 0x43800000u);
	Check("negative gives root of magnitude", -16.0, 0x40800000u);
	// The argument is stored to a float under the control word 0x0E7F
	// (fstp DWORD at 0x4CAC6D chops): rounding to nearest would carry into
	// the table index and give 0x40fe2445 (7.94192743).
	Check("chopped narrowing", 63.074217054629557, 0x40fe2242u);
	// fcom + `test ah, 0x40`: unordered sets C3, so NaN answers 0.
	Check("NaN gives zero", std::nan(""), 0x00000000u);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
