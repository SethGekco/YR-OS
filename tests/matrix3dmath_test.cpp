// VERIFIES 0x5AE860 (Matrix3D::MakeIdentity) and VERIFIES 0x5AFB80
// (Matrix3D::MatrixApply). Expected values worked out by hand; all inputs
// are exactly representable so no rounding is involved.
// Also, one pin per line:
// VERIFIES 0x5AE610 (Matrix3D::Matrix3D(Matrix3D const &), as Matrix3D_Assign)
// VERIFIES 0x5AE890 (Matrix3D::Translate(float, float, float))
// VERIFIES 0x5AE8F0 (Matrix3D::Translate(Vector3D const &))
// VERIFIES 0x5AE980 (TranslateX), VERIFIES 0x5AE9B0 (TranslateY), VERIFIES 0x5AE9E0 (TranslateZ)
// VERIFIES 0x5AEA10 (Scale)
// VERIFIES 0x5AEAD0 (ScaleX), VERIFIES 0x5AEAF0 (ScaleY), VERIFIES 0x5AEB20 (ScaleZ)
// VERIFIES 0x5AF000 (RotateX), VERIFIES 0x5AF120 (RotateY)
// VERIFIES 0x5AF4D0 (__RotateVector)
// VERIFIES 0x5AF980 (MatrixMultiply)
// VERIFIES 0x5AFC20 (TransposeMatrix)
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

	// Translation and scaling of the identity.
	Matrix3D t;
	Matrix3D_MakeIdentity(&t);
	Matrix3D_Translate(&t, 1.0f, 2.0f, 3.0f);
	Check("translate", t.row[0][3] == 1.0f && t.row[1][3] == 2.0f && t.row[2][3] == 3.0f);
	Matrix3D_TranslateX(&t, 4.0f);
	Matrix3D_TranslateY(&t, 1.0f);
	Matrix3D_TranslateZ(&t, 2.0f);
	Check("translate by axis", t.row[0][3] == 5.0f && t.row[1][3] == 3.0f && t.row[2][3] == 5.0f);
	Vector3D<float> const ones{1.0f, 1.0f, 1.0f};
	Matrix3D_TranslateVector(&t, &ones);
	Check("translate by vector", t.row[0][3] == 6.0f && t.row[1][3] == 4.0f && t.row[2][3] == 6.0f);
	Matrix3D_Scale(&t, 2.0f);
	Check("scale", t.row[0][0] == 2.0f && t.row[1][1] == 2.0f && t.row[2][2] == 2.0f && t.row[0][1] == 0.0f);
	Matrix3D_ScaleX(&t, 0.5f);
	Matrix3D_ScaleY(&t, 3.0f);
	Matrix3D_ScaleZ(&t, 0.25f);
	Check("scale by axis", t.row[0][0] == 1.0f && t.row[1][1] == 6.0f && t.row[2][2] == 0.5f);
	Check("scale leaves the translation", t.row[0][3] == 6.0f && t.row[1][3] == 4.0f && t.row[2][3] == 6.0f);

	// Translation goes through the rotation part: with X and Y swapped
	// the offset's x lands in row 1.
	Matrix3D swap = {{
		{0.0f, 1.0f, 0.0f, 0.0f},
		{1.0f, 0.0f, 0.0f, 0.0f},
		{0.0f, 0.0f, 1.0f, 0.0f},
	}};
	Matrix3D_Translate(&swap, 1.0f, 2.0f, 3.0f);
	Check("translate through the rotation", swap.row[0][3] == 2.0f && swap.row[1][3] == 1.0f && swap.row[2][3] == 3.0f);

	// Quarter turns (sin 1, cos 0).
	Matrix3D rx;
	Matrix3D_MakeIdentity(&rx);
	Matrix3D_RotateX(&rx, 1.0f, 0.0f);
	Check("rotate x", rx.row[0][0] == 1.0f && rx.row[0][1] == 0.0f && rx.row[0][2] == 0.0f
		&& rx.row[1][0] == 0.0f && rx.row[1][1] == 0.0f && rx.row[1][2] == -1.0f
		&& rx.row[2][0] == 0.0f && rx.row[2][1] == 1.0f && rx.row[2][2] == 0.0f);
	Matrix3D ry;
	Matrix3D_MakeIdentity(&ry);
	Matrix3D_RotateY(&ry, 1.0f, 0.0f);
	Check("rotate y", ry.row[0][0] == 0.0f && ry.row[0][1] == 0.0f && ry.row[0][2] == 1.0f
		&& ry.row[1][0] == 0.0f && ry.row[1][1] == 1.0f && ry.row[1][2] == 0.0f
		&& ry.row[2][0] == -1.0f && ry.row[2][1] == 0.0f && ry.row[2][2] == 0.0f);

	// RotateVector ignores the translation that MatrixApply adds.
	Matrix3D rt = {{
		{0.0f, -1.0f, 0.0f, 5.0f},
		{1.0f, 0.0f, 0.0f, 6.0f},
		{0.0f, 0.0f, 2.0f, 7.0f},
	}};
	Matrix3D_RotateVector(&out, &rt, &v);
	Check("rotate vector", out.X == -2.0f && out.Y == 1.0f && out.Z == 6.0f);
	Matrix3D_MatrixApply(&out, &rt, &v);
	Check("apply with translation", out.X == 3.0f && out.Y == 7.0f && out.Z == 13.0f);

	// Products: a pure translation times rt, and the other way round.
	Matrix3D shift;
	Matrix3D_MakeIdentity(&shift);
	Matrix3D_Translate(&shift, 1.0f, 2.0f, 3.0f);
	Matrix3D product;
	Matrix3D_MatrixMultiply(&product, &shift, &rt);
	Check("multiply rotation part", product.row[0][1] == -1.0f && product.row[1][0] == 1.0f && product.row[2][2] == 2.0f && product.row[0][0] == 0.0f);
	Check("multiply translation (shift after)", product.row[0][3] == 6.0f && product.row[1][3] == 8.0f && product.row[2][3] == 10.0f);
	Matrix3D_MatrixMultiply(&product, &rt, &shift);
	Check("multiply translation (shift first)", product.row[0][3] == 3.0f && product.row[1][3] == 7.0f && product.row[2][3] == 13.0f);
	Matrix3D_MatrixMultiply(&shift, &shift, &rt);
	Check("multiply into an operand", shift.row[0][3] == 6.0f && shift.row[1][3] == 8.0f && shift.row[2][3] == 10.0f && shift.row[0][1] == -1.0f);

	// Transpose: the rotation flipped, the translation turned around.
	Matrix3D transposed;
	Matrix3D_TransposeMatrix(&transposed, &rt);
	Check("transpose rotation", transposed.row[0][1] == 1.0f && transposed.row[1][0] == -1.0f && transposed.row[2][2] == 2.0f && transposed.row[0][0] == 0.0f);
	Check("transpose translation", transposed.row[0][3] == -6.0f && transposed.row[1][3] == 5.0f && transposed.row[2][3] == -14.0f);
	Matrix3D self = rt;
	Matrix3D_TransposeMatrix(&self, &self);
	Check("transpose in place", self.row[0][1] == 1.0f && self.row[2][3] == -14.0f);

	// Assign copies all twelve values.
	Matrix3D copy;
	Matrix3D_Assign(&copy, &rt);
	bool same = true;
	for (int row = 0; row < 3; ++row) {
		for (int column = 0; column < 4; ++column) {
			same = same && copy.row[row][column] == rt.row[row][column];
		}
	}
	Check("assign", same);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
