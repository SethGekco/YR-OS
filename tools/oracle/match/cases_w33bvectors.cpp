// The inputs of tests/w33b_quaternion_test.cpp, w33b_matrix3d_test.cpp and
// w33b_matrix3dmath_test.cpp against the executable: each test's answer
// must be the executable's (and the conversion's, in either rounding
// mode). The tables are copies of the tests' own; change both together.
#include "match.h"

#include <string_view>

#include "core/basicstructures.h"
#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "graphics/quaternion.h"

using Match::Fastcall;
using Match::Thiscall;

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
	{"FromQuaternion", 0x646980, {0xbefd5b8b, 0xbed57519, 0x3dc241e4, 0x3f41ab5f}, 4, {0x3f2266b8, 0x3e89c632, 0xbf39843e, 0x00000000, 0x3f0e5df4, 0x3efc0b70, 0x3f2b6c68, 0x00000000, 0x3f097419, 0xbf53ead3, 0x3e268bbc, 0x00000000}, 12},
	{"FromQuaternion", 0x646980, {0x3f2eb3d8, 0x7fc12345, 0xbebab36f, 0x4288ca9b}, 4, {0x7fc12345, 0x7fc12345, 0x7fc12345, 0x00000000, 0x7fc12345, 0xbe4a1a32, 0x7fc12345, 0x00000000, 0x7fc12345, 0x7fc12345, 0x7fc12345, 0x00000000}, 12},
	{"ToQuaternion", 0x646730, {0x3f2e9a1c, 0xbf0d77c2, 0x3ef5403d, 0x00000000, 0x3f01e9ff, 0x3f544a19, 0x3e6fb7b5, 0x44b7b595, 0x7fc00000, 0x3daad7d4, 0x3f5894d0, 0xc48d41f8}, 12, {0xbd286beb, 0x7fc00000, 0x3e941cf7, 0x3f6a8781}, 4},
	{"MakeZXZ", 0x5AE6F0, {0x3f538867, 0x80000000}, 2, {0x3f7fffff, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x3f7fffff, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x3f800000, 0x00000000}, 12},
	{"MakeZXZ", 0x5AE6F0, {0x3ef324b5, 0x7fc12345}, 2, {0x3f7fffff, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x3f7fffff, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x3f800000, 0x00000000}, 12},
	{"MakeAxisRotation", 0x5AE750, {0x3d579420, 0x3f3b266f, 0xbf1cac33, 0x3f32fcf5}, 4, {0x3f440ca1, 0x3ece5e26, 0x3eed1d0c, 0x00000000, 0xbec51d89, 0x3f64030e, 0xbe0e4960, 0x00000000, 0xbef4dbef, 0xbd91c6e7, 0x3f5a6647, 0x00000000}, 12},
	{"MakeAxisRotation", 0x5AE750, {0xbf28b296, 0x7f800000, 0x3db17e7a, 0x3f3553b0}, 4, {0x3f5d32ab, 0xff800000, 0x7f800000, 0x00000000, 0xff800000, 0xffc00000, 0x7f800000, 0x00000000, 0xff800000, 0x7f800000, 0x3f42f283, 0x00000000}, 12},
	{"Translate", 0x5AE890, {0xc04092fe, 0xbe00300c, 0xbeca24a5, 0xbea5cb75, 0xc16d948b, 0xc63faed4, 0x00000000, 0x80000000, 0xc002b83d, 0x3e1e5845, 0x40306f82, 0x80000000, 0xbee4f30d, 0xc192989c, 0xbe1dccb9}, 15, {0xc04092fe, 0xbe00300c, 0xbeca24a5, 0x405817e5, 0xc16d948b, 0xc63faed4, 0x00000000, 0x485b899b, 0xc002b83d, 0x3e1e5845, 0x40306f82, 0xc01615be}, 12},
	{"Translate", 0x5AE890, {0xbe951115, 0xc673be67, 0xbf32217b, 0x448fb780, 0xbf6e6209, 0xff800000, 0xbf23891e, 0x3e1379e3, 0xbe84066e, 0xc1c94733, 0x40133dc8, 0xbeaf88af, 0xc46ae0cf, 0x00000000, 0x3eedf671}, 15, {0xbe951115, 0xc673be67, 0xbf32217b, 0x44b1de47, 0xbf6e6209, 0xff800000, 0xbf23891e, 0xffc00000, 0xbe84066e, 0xc1c94733, 0x40133dc8, 0x4372fd99}, 12},
	{"TranslateVector", 0x5AE8F0, {0xbe473273, 0xbf355f6b, 0x3f141b05, 0xbd66f24d, 0xbf3f601c, 0xbe680d1c, 0x80000000, 0xc1933ce1, 0xc6509f52, 0xc280d627, 0xbecde66e, 0x00000000, 0xc2612500, 0xbf5f5669, 0x3f727349}, 15, {0xbe473273, 0xbf355f6b, 0x3f141b05, 0x4140f127, 0xbf3f601c, 0xbe680d1c, 0x80000000, 0x41bef645, 0xc6509f52, 0xc280d627, 0xbecde66e, 0x49377dab}, 12},
	{"TranslateVector", 0x5AE8F0, {0xbf16d92e, 0x3fb21802, 0x3e3ce9e7, 0xc58c0394, 0x7f800000, 0xc283d9be, 0xbe1a119d, 0xc031a50c, 0xbf707fca, 0xc6071947, 0xbc64db46, 0x41ebb3ad, 0xbf4408ee, 0x42bc35b2, 0x3f07c54c}, 15, {0xbf16d92e, 0x3fb21802, 0x3e3ce9e7, 0xc587e7b6, 0x7f800000, 0xc283d9be, 0xbe1a119d, 0xff800000, 0xbf707fca, 0xc6071947, 0xbc64db46, 0xc946a3e9}, 12},
	{"TranslateX", 0x5AE980, {0xc5345392, 0x00000000, 0xc2068aa6, 0x00000000, 0xbea5f964, 0xbf4c6eff, 0x4227d28d, 0x3eef1be9, 0x3f29ce4a, 0x80000000, 0xbedc7a58, 0xc20132e4, 0x4684f8e6}, 13, {0xc5345392, 0x00000000, 0xc2068aa6, 0xcc3b54d4, 0xbea5f964, 0xbf4c6eff, 0x4227d28d, 0xc5ac6830, 0x3f29ce4a, 0x80000000, 0xbedc7a58, 0x462fe5ba}, 12},
	{"TranslateX", 0x5AE980, {0xc29a6e72, 0x3f75d354, 0xc13bec67, 0xc6228edc, 0x3f04452f, 0x3e64a5aa, 0xbf8ff98b, 0xc27f7dcf, 0x80000000, 0x3f593e4d, 0x7fc12345, 0x3f69fd0c, 0x40161332}, 13, {0xc29a6e72, 0x3f75d354, 0xc13bec67, 0xc625631e, 0x3f04452f, 0x3e64a5aa, 0xbf8ff98b, 0xc27aa527, 0x80000000, 0x3f593e4d, 0x7fc12345, 0x3f69fd0c}, 12},
	{"TranslateY", 0x5AE9B0, {0xbe3cac61, 0x3b736d52, 0xbf7b9d82, 0x00000000, 0xbf559e73, 0xbf076ce6, 0x3e1e227d, 0x00000000, 0xbf04f581, 0x3f593e86, 0x3dcdf75c, 0x00000000, 0x412fbe5d}, 13, {0xbe3cac61, 0x3b736d52, 0xbf7b9d82, 0x3d271cbe, 0xbf559e73, 0xbf076ce6, 0x3e1e227d, 0xc0b9f04a, 0xbf04f581, 0x3f593e86, 0x3dcdf75c, 0x41152348}, 12},
	{"TranslateY", 0x5AE9B0, {0x3eb808b5, 0xbef86545, 0x3f5093ae, 0x3f6dd44d, 0x3f7d0855, 0x7fc12345, 0x7fc00000, 0x3e8e97c4, 0xc1a1a819, 0x42b9a6e0, 0xbe0399a0, 0xbf5758b3, 0xbeb27aad}, 13, {0x3eb808b5, 0xbef86545, 0x3f5093ae, 0x3f8c8fd4, 0x3f7d0855, 0x7fc12345, 0x7fc00000, 0x7fc12345, 0xc1a1a819, 0x42b9a6e0, 0xbe0399a0, 0xc204cc61}, 12},
	{"TranslateZ", 0x5AE9E0, {0xbf615c66, 0x3ef1888a, 0xbd4ccf5f, 0x00000000, 0xbeefbb22, 0xbf61878c, 0xbd8ba5ec, 0x00000000, 0xbd9c1832, 0xbd15f8cf, 0x3f7f154c, 0x452b04c5, 0x3dbf417b}, 13, {0xbf615c66, 0x3ef1888a, 0xbd4ccf5f, 0xbb99031a, 0xbeefbb22, 0xbf61878c, 0xbd8ba5ec, 0xbbd0a906, 0xbd9c1832, 0xbd15f8cf, 0x3f7f154c, 0x452b0642}, 12},
	{"TranslateZ", 0x5AE9E0, {0x3f70e6a8, 0x3f186585, 0xc1dd56f0, 0xc53dbc9d, 0xffc00000, 0xbefe9975, 0x3f192bf8, 0x46412732, 0xbe4965a2, 0xc64fc8db, 0x3f4ee77d, 0x41b1a9f8, 0xc292fe6c}, 13, {0x3f70e6a8, 0x3f186585, 0xc1dd56f0, 0xc47a9439, 0xffc00000, 0xbefe9975, 0x3f192bf8, 0x4640774b, 0xbe4965a2, 0xc64fc8db, 0x3f4ee77d, 0xc214c650}, 12},
	{"Scale1", 0x5AEA10, {0xbf641ecf, 0x3ea5cd9c, 0x3ea2c808, 0xc4b7dd4e, 0x3edddb83, 0x3ecc4365, 0x3f4ee1a9, 0x00000000, 0x3e0a18f3, 0x3f5b9e70, 0xbefddcf2, 0x00000000, 0x3f2abd7c}, 13, {0xbf18254e, 0x3e5d2a85, 0x3e5922a3, 0xc4b7dd4e, 0x3e93f7fb, 0x3e883bf1, 0x3f09fafb, 0x00000000, 0x3db83591, 0x3f1279c4, 0xbea9509f, 0x00000000}, 12},
	{"Scale1", 0x5AEA10, {0x3f2c73cd, 0x3f035a54, 0x3f38b00e, 0xbf6ee5ba, 0x45c71e78, 0x4229d667, 0x7fc12345, 0xbf5e45bd, 0xc67fadeb, 0x3f2bb916, 0xc6a7ec30, 0x45330543, 0xbeff4301}, 13, {0xbeabf47c, 0xbe82f95a, 0xbeb827b4, 0xbf6ee5ba, 0xc5468b77, 0xc1a95904, 0x7fc12345, 0xbf5e45bd, 0x45fef128, 0xbeab3a4f, 0x46277037, 0x45330543}, 12},
	{"ScaleX", 0x5AEAD0, {0x3da6ce74, 0xbf07d696, 0xbf57fbfa, 0x4484a70b, 0xbf7405bd, 0x3e52b964, 0xbe62c29c, 0x00000000, 0x3e950de7, 0x3f527f0b, 0xbefa6243, 0x00000000, 0x3f2a6c54}, 13, {0x3d5e175d, 0xbf07d696, 0xbf57fbfa, 0x4484a70b, 0xbf227311, 0x3e52b964, 0xbe62c29c, 0x00000000, 0x3e46749c, 0x3f527f0b, 0xbefa6243, 0x00000000}, 12},
	{"ScaleX", 0x5AEAD0, {0x3f41e7fc, 0x3e98f728, 0x3ee3c549, 0xbf7afe40, 0xc1e8030f, 0xbc68ae51, 0xc2893cba, 0x7fc00000, 0x3f1b7112, 0x41c99dfd, 0x401176b1, 0xbf6594c3, 0xbf5442b3}, 13, {0xbf20c6a2, 0x3e98f728, 0x3ee3c549, 0xbf7afe40, 0x41c05efb, 0xbc68ae51, 0xc2893cba, 0x7fc00000, 0xbf00e222, 0x41c99dfd, 0x401176b1, 0xbf6594c3}, 12},
	{"ScaleY", 0x5AEAF0, {0x3f713b52, 0xbea5d442, 0x3dad2551, 0x00000000, 0x3e3738e9, 0x3e8c3dc9, 0xbf71e938, 0x00000000, 0x3e90d89e, 0x3f67d3fe, 0x3ea1d28f, 0x00000000, 0xc281260a}, 13, {0x3f713b52, 0x41a75132, 0x3dad2551, 0x00000000, 0x3e3738e9, 0xc18d7ff1, 0xbf71e938, 0x00000000, 0x3e90d89e, 0xc269e88b, 0x3ea1d28f, 0x00000000}, 12},
	{"ScaleY", 0x5AEAF0, {0x3ec11ede, 0xc2841425, 0xbe675b91, 0x3e85049f, 0x3f73be53, 0x3f6c0388, 0x3e510563, 0x41c12955, 0xffc00000, 0xbe0ad0b2, 0xbf294f3b, 0x3f77e5ba, 0x41de60cd}, 13, {0x3ec11ede, 0xc4e576d2, 0xbe675b91, 0x3e85049f, 0x3f73be53, 0x41cd044e, 0x3e510563, 0x41c12955, 0xffc00000, 0xc0712aef, 0xbf294f3b, 0x3f77e5ba}, 12},
	{"ScaleZ", 0x5AEB20, {0xbf07697a, 0x3f16a45f, 0xbf1c8bb2, 0x44464234, 0x3f3638a3, 0x3f33329f, 0x3d6d18ab, 0x00000000, 0x3eec99db, 0xbecf2eb0, 0xbf4a03b7, 0xc52bfccf, 0xbf291d32}, 13, {0xbf07697a, 0x3f16a45f, 0x3eced425, 0x44464234, 0x3f3638a3, 0x3f33329f, 0xbd1ca052, 0x00000000, 0x3eec99db, 0xbecf2eb0, 0x3f05737d, 0xc52bfccf}, 12},
	{"ScaleZ", 0x5AEB20, {0x3f48e92e, 0xbf4028a8, 0xc2c2e43f, 0x40e33c9d, 0x3f1ebd8c, 0x3fc6bb9f, 0xc12b4e53, 0xff7fffff, 0x44344f28, 0xff800000, 0x3f510f0e, 0x3f1360ca, 0xbf025658}, 13, {0x3f48e92e, 0xbf4028a8, 0x42467347, 0x40e33c9d, 0x3f1ebd8c, 0x3fc6bb9f, 0x40ae6f1a, 0xff7fffff, 0x44344f28, 0xff800000, 0xbed4e050, 0x3f1360ca}, 12},
	{"Scale3", 0x5AEA70, {0xbf4a73e7, 0xbf1b507b, 0x3da52e9b, 0x44182880, 0xbd9a9ec8, 0x3e68f033, 0x3f7889c0, 0x4514bf05, 0xbf1b7bf3, 0x3f42fe26, 0xbe671e5d, 0x00000000, 0xbe88c00f, 0x3f1c7ada, 0x3f18e004}, 15, {0x3e584aeb, 0xbebddf27, 0x3d45486e, 0x44182880, 0x3ca530b4, 0x3e0e6227, 0x3f146b46, 0x4514bf05, 0x3e261cfe, 0x3eee60e4, 0xbe0a0445, 0x00000000}, 12},
	{"Scale3", 0x5AEA70, {0x7fc00000, 0x3f24c965, 0x46becc8f, 0xbd877921, 0xbeb2d9ad, 0xc6648f94, 0x3c66d853, 0xbf31e1da, 0x3e664c43, 0x3f28cd8e, 0x3e5b53b6, 0x4599e60f, 0x42bbc00a, 0xbf43501b, 0xc041c7fb}, 15, {0x7fc00000, 0xbefb71f0, 0xc7906d43, 0xbd877921, 0xc2032b2b, 0x462e60e2, 0xbd2ebd6b, 0xbf31e1da, 0x41a8e677, 0xbf00c965, 0xbf260571, 0x4599e60f}, 12},
	{"ShearYZ", 0x5AEB50, {0xbf55f1a6, 0x3e51bc98, 0xbf0270b1, 0x00000000, 0xbefce369, 0x3e0034e6, 0x3f5c461a, 0x44c2b63d, 0x3e75cace, 0x3f7883a8, 0xbb6342b1, 0x00000000, 0x3ed4c832, 0x3f72e4e5}, 14, {0xbf9df524, 0x3e51bc98, 0xbf0270b1, 0x00000000, 0x3ebfbf0b, 0x3e0034e6, 0x3f5c461a, 0x44c2b63d, 0x3f23e2c2, 0x3f7883a8, 0xbb6342b1, 0x00000000}, 12},
	{"ShearYZ", 0x5AEB50, {0xff800000, 0xbf740cf0, 0xbe94cf4b, 0x00000000, 0xbf5cef06, 0x3e5acc7a, 0xbeea5e8d, 0x00000000, 0x3eff39cf, 0x3e5a7a3f, 0xbf571965, 0x00000000, 0xbcff785f, 0x4281d1ea}, 14, {0xff800000, 0xbf740cf0, 0xbe94cf4b, 0x00000000, 0xc1f4a8c2, 0x3e5acc7a, 0xbeea5e8d, 0x00000000, 0xc25830b5, 0x3e5a7a3f, 0xbf571965, 0x00000000}, 12},
	{"ShearXY", 0x5AEBA0, {0xbeffc1e4, 0x42838f9b, 0x3f10df1c, 0xbf4216e6, 0xc273d9b8, 0xbf57ea68, 0x80000000, 0xbe9447b7, 0x3f2e9358, 0xbf7f877d, 0x3f4e20f0, 0xbcbe46ed, 0x3f32636c, 0x403730f0}, 14, {0xbeffc1e4, 0x42838f9b, 0x433c815f, 0xbf4216e6, 0xc273d9b8, 0xbf57ea68, 0xc2339433, 0xbe9447b7, 0x3f2e9358, 0xbf7f877d, 0xbfc9d1ce, 0xbcbe46ed}, 12},
	{"ShearXY", 0x5AEBA0, {0xc2021e7f, 0x3ec2f766, 0xc29987be, 0xc0788d41, 0xc27643d4, 0xc27e18b2, 0xbf1cffc6, 0x7f800000, 0x4046d968, 0xbe844296, 0x40152be4, 0xbf20ce5c, 0x80000000, 0xbee3b7a8}, 14, {0xc2021e7f, 0x3ec2f766, 0xc299de74, 0xc0788d41, 0xc27643d4, 0xc27e18b2, 0x41dd1e32, 0x7f800000, 0x4046d968, 0xbe844296, 0x401c8642, 0xbf20ce5c}, 12},
	{"ShearXZ", 0x5AEBF0, {0xbf1b821e, 0x80000000, 0xbee0a8c3, 0xbf661689, 0xc03047f7, 0xbd64176b, 0xbeda16bd, 0x42012b01, 0xbeb41fa3, 0xbe18d7b5, 0x3f75de9f, 0xbf13443d, 0x41903497, 0xbec04a06}, 14, {0xbf1b821e, 0xc12c8f47, 0xbee0a8c3, 0xbf661689, 0xc03047f7, 0xc2462e98, 0xbeda16bd, 0x42012b01, 0xbeb41fa3, 0xc0db3f37, 0x3f75de9f, 0xbf13443d}, 12},
	{"ShearXZ", 0x5AEBF0, {0x4689f969, 0x468b8e4a, 0x40499231, 0x411ee39c, 0x425ca1d9, 0xbde1c505, 0x3ed27451, 0x41df90cd, 0xbb7d0151, 0x42b94603, 0x460e4116, 0xffc00000, 0xbed976bd, 0x3dab1758}, 14, {0x4689f969, 0x4621e938, 0x40499231, 0x411ee39c, 0x425ca1d9, 0xc1bc06f8, 0x3ed27451, 0x41df90cd, 0xbb7d0151, 0x44554dc0, 0x460e4116, 0xffc00000}, 12},
	{"PreRotateX", 0x5AEC40, {0xbe1af0c7, 0x3f5b7f45, 0xbefbd889, 0x450252a3, 0x3df6c64e, 0x3f028909, 0x3f5a0c55, 0x00000000, 0x3f7b2a57, 0x3d8e8e73, 0xbe38cc5d, 0x00000000, 0xc0198196}, 13, {0xbe1af0c7, 0x3f5b7f45, 0xbefbd889, 0x450252a3, 0x3f133d92, 0xbea81c37, 0xbf3fcf47, 0x00000000, 0xbf4dce25, 0xbecae57a, 0xbee30dfb, 0x80000000}, 12},
	{"PreRotateX", 0x5AEC40, {0xbf713fef, 0x423cece1, 0x428a5e37, 0xc28721b3, 0x7fc00000, 0x41ff05d7, 0x3f2bc78f, 0xbe9bd78f, 0xc64163f6, 0x3f61a69d, 0xc2b71b1a, 0x3e72014a, 0x46bf2eff}, 13, {0xbf713fef, 0x423cece1, 0x428a5e37, 0xc28721b3, 0x7fc00000, 0x4035697a, 0xc2b6add1, 0x3e5e6fd9, 0x7fc00000, 0xc1fe1c48, 0xc0c9153f, 0x3ea2f7fd}, 12},
	{"PreRotateX", 0x5AEC40, {0x3f800000, 0x00000000, 0x00000000, 0x41200000, 0x00000000, 0x3f800000, 0x00000000, 0x41a00000, 0x00000000, 0x00000000, 0x3f800000, 0x41f00000, 0x3f000000}, 13, {0x3f800000, 0x00000000, 0x00000000, 0x41200000, 0x00000000, 0x3f60a6ce, 0xbef58034, 0x404aa143, 0x00000000, 0x3ef58034, 0x3f60a6ce, 0x420faa38}, 12},
	{"PreRotateY", 0x5AED50, {0xbd97c3ba, 0xbf473b11, 0xbf1fa27b, 0x00000000, 0xbdf179e1, 0x3f20b3d1, 0xbf44f9ea, 0x00000000, 0x3f7d8165, 0x3c8737d0, 0xbe0d9931, 0xc468f8cb, 0xbf31f076}, 13, {0xbf30e462, 0xbf1bbd39, 0xbec7e7a5, 0x44152c34, 0xbdf179e1, 0x3f20b3d1, 0xbf44f9ea, 0x00000000, 0x3f369381, 0xbef8a50d, 0xbf0167e5, 0xc432f367}, 12},
	{"PreRotateY", 0x5AED50, {0x7fc00000, 0xbe0a798c, 0xc0dc75f8, 0xc2a184bd, 0xc6c7f477, 0x7f800000, 0xbf60196e, 0xc5e58ee5, 0xbed03d31, 0xbbb43635, 0x3f267645, 0xbe781417, 0x3efab504}, 13, {0x7fc00000, 0xbdf9bded, 0xc0b8cec6, 0xc28eca7d, 0xc6c7f477, 0x7f800000, 0xbf60196e, 0xc5e58ee5, 0x7fc00000, 0x3d707949, 0x4073fbe1, 0x4216fc6e}, 12},
	{"PreRotateY", 0x5AED50, {0x3f800000, 0x00000000, 0x00000000, 0x41200000, 0x00000000, 0x3f800000, 0x00000000, 0x41a00000, 0x00000000, 0x00000000, 0x3f800000, 0x41f00000, 0x3f000000}, 13, {0x3f60a6ce, 0x00000000, 0x3ef58034, 0x41b94838, 0x00000000, 0x3f800000, 0x00000000, 0x41a00000, 0xbef58034, 0x00000000, 0x3f60a6ce, 0x41ac4059}, 12},
	{"PreRotateZ", 0x5AEE50, {0xbf1af669, 0x3e85f1d8, 0x3f40736a, 0xc51146b0, 0x3eab07ec, 0xbf461558, 0x3f09ca3f, 0xc44b78c1, 0x3f38f56e, 0x3f13b1d0, 0x3ec310a6, 0x45165d11, 0xc65fe7e0}, 13, {0xbd880843, 0x3f1b3ede, 0xbf4ad80e, 0x44d0ad6c, 0xbf302c72, 0x3f0c134f, 0x3ef3f2d8, 0xc4e2540d, 0x3f38f56e, 0x3f13b1d0, 0x3ec310a6, 0x45165d11}, 12},
	{"PreRotateZ", 0x5AEE50, {0x3ecfc0bc, 0x3f6d136d, 0xbf79acfc, 0x3f36d845, 0x41d15904, 0x3eae3fca, 0xc4a90313, 0xc1d043b5, 0x7fc00000, 0xbf4c38e6, 0x3f4bce54, 0x42bdc087, 0xbf0d4451}, 13, {0x4160e650, 0x3f779430, 0xc4314f90, 0xc1508042, 0x41b09cd8, 0xbe4803cb, 0xc48fe4b1, 0xc1b4626f, 0x7fc00000, 0xbf4c38e6, 0x3f4bce54, 0x42bdc087}, 12},
	{"PreRotateZ", 0x5AEE50, {0x3f800000, 0x00000000, 0x00000000, 0x41200000, 0x00000000, 0x3f800000, 0x00000000, 0x41a00000, 0x00000000, 0x00000000, 0x3f800000, 0x41f00000, 0x3f000000}, 13, {0x3f60a6ce, 0xbef58034, 0x00000000, 0xbf507dfc, 0x3ef58034, 0x3f60a6ce, 0x00000000, 0x41b2c448, 0x00000000, 0x00000000, 0x3f800000, 0x41f00000}, 12},
	{"RotateXA", 0x5AEF60, {0x3e9dbf58, 0x3ef15374, 0xbf538dfe, 0x00000000, 0xbf5d3470, 0x3f008834, 0xbd12960e, 0x00000000, 0x3ecbcc2a, 0x3f399f87, 0x3f0fdd0a, 0x42dfe1f7, 0xc2bdde54}, 13, {0x3e9dbf58, 0x3f634826, 0xbeaf04cc, 0x00000000, 0xbf5d3470, 0x3ed2adf2, 0x3e946e67, 0x00000000, 0x3ecbcc2a, 0x3e52ff56, 0x3f64d861, 0x42dfe1f7}, 12},
	{"RotateXA", 0x5AEF60, {0x425369c8, 0x3f19e373, 0x3eb8667a, 0x4295eb8b, 0xff800000, 0xc11e4801, 0xff7fffff, 0x46d9927e, 0x3f13be2b, 0xbf0160b7, 0xbf5fa9c4, 0xc292518c, 0xbf46ce42}, 13, {0x425369c8, 0x3e35698b, 0x3f2d913e, 0x4295eb8b, 0xff800000, 0x7f333497, 0xff36d0b1, 0x46d9927e, 0x3f13be2b, 0x3e805ad9, 0xbf7a4a3b, 0xc292518c}, 12},
	{"RotateYA", 0x5AF080, {0x3e4190d3, 0xbecbe9aa, 0x3f65c7dc, 0x00000000, 0x3f5aa60e, 0xbec4ca49, 0xbeb36985, 0x00000000, 0x3ef816cb, 0x3f55363f, 0x3e88f647, 0xc3a47a74, 0xc5c3b09f}, 13, {0xbf5027d5, 0xbecbe9aa, 0xbed95e0a, 0x00000000, 0xbe8b6c86, 0xbec4ca49, 0x3f61d1e8, 0x00000000, 0xbf03b5b7, 0x3f55363f, 0x3e50f7a4, 0xc3a47a74}, 12},
	{"RotateYA", 0x5AF080, {0x7fc00000, 0x3e6400e9, 0x3e9af1af, 0x41c3b46c, 0xc295a6d6, 0xbea63472, 0xc2a8ef91, 0xc6e4e3b0, 0xbee4a16b, 0xbf642b31, 0x00000000, 0x3ec1e369, 0xc2005c28}, 13, {0x7fc00000, 0x3e6400e9, 0x7fc00000, 0x41c3b46c, 0xc2de4f95, 0xbea63472, 0xc19b944b, 0xc6e4e3b0, 0xbeb2d420, 0xbf642b31, 0x3e8e736b, 0x3ec1e369}, 12},
	{"RotateZA", 0x5AF1A0, {0xbe9017f5, 0xc5d9ba3d, 0xbfe25ab4, 0xc15c2db4, 0x42c50a0b, 0x3f2faefd, 0x3d978ab8, 0xbe8b0ccb, 0xc5d1b53a, 0x3f630435, 0xbf5830bb, 0x4227f6d1, 0xbd409ea5}, 13, {0x43a2c978, 0xc5d97d58, 0xbfe25ab4, 0xc15c2db4, 0x42c4c268, 0x40a961fb, 0x3d978ab8, 0xbe8b0ccb, 0xc5d17ace, 0xc39c7bc7, 0xbf5830bb, 0x4227f6d1}, 12},
	{"RotateZA", 0x5AF1A0, {0xbf4c74aa, 0x3f47620e, 0x3f12bdd6, 0x80000000, 0xc033a189, 0xbf2edef7, 0xc49bbf27, 0xbed3050d, 0x42184ca1, 0x3ebc9911, 0xffffffff, 0x43d668b1, 0xc2a700c9}, 13, {0xbf0ec81a, 0xbf7752ec, 0x3f12bdd6, 0x80000000, 0x3fad5cc6, 0xc0234b3d, 0xc49bbf27, 0xbed3050d, 0xc11bffe0, 0x42133a86, 0xffffffff, 0x43d668b1}, 12},
	{"RotateXSC", 0x5AF000, {0x3eb5f522, 0x80000000, 0xbf3abacb, 0x41f6c7f5, 0xc23df93e, 0x00000000, 0x42a0df79, 0x80000000, 0xbea61919, 0xc2c4d083, 0xbd2a7c5b, 0xbf7699f1, 0x3e102936, 0x00000000}, 14, {0x3eb5f522, 0xbdd24e42, 0x00000000, 0x41f6c7f5, 0xc23df93e, 0x41352f33, 0x00000000, 0x80000000, 0xbea61919, 0xbbc002ca, 0x415da9f1, 0xbf7699f1}, 12},
	{"RotateXSC", 0x5AF000, {0x3f448bbd, 0xc1e6ba15, 0x4271342d, 0xbf728158, 0xbe1a18a3, 0xbe93d1e2, 0xbef2bc3e, 0x3f48670d, 0xc2b466eb, 0x3eaa13cc, 0x3f416ed8, 0x7fc00000, 0xc001d0df, 0xbec8705a}, 14, {0x3f448bbd, 0xc2de0b59, 0xc2a436ac, 0xbf728158, 0xbe1a18a3, 0x3f898e82, 0xbeccceac, 0x3f48670d, 0xc2b466eb, 0xbfd4d29e, 0x3ec1877a, 0x7fc00000}, 12},
	{"RotateYSC", 0x5AF120, {0x3f8f4ed2, 0xbe98c357, 0x3d84786b, 0x3e38d3f5, 0x3f401617, 0x3ec56a4b, 0xc250af91, 0xbd22e569, 0xbf363de9, 0xc2b16ab7, 0xbea64dbe, 0x3f986e01, 0xbeacaf36, 0x3ecc7ea1}, 14, {0x3ef01ed6, 0xbe98c357, 0xbeb41be4, 0x3e38d3f5, 0xc18a5f06, 0x3ec56a4b, 0xc1a8b96a, 0xbd22e569, 0xbec9aa81, 0xc2b16ab7, 0x3de208e0, 0x3f986e01}, 12},
	{"RotateYSC", 0x5AF120, {0xffc00000, 0x4686ca66, 0xbe34705a, 0x3e43c8d2, 0x3e65ec2f, 0xc6a03cfe, 0x464629d1, 0xbf091f11, 0xbf6bc1c1, 0x46a0c658, 0xffffffff, 0x411ad1b5, 0xc224edc6, 0x7f7fffff}, 14, {0xffc00000, 0x4686ca66, 0xffc00000, 0x3e43c8d2, 0x7e65ec2e, 0xc6a03cfe, 0x7f7fffff, 0xbf091f11, 0xffffffff, 0x46a0c658, 0xffffffff, 0x411ad1b5}, 12},
	{"RotateZSC", 0x5AF240, {0x00000000, 0xbf442a09, 0xc591816d, 0xc69832f9, 0xc2bc2af7, 0x00000000, 0xc00ed6ff, 0xc1db0a93, 0xc2159277, 0xbccdc68c, 0x3ed8237c, 0xc6b73834, 0xbe5e7e78, 0xbf6032dc}, 14, {0x3e2a7d5c, 0x3f2bcbc0, 0xc591816d, 0xc69832f9, 0x42a4cafa, 0xc1a38a37, 0xc00ed6ff, 0xc1db0a93, 0x42030376, 0xc101a4cc, 0x3ed8237c, 0xc6b73834}, 12},
	{"RotateZSC", 0x5AF240, {0x3edd4830, 0x3dde2394, 0x3f652e1f, 0x00000000, 0x3f17763f, 0xbf48871f, 0xbe434cff, 0x00000000, 0x3f2e393f, 0x7f800000, 0xbece3099, 0xc373642d, 0xc1c1b57d, 0x3e892e3c}, 14, {0xc020ad14, 0x4127e755, 0x3f652e1f, 0x00000000, 0x419900ae, 0x4161db67, 0xbe434cff, 0x00000000, 0xff800000, 0x7f800000, 0xbece3099, 0xc373642d}, 12},
	{"RotateVector", 0x5AF4D0, {0x3a08cf51, 0xbf7b793b, 0x3e3fb58d, 0xc4572f00, 0x3eab4fb4, 0x3e34d5d8, 0x3f6cf895, 0x00000000, 0xbf713eaf, 0x3d7e9963, 0x3ea8545c, 0xc4966628, 0x3e1f6ae9, 0x80000000, 0x4291a432}, 15, {0x415a21ea, 0x4286eb75, 0x41be5b08}, 3},
	{"RotateVector", 0x5AF4D0, {0x42258054, 0x4692ea9d, 0xffc00000, 0x3ed24566, 0xbf5e4076, 0x42c28dda, 0x3f4660cb, 0xbf63e40e, 0xbedfcf21, 0xbdc62431, 0x428225f9, 0xc5a8709c, 0x425625c4, 0x408e27cb, 0x428fe200}, 15, {0xffc00000, 0x43dcb450, 0x45918d8e}, 3},
	{"MatrixApply", 0x5AFB80, {0xbf1d10a0, 0x3f1bf294, 0xbf00a28e, 0x00000000, 0x3eb3f196, 0xbeb7e5d9, 0xbf5d5430, 0x00000000, 0xbf35078b, 0xbf350088, 0x3bcd87f4, 0x4524ffb4, 0xbf96d1ad, 0xbf3b927b, 0xbf06c9bc}, 15, {0x3f0a87cb, 0x3e9bc935, 0x45251545}, 3},
	{"MatrixApply", 0x5AFB80, {0xc113e53a, 0x3f98217d, 0xc021baaa, 0xbe5c20ab, 0x00000000, 0x3f4e1370, 0x7fc00000, 0x3debfd23, 0x41a1730c, 0x3f6ee290, 0x3da3429e, 0xbf6e3277, 0x3f6393ab, 0x4223e124, 0x3f668f80}, 15, {0x4217f12f, 0x7fc00000, 0x425d4025}, 3},
	{"MatrixMultiply", 0x5AF980, {0x3feddd52, 0xc28e66a6, 0x80000000, 0x3f70b1ee, 0xc2a61262, 0x3e9683fd, 0x80000000, 0x3f6bf4cf, 0xbe6e4c0a, 0x4605d639, 0xc2b55c71, 0xc26cda49, 0x3f30cf2f, 0x00000000, 0x3f06828a, 0xc0c939d2, 0xbde5e282, 0xbda12ff3, 0x80000000, 0x3f264c2f, 0x80000000, 0xc04b9397, 0x00000000, 0xc03c7050}, 24, {0x411468e6, 0x40b35274, 0x3f79f647, 0xc263fd38, 0xc26587df, 0xbcbd8a66, 0xc22e849c, 0x4402d127, 0xc4706861, 0xc3c0da50, 0xbdfa6aa0, 0x45b46b71}, 12},
	{"MatrixMultiply", 0x5AF980, {0xc2a409b4, 0x7f7fffff, 0xbf3f0789, 0xbeebc5e5, 0xc13abf32, 0x7fc00000, 0xbea5fca3, 0x3f3bcfba, 0xbf158e68, 0x3f29d6eb, 0x3f79ea00, 0xff800000, 0x3e6c6a46, 0x3e6f20d3, 0xbf71cda6, 0x00000000, 0x3f6fd982, 0x3e5585c4, 0x3e8fa5c3, 0xc27d0a80, 0x3e8662c5, 0xbe822291, 0xbe2ebed4, 0x00000000}, 24, {0x7f6fd981, 0x7e5585c3, 0x7e8fa5c2, 0xff7fffff, 0x7fc00000, 0x7fc00000, 0x7fc00000, 0x7fc00000, 0x3f3e310f, 0xbe7c1fb5, 0x3f1243e1, 0xff800000}, 12},
	{"TransposeMatrix", 0x5AFC20, {0xbe4dcb54, 0x00000000, 0x00000000, 0x46dbcc72, 0xbf2576ff, 0x46aed940, 0xbf62cf65, 0xbf01a27b, 0x41686dc6, 0x46b2cb4f, 0x42429996, 0x3d0df252}, 12, {0xbe4dcb54, 0xbf2576ff, 0x41686dc6, 0x45b0aaa5, 0x00000000, 0x46aed940, 0x46b2cb4f, 0x4624b07e, 0x00000000, 0xbf62cf65, 0x42429996, 0xc0089d68}, 12},
	{"TransposeMatrix", 0x5AFC20, {0xbcaa2428, 0x3e86e731, 0xc2b42e55, 0xff7fffff, 0x7fc00000, 0x40bddffc, 0x3f474dc2, 0xbebf9f68, 0x3f679677, 0x4045fdfc, 0xbd650d9f, 0xc036c171}, 12, {0xbcaa2428, 0x7fc00000, 0x3f679677, 0xffc00000, 0x3e86e731, 0x40bddffc, 0x4045fdfc, 0x7e86e730, 0xc2b42e55, 0x3f474dc2, 0xbd650d9f, 0xff7fffff}, 12},
	{"LookAt1", 0x5AF550, {0x46c1af0c, 0xc298c2be, 0x3f09d001, 0x46305d91, 0x3ebec7dd, 0x45daaaf8, 0x42a41d01}, 7, {0x3edc0328, 0xbe284dc3, 0xbf634e3a, 0x46c1af0c, 0x3ebb8f2f, 0x3f6e3459, 0x3ba55ded, 0xc298c2be, 0x3f534977, 0xbea7a46e, 0x3eeb8ba9, 0x3f09d001}, 12},
	{"LookAt1", 0x5AF550, {0x7f800000, 0xbe11926a, 0x3eb408f8, 0xbf77c15f, 0x7fc12345, 0x44a180b4, 0x42008ecb}, 7, {0xffc00000, 0xffc00000, 0xff800000, 0x7f800000, 0xffc00000, 0xffc00000, 0xffc00000, 0xbe11926a, 0xffc00000, 0xffc00000, 0xffc00000, 0x3eb408f8}, 12},
	{"LookAt2", 0x5AF710, {0x420e065b, 0x80000000, 0x00000000, 0xbfdbd6bc, 0x80000000, 0xbe5f173a, 0x3f0cf7a0}, 7, {0x3b48b681, 0x2493c316, 0xbf7fff7d, 0x420e065b, 0x3f5a26a5, 0x3f05f5e1, 0x00000000, 0x80000000, 0xbf05f59c, 0x3f5a2715, 0xbbbfc848, 0x00000000}, 12},
	{"LookAt2", 0x5AF710, {0xbf0b5599, 0x3ee35d21, 0x3ebcbe43, 0x7fc00000, 0x41a048a7, 0xbf2f1160, 0xbdb08c2c}, 7, {0x3f863913, 0xbdafb67f, 0x7fc00000, 0xbf0b5599, 0x7fc00000, 0x3f7f0e57, 0x419cbb32, 0x3ee35d21, 0x7fc00000, 0x250caab8, 0xbf86b840, 0x3ebcbe43}, 12},
};

void Theirs(Vector const & vector, std::uint32_t * out)
{
	std::uint32_t const * const in = vector.In;
	std::string_view const name = vector.Name;
	if (name == "FromAxis") {
		Quaternion q{}; Vector3D<float> const axis = V(in, 0); Fastcall<Quaternion *>(0x646480, &q, &axis, F(in, 3)); Put(out, q);
	} else if (name == "Slerp") {
		Quaternion q{}; Quaternion const a = Q(in, 0), b = Q(in, 4); Fastcall<Quaternion *>(0x646590, &q, &a, &b, F(in, 8)); Put(out, q);
	} else if (name == "Multiply") {
		Quaternion q{}; Quaternion const a = Q(in, 0), b = Q(in, 4); Fastcall<Quaternion *>(0x645ED0, &q, &a, &b); Put(out, q);
	} else if (name == "Divide") {
		Quaternion q{}; Quaternion const a = Q(in, 0), b = Q(in, 4); Fastcall<Quaternion *>(0x646040, &q, &a, &b); Put(out, q);
	} else if (name == "Scale") {
		Quaternion q = Q(in, 0); Thiscall<void>(0x645CD0, &q, F(in, 4)); Put(out, q);
	} else if (name == "Trackball") {
		Quaternion q{}; Fastcall<Quaternion *>(0x646160, &q, F(in, 0), F(in, 1), F(in, 2), F(in, 3), F(in, 4)); Put(out, q);
	} else if (name == "FromQuaternion") {
		Matrix3D m{}; Quaternion const q = Q(in, 0); Fastcall<void>(0x646980, &m, &q); Put(out, m);
	} else if (name == "ToQuaternion") {
		Quaternion q{}; Matrix3D const m = M(in, 0); Fastcall<Quaternion *>(0x646730, &q, &m); Put(out, q);
	} else if (name == "MakeZXZ") {
		Matrix3D m{}; Thiscall<void *>(0x5AE6F0, &m, F(in, 0), F(in, 1)); Put(out, m);
	} else if (name == "MakeAxisRotation") {
		Matrix3D m{}; Vector3D<float> const axis = V(in, 0); Thiscall<void *>(0x5AE750, &m, &axis, F(in, 3)); Put(out, m);
	} else if (name == "Translate") {
		Matrix3D m = M(in, 0); Thiscall<void>(0x5AE890, &m, F(in, 12), F(in, 13), F(in, 14)); Put(out, m);
	} else if (name == "TranslateVector") {
		Matrix3D m = M(in, 0); Vector3D<float> const v = V(in, 12); Thiscall<void>(0x5AE8F0, &m, &v); Put(out, m);
	} else if (name == "TranslateX") {
		Matrix3D m = M(in, 0); Thiscall<void>(0x5AE980, &m, F(in, 12)); Put(out, m);
	} else if (name == "TranslateY") {
		Matrix3D m = M(in, 0); Thiscall<void>(0x5AE9B0, &m, F(in, 12)); Put(out, m);
	} else if (name == "TranslateZ") {
		Matrix3D m = M(in, 0); Thiscall<void>(0x5AE9E0, &m, F(in, 12)); Put(out, m);
	} else if (name == "Scale1") {
		Matrix3D m = M(in, 0); Thiscall<void>(0x5AEA10, &m, F(in, 12)); Put(out, m);
	} else if (name == "ScaleX") {
		Matrix3D m = M(in, 0); Thiscall<void>(0x5AEAD0, &m, F(in, 12)); Put(out, m);
	} else if (name == "ScaleY") {
		Matrix3D m = M(in, 0); Thiscall<void>(0x5AEAF0, &m, F(in, 12)); Put(out, m);
	} else if (name == "ScaleZ") {
		Matrix3D m = M(in, 0); Thiscall<void>(0x5AEB20, &m, F(in, 12)); Put(out, m);
	} else if (name == "Scale3") {
		Matrix3D m = M(in, 0); Thiscall<void>(0x5AEA70, &m, F(in, 12), F(in, 13), F(in, 14)); Put(out, m);
	} else if (name == "ShearYZ") {
		Matrix3D m = M(in, 0); Thiscall<void>(0x5AEB50, &m, F(in, 12), F(in, 13)); Put(out, m);
	} else if (name == "ShearXY") {
		Matrix3D m = M(in, 0); Thiscall<void>(0x5AEBA0, &m, F(in, 12), F(in, 13)); Put(out, m);
	} else if (name == "ShearXZ") {
		Matrix3D m = M(in, 0); Thiscall<void>(0x5AEBF0, &m, F(in, 12), F(in, 13)); Put(out, m);
	} else if (name == "PreRotateX") {
		Matrix3D m = M(in, 0); Thiscall<void>(0x5AEC40, &m, F(in, 12)); Put(out, m);
	} else if (name == "PreRotateY") {
		Matrix3D m = M(in, 0); Thiscall<void>(0x5AED50, &m, F(in, 12)); Put(out, m);
	} else if (name == "PreRotateZ") {
		Matrix3D m = M(in, 0); Thiscall<void>(0x5AEE50, &m, F(in, 12)); Put(out, m);
	} else if (name == "RotateXA") {
		Matrix3D m = M(in, 0); Thiscall<void>(0x5AEF60, &m, F(in, 12)); Put(out, m);
	} else if (name == "RotateYA") {
		Matrix3D m = M(in, 0); Thiscall<void>(0x5AF080, &m, F(in, 12)); Put(out, m);
	} else if (name == "RotateZA") {
		Matrix3D m = M(in, 0); Thiscall<void>(0x5AF1A0, &m, F(in, 12)); Put(out, m);
	} else if (name == "RotateXSC") {
		Matrix3D m = M(in, 0); Thiscall<void>(0x5AF000, &m, F(in, 12), F(in, 13)); Put(out, m);
	} else if (name == "RotateYSC") {
		Matrix3D m = M(in, 0); Thiscall<void>(0x5AF120, &m, F(in, 12), F(in, 13)); Put(out, m);
	} else if (name == "RotateZSC") {
		Matrix3D m = M(in, 0); Thiscall<void>(0x5AF240, &m, F(in, 12), F(in, 13)); Put(out, m);
	} else if (name == "RotateVector") {
		Vector3D<float> r{}; Matrix3D const m = M(in, 0); Vector3D<float> const v = V(in, 12); Thiscall<Vector3D<float> *>(0x5AF4D0, &m, &r, &v); Put(out, r);
	} else if (name == "MatrixApply") {
		Vector3D<float> r{}; Matrix3D const m = M(in, 0); Vector3D<float> const v = V(in, 12); Fastcall<Vector3D<float> *>(0x5AFB80, &r, &m, &v); Put(out, r);
	} else if (name == "MatrixMultiply") {
		Matrix3D r{}; Matrix3D const a = M(in, 0), b = M(in, 12); Fastcall<void>(0x5AF980, &r, &a, &b); Put(out, r);
	} else if (name == "TransposeMatrix") {
		Matrix3D r{}; Matrix3D const a = M(in, 0); Fastcall<void>(0x5AFC20, &r, &a); Put(out, r);
	} else if (name == "LookAt1") {
		Matrix3D m{}; Vector3D<float> const from = V(in, 0), to = V(in, 3); Thiscall<void>(0x5AF550, &m, &from, &to, F(in, 6)); Put(out, m);
	} else if (name == "LookAt2") {
		Matrix3D m{}; Vector3D<float> const from = V(in, 0), to = V(in, 3); Thiscall<void>(0x5AF710, &m, &from, &to, F(in, 6)); Put(out, m);
	}
}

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
	} else if (name == "FromQuaternion") {
		Matrix3D m{}; Quaternion const q = Q(in, 0); Matrix3D::FromQuaternion(&m, &q); Put(out, m);
	} else if (name == "ToQuaternion") {
		Quaternion q{}; Matrix3D const m = M(in, 0); Matrix3D::ToQuaternion(&q, &m); Put(out, q);
	} else if (name == "MakeZXZ") {
		Matrix3D m{}; Matrix3D_MakeZXZ(&m, F(in, 0), F(in, 1)); Put(out, m);
	} else if (name == "MakeAxisRotation") {
		Matrix3D m{}; Vector3D<float> const axis = V(in, 0); Matrix3D_MakeAxisRotation(&m, &axis, F(in, 3)); Put(out, m);
	} else if (name == "Translate") {
		Matrix3D m = M(in, 0); Matrix3D_Translate(&m, F(in, 12), F(in, 13), F(in, 14)); Put(out, m);
	} else if (name == "TranslateVector") {
		Matrix3D m = M(in, 0); Vector3D<float> const v = V(in, 12); Matrix3D_TranslateVector(&m, &v); Put(out, m);
	} else if (name == "TranslateX") {
		Matrix3D m = M(in, 0); Matrix3D_TranslateX(&m, F(in, 12)); Put(out, m);
	} else if (name == "TranslateY") {
		Matrix3D m = M(in, 0); Matrix3D_TranslateY(&m, F(in, 12)); Put(out, m);
	} else if (name == "TranslateZ") {
		Matrix3D m = M(in, 0); Matrix3D_TranslateZ(&m, F(in, 12)); Put(out, m);
	} else if (name == "Scale1") {
		Matrix3D m = M(in, 0); Matrix3D_Scale(&m, F(in, 12)); Put(out, m);
	} else if (name == "ScaleX") {
		Matrix3D m = M(in, 0); Matrix3D_ScaleX(&m, F(in, 12)); Put(out, m);
	} else if (name == "ScaleY") {
		Matrix3D m = M(in, 0); Matrix3D_ScaleY(&m, F(in, 12)); Put(out, m);
	} else if (name == "ScaleZ") {
		Matrix3D m = M(in, 0); Matrix3D_ScaleZ(&m, F(in, 12)); Put(out, m);
	} else if (name == "Scale3") {
		Matrix3D m = M(in, 0); Matrix3D_Scale(&m, F(in, 12), F(in, 13), F(in, 14)); Put(out, m);
	} else if (name == "ShearYZ") {
		Matrix3D m = M(in, 0); Matrix3D_ShearYZ(&m, F(in, 12), F(in, 13)); Put(out, m);
	} else if (name == "ShearXY") {
		Matrix3D m = M(in, 0); Matrix3D_ShearXY(&m, F(in, 12), F(in, 13)); Put(out, m);
	} else if (name == "ShearXZ") {
		Matrix3D m = M(in, 0); Matrix3D_ShearXZ(&m, F(in, 12), F(in, 13)); Put(out, m);
	} else if (name == "PreRotateX") {
		Matrix3D m = M(in, 0); Matrix3D_PreRotateX(&m, F(in, 12)); Put(out, m);
	} else if (name == "PreRotateY") {
		Matrix3D m = M(in, 0); Matrix3D_PreRotateY(&m, F(in, 12)); Put(out, m);
	} else if (name == "PreRotateZ") {
		Matrix3D m = M(in, 0); Matrix3D_PreRotateZ(&m, F(in, 12)); Put(out, m);
	} else if (name == "RotateXA") {
		Matrix3D m = M(in, 0); Matrix3D_RotateX(&m, F(in, 12)); Put(out, m);
	} else if (name == "RotateYA") {
		Matrix3D m = M(in, 0); Matrix3D_RotateY(&m, F(in, 12)); Put(out, m);
	} else if (name == "RotateZA") {
		Matrix3D m = M(in, 0); Matrix3D_RotateZ(&m, F(in, 12)); Put(out, m);
	} else if (name == "RotateXSC") {
		Matrix3D m = M(in, 0); Matrix3D_RotateX(&m, F(in, 12), F(in, 13)); Put(out, m);
	} else if (name == "RotateYSC") {
		Matrix3D m = M(in, 0); Matrix3D_RotateY(&m, F(in, 12), F(in, 13)); Put(out, m);
	} else if (name == "RotateZSC") {
		Matrix3D m = M(in, 0); Matrix3D_RotateZ(&m, F(in, 12), F(in, 13)); Put(out, m);
	} else if (name == "RotateVector") {
		Vector3D<float> r{}; Matrix3D const m = M(in, 0); Vector3D<float> const v = V(in, 12); Matrix3D_RotateVector(&r, &m, &v); Put(out, r);
	} else if (name == "MatrixApply") {
		Vector3D<float> r{}; Matrix3D const m = M(in, 0); Vector3D<float> const v = V(in, 12); Matrix3D_MatrixApply(&r, &m, &v); Put(out, r);
	} else if (name == "MatrixMultiply") {
		Matrix3D r{}; Matrix3D const a = M(in, 0), b = M(in, 12); Matrix3D_MatrixMultiply(&r, &a, &b); Put(out, r);
	} else if (name == "TransposeMatrix") {
		Matrix3D r{}; Matrix3D const a = M(in, 0); Matrix3D_TransposeMatrix(&r, &a); Put(out, r);
	} else if (name == "LookAt1") {
		Matrix3D m{}; Vector3D<float> const from = V(in, 0), to = V(in, 3); Matrix3D_LookAt1(&m, &from, &to, F(in, 6)); Put(out, m);
	} else if (name == "LookAt2") {
		Matrix3D m{}; Vector3D<float> const from = V(in, 0), to = V(in, 3); Matrix3D_LookAt2(&m, &from, &to, F(in, 6)); Put(out, m);
	}
}

// Every vector of one function: the executable's answer and the
// conversion's against the tests' word for word.
void Check(Match::Context & c, char const * name)
{
	for (Vector const & vector : Vectors) {
		if (std::string_view(vector.Name) != name)
			continue;
		c.Note("%s, inputs from word 0x%08x", vector.Name, static_cast<unsigned>(vector.In[0]));
		std::uint32_t theirs[12] = {}, ours[12] = {};
		if (!c.Theirs([&] { Theirs(vector, theirs); }) || !c.Ours([&] { Ours(vector, ours); }))
			return;
		std::size_t const bytes = vector.OutCount * sizeof(std::uint32_t);
		c.Expect_Bytes("the executable against the test", theirs, vector.Out, bytes);
		c.Expect_Bytes("the conversion against the test", vector.Out, ours, bytes);
	}
}

} // namespace

MATCH(0x646480, "Quaternion::FromAxis, the w33b tests' inputs", 1) { Check(c, "FromAxis"); }
MATCH(0x646590, "Quaternion::Slerp, the w33b tests' inputs", 1) { Check(c, "Slerp"); }
MATCH(0x645ED0, "Quaternion::Multiply, the w33b tests' inputs", 1) { Check(c, "Multiply"); }
MATCH(0x646040, "Quaternion::Divide, the w33b tests' inputs", 1) { Check(c, "Divide"); }
MATCH(0x645CD0, "Quaternion::Scale, the w33b tests' inputs", 1) { Check(c, "Scale"); }
MATCH(0x646160, "Quaternion::Trackball, the w33b tests' inputs", 1) { Check(c, "Trackball"); }
MATCH(0x646980, "Matrix3D::FromQuaternion, the w33b tests' inputs", 1) { Check(c, "FromQuaternion"); }
MATCH(0x646730, "Matrix3D::ToQuaternion, the w33b tests' inputs", 1) { Check(c, "ToQuaternion"); }
MATCH(0x5AE6F0, "Matrix3D::Matrix3D(float, float), the w33b tests' inputs", 1) { Check(c, "MakeZXZ"); }
MATCH(0x5AE750, "Matrix3D::Matrix3D(Vector3D<float> *, float), the w33b tests' inputs", 1) { Check(c, "MakeAxisRotation"); }
MATCH(0x5AE890, "Matrix3D::Translate(float, float, float), the w33b tests' inputs", 1) { Check(c, "Translate"); }
MATCH(0x5AE8F0, "Matrix3D::Translate(Vector3D<float> const &), the w33b tests' inputs", 1) { Check(c, "TranslateVector"); }
MATCH(0x5AE980, "Matrix3D::TranslateX, the w33b tests' inputs", 1) { Check(c, "TranslateX"); }
MATCH(0x5AE9B0, "Matrix3D::TranslateY, the w33b tests' inputs", 1) { Check(c, "TranslateY"); }
MATCH(0x5AE9E0, "Matrix3D::TranslateZ, the w33b tests' inputs", 1) { Check(c, "TranslateZ"); }
MATCH(0x5AEA10, "Matrix3D::Scale(float), the w33b tests' inputs", 1) { Check(c, "Scale1"); }
MATCH(0x5AEAD0, "Matrix3D::ScaleX, the w33b tests' inputs", 1) { Check(c, "ScaleX"); }
MATCH(0x5AEAF0, "Matrix3D::ScaleY, the w33b tests' inputs", 1) { Check(c, "ScaleY"); }
MATCH(0x5AEB20, "Matrix3D::ScaleZ, the w33b tests' inputs", 1) { Check(c, "ScaleZ"); }
MATCH(0x5AEA70, "Matrix3D::Scale(float, float, float), the w33b tests' inputs", 1) { Check(c, "Scale3"); }
MATCH(0x5AEB50, "Matrix3D::ShearYZ, the w33b tests' inputs", 1) { Check(c, "ShearYZ"); }
MATCH(0x5AEBA0, "Matrix3D::ShearXY, the w33b tests' inputs", 1) { Check(c, "ShearXY"); }
MATCH(0x5AEBF0, "Matrix3D::ShearXZ, the w33b tests' inputs", 1) { Check(c, "ShearXZ"); }
MATCH(0x5AEC40, "Matrix3D::PreRotateX, the w33b tests' inputs", 1) { Check(c, "PreRotateX"); }
MATCH(0x5AED50, "Matrix3D::PreRotateY, the w33b tests' inputs", 1) { Check(c, "PreRotateY"); }
MATCH(0x5AEE50, "Matrix3D::PreRotateZ, the w33b tests' inputs", 1) { Check(c, "PreRotateZ"); }
MATCH(0x5AEF60, "Matrix3D::RotateX(float), the w33b tests' inputs", 1) { Check(c, "RotateXA"); }
MATCH(0x5AF080, "Matrix3D::RotateY(float), the w33b tests' inputs", 1) { Check(c, "RotateYA"); }
MATCH(0x5AF1A0, "Matrix3D::RotateZ(float), the w33b tests' inputs", 1) { Check(c, "RotateZA"); }
MATCH(0x5AF000, "Matrix3D::RotateX(float, float), the w33b tests' inputs", 1) { Check(c, "RotateXSC"); }
MATCH(0x5AF120, "Matrix3D::RotateY(float, float), the w33b tests' inputs", 1) { Check(c, "RotateYSC"); }
MATCH(0x5AF240, "Matrix3D::RotateZ(float, float), the w33b tests' inputs", 1) { Check(c, "RotateZSC"); }
MATCH(0x5AF4D0, "Matrix3D::RotateVector, the w33b tests' inputs", 1) { Check(c, "RotateVector"); }
MATCH(0x5AFB80, "Matrix3D::MatrixApply, the w33b tests' inputs", 1) { Check(c, "MatrixApply"); }
MATCH(0x5AF980, "Matrix3D::MatrixMultiply, the w33b tests' inputs", 1) { Check(c, "MatrixMultiply"); }
MATCH(0x5AFC20, "Matrix3D::TransposeMatrix, the w33b tests' inputs", 1) { Check(c, "TransposeMatrix"); }
MATCH(0x5AF550, "Matrix3D::LookAt1, the w33b tests' inputs", 1) { Check(c, "LookAt1"); }
MATCH(0x5AF710, "Matrix3D::LookAt2, the w33b tests' inputs", 1) { Check(c, "LookAt2"); }
