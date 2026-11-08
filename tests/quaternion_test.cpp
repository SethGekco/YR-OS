// VERIFIES 0x646980
// VERIFIES 0x646730
// VERIFIES 0x646980 (Matrix3D::FromQuaternion) and 0x646730
// (Matrix3D::ToQuaternion) on inputs whose arithmetic is exact in both
// rounding modes, so the expected values follow by hand from the
// pseudocode; the branch choices (zero trace, negative trace with each
// largest diagonal, positive trace) are all exercised.
#include "graphics/matrix3d.h"
#include "graphics/quaternion.h"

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

bool Same(Matrix3D const & m, float const (&expected)[3][4])
{
	for (int r = 0; r < 3; ++r) {
		for (int c = 0; c < 4; ++c) {
			if (m.row[r][c] != expected[r][c]) {
				return false;
			}
		}
	}
	return true;
}

bool Same(Quaternion const & q, float x, float y, float z, float w)
{
	return q.X == x && q.Y == y && q.Z == z && q.W == w;
}

Matrix3D Diagonal(float a, float b, float c)
{
	Matrix3D m = {};
	m.row[0][0] = a;
	m.row[1][1] = b;
	m.row[2][2] = c;
	return m;
}

} // namespace

int main()
{
	Matrix3D m;
	Quaternion q;

	// Identity.
	Quaternion identity = {0.0f, 0.0f, 0.0f, 1.0f};
	Matrix3D::FromQuaternion(&m, &identity);
	float const identityRows[3][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};
	Check("identity matrix", Same(m, identityRows));
	// Half-turn about z: diag(-1, -1, 1).
	Quaternion aboutZ = {0.0f, 0.0f, 1.0f, 0.0f};
	Matrix3D::FromQuaternion(&m, &aboutZ);
	float const aboutZRows[3][4] = {{-1, 0, 0, 0}, {0, -1, 0, 0}, {0, 0, 1, 0}};
	Check("half turn about z", Same(m, aboutZRows));
	// Half-turn about y.
	Quaternion aboutY = {0.0f, 1.0f, 0.0f, 0.0f};
	Matrix3D::FromQuaternion(&m, &aboutY);
	float const aboutYRows[3][4] = {{-1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, -1, 0}};
	Check("half turn about y", Same(m, aboutYRows));
	// (0.5, 0.5, 0.5, 0.5): the cyclic permutation of the axes.
	Quaternion cyclic = {0.5f, 0.5f, 0.5f, 0.5f};
	Matrix3D::FromQuaternion(&m, &cyclic);
	float const cyclicRows[3][4] = {{0, 0, 1, 0}, {1, 0, 0, 0}, {0, 1, 0, 0}};
	Check("cyclic permutation", Same(m, cyclicRows));
	// The translation column is zeroed whatever was there.
	m.row[0][3] = 5.0f;
	Matrix3D::FromQuaternion(&m, &identity);
	Check("translation zeroed", m.row[0][3] == 0.0f && m.row[1][3] == 0.0f && m.row[2][3] == 0.0f);

	// ToQuaternion: positive trace (identity: trace 3, s = 2).
	m = Diagonal(1.0f, 1.0f, 1.0f);
	Check("identity back", Matrix3D::ToQuaternion(&q, &m) == &q && Same(q, 0, 0, 0, 1));
	// Positive trace with exact off-diagonals: trace 3 again but rows
	// carry antisymmetric parts: x = (m21 - m12) * 0.25.
	m.row[2][1] = 2.0f;
	m.row[1][2] = -2.0f;
	m.row[0][2] = 4.0f;
	m.row[2][0] = 0.0f;
	m.row[1][0] = -1.0f;
	m.row[0][1] = 3.0f;
	Matrix3D::ToQuaternion(&q, &m);
	Check("positive trace off-diagonals", Same(q, 1.0f, 1.0f, -1.0f, 1.0f));
	// Zero trace: the identity, whatever the matrix.
	m = Diagonal(1.0f, 0.0f, -1.0f);
	Matrix3D::ToQuaternion(&q, &m);
	Check("zero trace quirk", Same(q, 0, 0, 0, 1));
	Matrix3D::FromQuaternion(&m, &cyclic);  // trace 0 as well
	Matrix3D::ToQuaternion(&q, &m);
	Check("zero trace quirk on a rotation", Same(q, 0, 0, 0, 1));
	// Negative trace, largest diagonal first: diag(1, -1, -1) -> (1,0,0,0).
	m = Diagonal(1.0f, -1.0f, -1.0f);
	Matrix3D::ToQuaternion(&q, &m);
	Check("negative trace, x", Same(q, 1, 0, 0, 0));
	// Largest diagonal second: diag(-1, 1, -1) -> (0,1,0,0).
	m = Diagonal(-1.0f, 1.0f, -1.0f);
	Matrix3D::ToQuaternion(&q, &m);
	Check("negative trace, y", Same(q, 0, 1, 0, 0));
	// Largest diagonal third: diag(-1, -1, 1) -> (0,0,1,0), the half turn
	// about z coming back.
	m = Diagonal(-1.0f, -1.0f, 1.0f);
	Matrix3D::ToQuaternion(&q, &m);
	Check("negative trace, z", Same(q, 0, 0, 1, 0));
	// Ties: m00 < m11 is false for equal values, so x wins over y; then
	// m[0] < m22 picks z only when strictly larger. diag(-1,-1,-1): trace
	// -3, i = 0, s = sqrt(-1 - (-1 + -1) + 1) = sqrt(2), not exact in the
	// last bit but the axis choice is what matters here.
	m = Diagonal(-1.0f, -1.0f, -1.0f);
	Matrix3D::ToQuaternion(&q, &m);
	Check("tie picks x", q.X > 0.7f && q.X < 0.71f && q.Y == 0.0f && q.Z == 0.0f && q.W == 0.0f);
	// Negative trace with off-diagonals, x largest: diag(3,-3,-3) gives
	// s = sqrt(3 + 6 + 1) = sqrt(10)... not exact; use diag(5,-1,-1):
	// s = sqrt(5 + 2 + 1) = sqrt(8), no. diag(7, -1, -1): sqrt(10). Use
	// diag(1, -3, -3): sqrt(1 + 6 + 1) = sqrt(8). diag(2, -1, -2): trace
	// -1, i = 0 (2 > -1, 2 > -2), s = sqrt(2 + 3 + 1) = sqrt(6). Use
	// diag(1, -1, -1) with off-diagonals instead: s = 2, scale 0.25.
	m = Diagonal(1.0f, -1.0f, -1.0f);
	m.row[2][1] = 4.0f;   // w = (m21 - m12) * 0.25
	m.row[1][2] = 0.0f;
	m.row[1][0] = 2.0f;   // y = (m10 + m01) * 0.25
	m.row[0][1] = 2.0f;
	m.row[2][0] = -4.0f;  // z = (m20 + m02) * 0.25
	m.row[0][2] = 0.0f;
	Matrix3D::ToQuaternion(&q, &m);
	Check("negative trace off-diagonals", Same(q, 1.0f, 1.0f, -1.0f, 1.0f));

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
