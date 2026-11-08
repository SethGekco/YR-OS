#include "runtime/math.h"

#include <cstring>

namespace {

// floor(sqrt(n)) for a 64-bit value, computed exactly, bit by bit.
unsigned long long Integer_Sqrt(unsigned long long n)
{
	unsigned long long result = 0;
	unsigned long long bit = 1ull << 62;
	while (bit > n) {
		bit >>= 2;
	}
	while (bit != 0) {
		if (n >= result + bit) {
			n -= result + bit;
			result = (result >> 1) + bit;
		} else {
			result >>= 1;
		}
		bit >>= 2;
	}
	return result;
}

// The table at 0x8650BC: for index i the mantissa bits of sqrt(x), where x
// is 1 + i/8192 for i < 8192 and 2 * (1 + (i - 8192)/8192) above, each
// truncated to 23 bits. Checked entry for entry against the executable's
// 16,384 words (Python model, 0 mismatches); generated here instead of copied.
struct Table
{
	unsigned Entry[16384];

	Table()
	{
		for (unsigned i = 0; i < 16384; ++i) {
			unsigned long long x = (i < 8192)
				? (1ull << 23) + i * 1024ull
				: 2ull * ((1ull << 23) + (i - 8192) * 1024ull);
			Entry[i] = static_cast<unsigned>(Integer_Sqrt(x << 23) - (1ull << 23));
		}
	}
};

Table const & The_Table()
{
	static Table const table;
	return table;
}

} // namespace

// gamemd 0x4CAC40 Math::sqrt(double)
double Math::sqrt(double value)
{
	if (value == 0.0) {
		return 0.0; // also -0.0
	}
	if (value <= 0.0) {
		// Quirk: a negative argument is made positive, so sqrt(-16) is 4.
		// NaN compares false both times and goes through unchanged.
		value = -value;
	}

	// The game works on the single-precision bit pattern from here on.
	float const narrowed = static_cast<float>(value);
	unsigned bits;
	std::memcpy(&bits, &narrowed, sizeof(bits));

	unsigned mantissa = bits & 0x7FFFFF;
	unsigned const exponent = (bits >> 23) - 0x7F; // unbiased; the sign bit is clear here
	if ((exponent & 1) != 0) {
		// An odd exponent is folded into the mantissa (x = 2 * m * 2^(e-1)),
		// so the table's upper half serves it.
		mantissa |= 0x800000;
	}
	// The exponent is halved as a signed 16-bit value with an arithmetic
	// shift, which rounds odd negative exponents down; the folded mantissa
	// bit above makes up for it.
	int const halfExponent = static_cast<short>(static_cast<short>(exponent) >> 1);

	unsigned const result = The_Table().Entry[mantissa >> 10]
		+ static_cast<unsigned>((halfExponent + 0x7F) * 0x800000);
	float out;
	std::memcpy(&out, &result, sizeof(out));
	return out;
}
