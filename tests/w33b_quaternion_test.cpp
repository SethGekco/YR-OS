// Wave 33b: Quaternion's x87 arithmetic, as tools/oracle/match found the
// executable does it. FromAxis sums the squared length in double from Z
// down (X X last), normalizes only when that length is ordered and not 0,
// and halves the angle in double; Slerp sums the dot product in double
// (W W first), tests it with unordered compares, and builds each part as
// to * wB + from * wA, stored once. Multiply, Divide, Scale and Trackball
// were already in the original's order: what changed under them is the
// shared FPU::Chop_* helpers (runtime/fpu.cpp), which now answer two NaN
// operands with the x87's choice (the larger significand), keep a NaN
// subtrahend's sign (fsub, not fadd of the negation), and keep exact
// infinities in round to nearest. Every answer below is the executable's
// own (tools/oracle/match cases_w33bvectors.cpp checks the same inputs
// against it), for inputs where the earlier conversion answered otherwise.
//
// VERIFIES 0x645CD0
// VERIFIES 0x645ED0
// VERIFIES 0x646040
// VERIFIES 0x646160
// VERIFIES 0x646480
// VERIFIES 0x646590
#include "core/basicstructures.h"
#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "graphics/quaternion.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string_view>

namespace {

// One function's inputs and the executable's answer, as raw words (the
// floats' bits, NaN payloads included).
struct Vector
{
	char const * Name;
	unsigned Address;
	std::uint32_t In[24];
	int InCount;
	std::uint32_t Out[12];
	int OutCount;
};

float F(std::uint32_t const * in, int at)
{
	float value;
	std::memcpy(&value, in + at, sizeof value);
	return value;
}
Vector3D<float> V(std::uint32_t const * in, int at)
{
	Vector3D<float> value;
	std::memcpy(&value, in + at, sizeof value);
	return value;
}
Quaternion Q(std::uint32_t const * in, int at)
{
	Quaternion value;
	std::memcpy(&value, in + at, sizeof value);
	return value;
}
Matrix3D M(std::uint32_t const * in, int at)
{
	Matrix3D value;
	std::memcpy(&value, in + at, sizeof value);
	return value;
}
template<class T>
void Put(std::uint32_t * out, T const & value)
{
	std::memcpy(out, &value, sizeof value);
}

Vector const Vectors[] = {
	{"FromAxis", 0x646480, {0x429576b8, 0x3ed51e98, 0xc23c3a88, 0xbe2a54ae}, 4, {0xbd8f650e, 0xb9cc773b, 0x3d3495e9, 0x3f7f1f49}, 4},
	{"FromAxis", 0x646480, {0x423303e9, 0x7f800000, 0xc18aab33, 0x429ba9ff}, 4, {0x2227f0e9, 0x7f800000, 0xa1821727, 0x3eb1491e}, 4},
	{"Slerp", 0x646590, {0x00000000, 0xbe34dcc6, 0x3e9ef9ec, 0x00000000, 0x3ebd6bf8, 0x3e99e478, 0xbf282b94, 0x3f158baf, 0x3f464474}, 9, {0x3ec1bb3e, 0x3e6fbbca, 0xbf0b02b2, 0x3f18f2b3}, 4},
	{"Slerp", 0x646590, {0xbf10185d, 0x3f40bf38, 0x3d9bc6ac, 0x7f800000, 0xbf149eef, 0xc2b64238, 0xbf5eb014, 0xc250fe1e, 0x3d2ac747}, 9, {0xbf1978ad, 0xc0a5f03e, 0x3c9d88ff, 0x7f800000}, 4},
	{"Multiply", 0x645ED0, {0x417b2e9e, 0x3f6f6470, 0xffffffff, 0x40496cf0, 0x3cccb2af, 0x3f5daaf9, 0x3e849ea2, 0xc1550a9b}, 8, {0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff}, 4},
	{"Divide", 0x646040, {0xc4e798ad, 0xffc00000, 0xbdb84583, 0x3f2adb42, 0x46c0148e, 0x00000000, 0x3d9bb753, 0xbf6752fc}, 8, {0xffc00000, 0xffc00000, 0xffc00000, 0xffc00000}, 4},
	{"Scale", 0x645CD0, {0xffffffff, 0x3f02a647, 0xbddd94a3, 0xbe8940b7, 0x7fc00000}, 5, {0xffffffff, 0x7fc00000, 0x7fc00000, 0x7fc00000}, 4},
	{"Trackball", 0x646160, {0xc6d7179e, 0xbf69cdfc, 0x00000000, 0x00000000, 0xbf72a1c7}, 5, {0xff800000, 0x7f800000, 0x80000000, 0x3ac90fd5}, 4},
	{"Trackball", 0x646160, {0xc235e7bc, 0x4688d6c3, 0x4244911c, 0xff800000, 0x3f72eb14}, 5, {0xff800000, 0x9aa58ff0, 0xff800000, 0x250d3000}, 4},
};

// The conversion on a vector's inputs.
void Ours(Vector const & vector, std::uint32_t * out)
{
	std::uint32_t const * const in = vector.In;
	std::string_view const name = vector.Name;
	if (name == "FromAxis") {
		Quaternion q{}; Vector3D<float> const axis = V(in, 0); Quaternion::FromAxis(&q, axis, F(in, 3)); Put(out, q);
	} else if (name == "Slerp") {
		Quaternion q{}; Quaternion const a = Q(in, 0), b = Q(in, 4); Quaternion::Slerp(&q, a, b, F(in, 8)); Put(out, q);
	} else if (name == "Multiply") {
		Quaternion q{}; Quaternion const a = Q(in, 0), b = Q(in, 4); Quaternion::Multiply(&q, &a, &b); Put(out, q);
	} else if (name == "Divide") {
		Quaternion q{}; Quaternion const a = Q(in, 0), b = Q(in, 4); Quaternion::Divide(&q, &a, &b); Put(out, q);
	} else if (name == "Scale") {
		Quaternion q = Q(in, 0); q.Scale(F(in, 4)); Put(out, q);
	} else if (name == "Trackball") {
		Quaternion q{}; Quaternion::Trackball(&q, F(in, 0), F(in, 1), F(in, 2), F(in, 3), F(in, 4)); Put(out, q);
	}
}

} // namespace

int main()
{
	int failures = 0;
	for (Vector const & vector : Vectors) {
		std::uint32_t got[12] = {};
		Ours(vector, got);
		for (int i = 0; i < vector.OutCount; ++i) {
			if (got[i] != vector.Out[i]) {
				std::printf("FAIL %s (0x%X): word %d is 0x%08x, the executable's 0x%08x\n", vector.Name, vector.Address, i,
					static_cast<unsigned>(got[i]), static_cast<unsigned>(vector.Out[i]));
				++failures;
			}
		}
	}
	if (failures == 0)
		std::printf("w33b_quaternion: all %d passed\n", static_cast<int>(sizeof Vectors / sizeof Vectors[0]));
	return failures ? 1 : 0;
}
