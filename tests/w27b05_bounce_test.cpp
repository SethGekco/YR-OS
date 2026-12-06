// BounceClass's two getters (wave 27, batch b05). Expected values by hand
// from the disassembly:
// - 0x4399A0, GetCoords: the three position floats (+0x18, +0x1C, +0x20)
//   each loaded and passed to _ftol (0x7C5F00), stored to the result's X,
//   Y, Z; the result pointer answered. _ftol truncates (fistp QWORD under
//   the chop mode) and keeps the low dword: 1e10 gives 1410065408, 2^31
//   gives 0x80000000, 2^32 gives 0, NaN and infinity the indefinite
//   integer's low dword, 0.
// - 0x4399E0, GetDrawingMatrix: Matrix3D::FromQuaternion (0x646980, ECX a
//   stack matrix, EDX this + 0x30, CurrentAngle) and the twelve dwords at
//   the pointer it answers (its ECX, the stack matrix) copied to the
//   result; the result pointer answered. The matrices are the rotation
//   formula of the quaternion worked out by hand, with exact products:
//   (1, 2, 3, 4) gives rows (-25, -20, 22), (28, -19, 4), (-10, 20, -9);
//   (0.5, 0.5, 0.5, 0.5) the cyclic permutation; the translation column
//   0.
#include "bounce/bounceclass.h"
#include "graphics/matrix3d.h"

#include <cstdio>
#include <limits>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A bounce whose other fields hold values the getters must not read.
BounceClass Noisy()
{
	BounceClass bounce;
	bounce.Elasticity = 77.0;
	bounce.Gravity = 88.0;
	bounce.MaxVelocity = 99.0;
	bounce.Coords = Vector3D<float>{-11.0f, -12.0f, -13.0f};
	bounce.Velocity = Vector3D<float>{55.5f, 66.5f, 77.5f};
	bounce.CurrentAngle = Quaternion{0.0f, 0.0f, 0.0f, 1.0f};
	bounce.AngularVelocity = Quaternion{9.0f, 8.0f, 7.0f, 6.0f};
	return bounce;
}

bool Is(CoordStruct const & coords, int x, int y, int z)
{
	return coords.X == x && coords.Y == y && coords.Z == z;
}

// VERIFIES 0x4399A0
void TestGetCoords()
{
	BounceClass bounce = Noisy();
	CoordStruct out{0x7777, 0x7777, 0x7777};

	bounce.Coords = Vector3D<float>{1.9f, -1.9f, 2.5f};
	Check("GetCoords answers the result", bounce.GetCoords(&out) == &out);
	Check("GetCoords: each float truncated toward zero", Is(out, 1, -1, 2));

	bounce.Coords = Vector3D<float>{-0.5f, 1000.75f, -2000.25f};
	bounce.GetCoords(&out);
	Check("GetCoords: -0.5 to 0, the fractions dropped", Is(out, 0, 1000, -2000));

	// _ftol's 64-bit store, of which the low dword is kept.
	bounce.Coords = Vector3D<float>{1.0e10f, -1.0e10f, 2147483648.0f};
	bounce.GetCoords(&out);
	Check("GetCoords: 1e10 keeps its low dword", out.X == 1410065408);
	Check("GetCoords: -1e10 keeps its low dword", out.Y == -1410065408);
	Check("GetCoords: 2^31 wraps to the lowest int", out.Z == std::numeric_limits<int>::min());

	bounce.Coords = Vector3D<float>{4294967296.0f, std::numeric_limits<float>::quiet_NaN(),
		std::numeric_limits<float>::infinity()};
	out = CoordStruct{0x7777, 0x7777, 0x7777};
	bounce.GetCoords(&out);
	Check("GetCoords: 2^32 to 0, NaN and infinity to the indefinite's low dword", Is(out, 0, 0, 0));

	Check("GetCoords leaves the floats", bounce.Coords.X == 4294967296.0f && bounce.Velocity.X == 55.5f);
}

bool Is(Matrix3D const & matrix, float const (&rows)[3][4])
{
	for (int r = 0; r < 3; ++r) {
		for (int c = 0; c < 4; ++c) {
			if (matrix.row[r][c] != rows[r][c]) {
				std::printf("  row %d col %d: %g, expected %g\n", r, c, matrix.row[r][c], rows[r][c]);
				return false;
			}
		}
	}
	return true;
}

Matrix3D Poisoned()
{
	Matrix3D matrix;
	for (auto & row : matrix.row) {
		for (float & cell : row) {
			cell = 99.0f;
		}
	}
	return matrix;
}

// VERIFIES 0x4399E0
void TestGetDrawingMatrix()
{
	BounceClass bounce = Noisy();

	Matrix3D out = Poisoned();
	Check("GetDrawingMatrix answers the result", bounce.GetDrawingMatrix(&out) == &out);
	float const identity[3][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};
	Check("GetDrawingMatrix: the identity angle, all twelve words written", Is(out, identity));

	bounce.CurrentAngle = Quaternion{1.0f, 2.0f, 3.0f, 4.0f};
	out = Poisoned();
	bounce.GetDrawingMatrix(&out);
	float const turned[3][4] = {{-25, -20, 22, 0}, {28, -19, 4, 0}, {-10, 20, -9, 0}};
	Check("GetDrawingMatrix: the matrix of CurrentAngle (not AngularVelocity)", Is(out, turned));

	bounce.CurrentAngle = Quaternion{0.5f, 0.5f, 0.5f, 0.5f};
	out = Poisoned();
	bounce.GetDrawingMatrix(&out);
	float const cycled[3][4] = {{0, 0, 1, 0}, {1, 0, 0, 0}, {0, 1, 0, 0}};
	Check("GetDrawingMatrix: a third of a turn about (1, 1, 1)", Is(out, cycled));

	Check("GetDrawingMatrix leaves the angle", bounce.CurrentAngle.X == 0.5f && bounce.AngularVelocity.X == 9.0f);
}

} // namespace

int main()
{
	TestGetCoords();
	TestGetDrawingMatrix();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
