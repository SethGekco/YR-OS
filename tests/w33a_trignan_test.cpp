// Wave 33a: the atan family given a NaN, as tools/oracle/match found the
// executable answers it (each value below is the executable's own answer
// under Wine, 2026-12-07). Its sign and zero tests are x87 compares, where
// a NaN is "unordered" and sets both the below and the equal flags: atan
// and atanf give -0, atan2 and atan2f take an x of NaN as zero (+-pi/2 by
// y's sign, 0 when y is zero or NaN too) and a y of NaN as negative.
//
// VERIFIES 0x4CADE0
// VERIFIES 0x4CAE30
// VERIFIES 0x4CB3D0
// VERIFIES 0x4CB480
#include "runtime/math.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>

namespace {

int failures = 0;

std::uint64_t Bits(double value)
{
	std::uint64_t bits;
	std::memcpy(&bits, &value, sizeof bits);
	return bits;
}

void Check(char const * what, double got, std::uint64_t want)
{
	if (Bits(got) != want) {
		std::printf("FAIL %s: got %.17g (0x%016llx), want 0x%016llx\n", what, got,
			static_cast<unsigned long long>(Bits(got)), static_cast<unsigned long long>(want));
		++failures;
	}
}

} // namespace

int main()
{
	double const nan = std::numeric_limits<double>::quiet_NaN();
	double indefinite; // the x87's own NaN (0/0): negative, quiet
	std::uint64_t const indefiniteBits = 0xFFF8000000000000ull;
	std::memcpy(&indefinite, &indefiniteBits, sizeof indefinite);
	std::uint64_t const minusZero = 0x8000000000000000ull, zero = 0;
	std::uint64_t const halfPi = 0x3FF921FB60000000ull, minusHalfPi = 0xBFF921FB60000000ull; // as floats

	Check("atan(NaN)", Math::atan(nan), minusZero);
	Check("atan(indefinite)", Math::atan(indefinite), minusZero);
	Check("atanf(NaN)", Math::atanf(static_cast<float>(nan)), minusZero);

	Check("atan2(-1.82, NaN)", Math::atan2(-1.8215200403848666, nan), minusHalfPi);
	Check("atan2(3, NaN)", Math::atan2(3.0, indefinite), halfPi);
	Check("atan2(0, NaN)", Math::atan2(0.0, nan), zero);
	Check("atan2(NaN, NaN)", Math::atan2(nan, nan), zero);
	Check("atan2(NaN, 77.5)", Math::atan2(nan, 77.5342178), minusZero);
	Check("atan2f(-1.82, NaN)", Math::atan2f(-1.82152f, static_cast<float>(nan)), minusHalfPi);
	Check("atan2f(NaN, 77.5)", Math::atan2f(static_cast<float>(nan), 77.5342178f), minusZero);
	// pi minus the table's zero, then negated for the NaN y.
	Check("atan2f(NaN, -0.815)", Math::atan2f(static_cast<float>(nan), -0.815396845f), 0xC00921FB54442D18ull);

	// Numbers still go the ordinary way.
	Check("atan2(0, 1)", Math::atan2(0.0, 1.0), zero);
	Check("atan2(1, 0)", Math::atan2(1.0, 0.0), halfPi);
	Check("atan2(-1, 0)", Math::atan2(-1.0, 0.0), minusHalfPi);

	if (failures == 0)
		std::printf("w33a_trignan: all passed\n");
	return failures ? 1 : 0;
}
