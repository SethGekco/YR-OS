// Wave 33b: Matrix3D::FromQuaternion and ToQuaternion, as
// tools/oracle/match found the executable does them. FromQuaternion keeps
// some products on the x87 and stores others as floats before reusing
// them (each element is Twice of a sum, 1 - Twice for the diagonal);
// ToQuaternion sums the trace in double and answers the identity when it
// is 0 or unordered, choosing the largest diagonal with unordered
// compares. Every answer below is the executable's own (tools/oracle/match
// cases_w33bvectors.cpp checks the same inputs against it), for inputs
// where the earlier conversion answered otherwise.
//
// VERIFIES 0x646730
// VERIFIES 0x646980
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
	{"FromQuaternion", 0x646980, {0xbefd5b8b, 0xbed57519, 0x3dc241e4, 0x3f41ab5f}, 4, {0x3f2266b8, 0x3e89c632, 0xbf39843e, 0x00000000, 0x3f0e5df4, 0x3efc0b70, 0x3f2b6c68, 0x00000000, 0x3f097419, 0xbf53ead3, 0x3e268bbc, 0x00000000}, 12},
	{"FromQuaternion", 0x646980, {0x3f2eb3d8, 0x7fc12345, 0xbebab36f, 0x4288ca9b}, 4, {0x7fc12345, 0x7fc12345, 0x7fc12345, 0x00000000, 0x7fc12345, 0xbe4a1a32, 0x7fc12345, 0x00000000, 0x7fc12345, 0x7fc12345, 0x7fc12345, 0x00000000}, 12},
	{"ToQuaternion", 0x646730, {0x3f2e9a1c, 0xbf0d77c2, 0x3ef5403d, 0x00000000, 0x3f01e9ff, 0x3f544a19, 0x3e6fb7b5, 0x44b7b595, 0x7fc00000, 0x3daad7d4, 0x3f5894d0, 0xc48d41f8}, 12, {0xbd286beb, 0x7fc00000, 0x3e941cf7, 0x3f6a8781}, 4},
};

// The conversion on a vector's inputs.
void Ours(Vector const & vector, std::uint32_t * out)
{
	std::uint32_t const * const in = vector.In;
	std::string_view const name = vector.Name;
	if (name == "FromQuaternion") {
		Matrix3D m{}; Quaternion const q = Q(in, 0); Matrix3D::FromQuaternion(&m, &q); Put(out, m);
	} else if (name == "ToQuaternion") {
		Quaternion q{}; Matrix3D const m = M(in, 0); Matrix3D::ToQuaternion(&q, &m); Put(out, q);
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
		std::printf("w33b_matrix3d: all %d passed\n", static_cast<int>(sizeof Vectors / sizeof Vectors[0]));
	return failures ? 1 : 0;
}
