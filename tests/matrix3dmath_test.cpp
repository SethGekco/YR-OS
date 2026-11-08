// VERIFIES 0x5AE860 (Matrix3D::MakeIdentity) and VERIFIES 0x5AFB80
// (Matrix3D::MatrixApply). Expected values worked out by hand; all inputs
// are exactly representable so no rounding is involved.
#include "graphics/matrix3dmath.h"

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
	Matrix3D m;
	Matrix3D_MakeIdentity(&m);
	bool identity = true;
	for (int row = 0; row < 3; ++row) {
		for (int column = 0; column < 4; ++column) {
			identity = identity && m.row[row][column] == (row == column ? 1.0f : 0.0f);
		}
	}
	Check("identity", identity);

	Vector3D<float> const v{1.0f, 2.0f, 3.0f};
	Vector3D<float> out{};
	Matrix3D_MatrixApply(&out, &m, &v);
	Check("identity apply", out.X == 1.0f && out.Y == 2.0f && out.Z == 3.0f);

	m.row[0][3] = 10.0f;
	m.row[1][3] = 20.0f;
	m.row[2][3] = 30.0f;
	Matrix3D_MatrixApply(&out, &m, &v);
	Check("translation", out.X == 11.0f && out.Y == 22.0f && out.Z == 33.0f);

	Matrix3D r = {{
		{0.0f, -1.0f, 0.0f, 0.0f},
		{1.0f, 0.0f, 0.0f, 0.0f},
		{0.0f, 0.0f, 2.0f, 0.5f},
	}};
	Matrix3D_MatrixApply(&out, &r, &v);
	Check("rotate and scale", out.X == -2.0f && out.Y == 1.0f && out.Z == 6.5f);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
