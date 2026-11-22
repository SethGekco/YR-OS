// VERIFIES 0x645C50
// VERIFIES 0x645CD0
//
// Quaternion::Set and Quaternion::Scale (wave 22u, fork B2): the four
// parts stored as given; each part times the factor, the exact x87
// product chopped to float on the store. Expected values from a small
// Python model (exact rational product, truncated toward zero to the
// float32 below it): 3 x 0.1f is 0x3E999999 chopped (0x3E99999A to
// nearest), -0.1f gives 0xBE999999, 1.5 gives 4.5 and 0.7f 0x40066666.
#include "graphics/quaternion.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::uint32_t Bits(float value)
{
	std::uint32_t bits = 0;
	std::memcpy(&bits, &value, sizeof bits);
	return bits;
}

} // namespace

int main()
{
	Quaternion q(9.0f, 9.0f, 9.0f, 9.0f);
	q.Set(1.5f, -2.0f, 3.25f, 4.0f);
	Check("set: the four parts", q.X == 1.5f && q.Y == -2.0f && q.Z == 3.25f && q.W == 4.0f);
	q.Set(0.1f, -0.1f, 1.5f, 0.7f);
	q.Scale(3.0f);
	Check("scale: X chopped", Bits(q.X) == 0x3E999999u);
	Check("scale: Y chopped toward zero", Bits(q.Y) == 0xBE999999u);
	Check("scale: Z exact", q.Z == 4.5f);
	Check("scale: W", Bits(q.W) == 0x40066666u);
	q.Set(1.0f, 2.0f, 3.0f, 4.0f);
	q.Scale(0.0f);
	Check("scale: by 0", q.X == 0.0f && q.Y == 0.0f && q.Z == 0.0f && q.W == 0.0f);
	if (failures == 0) {
		std::printf("w22u_b2_quaternion: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
