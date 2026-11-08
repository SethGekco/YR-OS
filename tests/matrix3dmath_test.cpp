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
// VERIFIES 0x5AE630 (Matrix3D(12 floats), as Matrix3D_Set)
// VERIFIES 0x5AE690 (Matrix3D(4 vectors), as Matrix3D_SetColumns)
// VERIFIES 0x5AE6F0 (Matrix3D(float, float), as Matrix3D_MakeZXZ)
// VERIFIES 0x5AE750 (Matrix3D(Vector3D *, float), as Matrix3D_MakeAxisRotation)
// VERIFIES 0x5AEA70 (Scale(float, float, float))
// VERIFIES 0x5AEB50 (ShearYZ), VERIFIES 0x5AEBA0 (ShearXY), VERIFIES 0x5AEBF0 (ShearXZ)
// VERIFIES 0x5AEC40 (PreRotateX), VERIFIES 0x5AED50 (PreRotateY), VERIFIES 0x5AEE50 (PreRotateZ)
// VERIFIES 0x5AEF60 (RotateX(float)), VERIFIES 0x5AF080 (RotateY(float)), VERIFIES 0x5AF1A0 (RotateZ(float))
// VERIFIES 0x5AF240 (RotateZ(float, float))
// VERIFIES 0x5AF2C0 (GetXVal), VERIFIES 0x5AF310 (GetYVal), VERIFIES 0x5AF360 (GetZVal)
// VERIFIES 0x5AF3B0 (GetXRotation), VERIFIES 0x5AF410 (GetYRotation), VERIFIES 0x5AF470 (GetZRotation)
// VERIFIES 0x5AF710 (LookAt2)
// The angle forms are checked against the sine/cosine forms fed with the
// game's own tables, the rest against values worked out by hand.
#include "graphics/matrix3dmath.h"

#include "runtime/math.h"

#include <cmath>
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

	// The constructors.
	Matrix3D set;
	Matrix3D_Set(&set, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 9.0f, 10.0f, 11.0f, 12.0f);
	Check("set", set.row[0][0] == 1.0f && set.row[0][3] == 4.0f && set.row[1][2] == 7.0f && set.row[2][3] == 12.0f);
	Vector3D<float> const cx{1.0f, 2.0f, 3.0f};
	Vector3D<float> const cy{4.0f, 5.0f, 6.0f};
	Vector3D<float> const cz{7.0f, 8.0f, 9.0f};
	Vector3D<float> const cp{10.0f, 11.0f, 12.0f};
	Matrix3D_SetColumns(&set, &cx, &cy, &cz, &cp);
	Check("set columns", set.row[0][0] == 1.0f && set.row[0][2] == 3.0f && set.row[0][3] == 10.0f
		&& set.row[1][0] == 4.0f && set.row[1][3] == 11.0f && set.row[2][1] == 8.0f && set.row[2][3] == 12.0f);

	// Scale per axis, shears on the identity.
	Matrix3D s3;
	Matrix3D_MakeIdentity(&s3);
	Matrix3D_Scale(&s3, 2.0f, 3.0f, 4.0f);
	Check("scale xyz", s3.row[0][0] == 2.0f && s3.row[1][1] == 3.0f && s3.row[2][2] == 4.0f && s3.row[0][1] == 0.0f);
	Matrix3D_ShearYZ(&s3, 1.0f, 2.0f);
	Check("shear yz", s3.row[0][0] == 2.0f && s3.row[1][0] == 3.0f && s3.row[2][0] == 8.0f);
	Matrix3D_MakeIdentity(&s3);
	Matrix3D_ShearXY(&s3, 1.0f, 2.0f);
	Check("shear xy", s3.row[0][2] == 1.0f && s3.row[1][2] == 2.0f && s3.row[2][2] == 1.0f);
	Matrix3D_MakeIdentity(&s3);
	Matrix3D_ShearXZ(&s3, 1.0f, 2.0f);
	Check("shear xz", s3.row[0][1] == 1.0f && s3.row[1][1] == 1.0f && s3.row[2][1] == 2.0f);

	// The translation getters and the rotation getters of an untouched
	// frame.
	Matrix3D frame;
	Matrix3D_MakeIdentity(&frame);
	Matrix3D_Translate(&frame, 10.0f, 20.0f, 30.0f);
	Check("get vals", Matrix3D_GetXVal(&frame) == 10.0f && Matrix3D_GetYVal(&frame) == 20.0f && Matrix3D_GetZVal(&frame) == 30.0f);
	Matrix3D_MakeIdentity(&frame);
	Check("rotations of the identity", Matrix3D_GetXRotation(&frame) == 0.0 && Matrix3D_GetYRotation(&frame) == 0.0 && Matrix3D_GetZRotation(&frame) == 0.0);
	// The Y axis turned into Z by a quarter turn about X: atan2(1, 0).
	Matrix3D_Set(&frame, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
	Check("x rotation of a quarter turn", std::fabs(Matrix3D_GetXRotation(&frame) - 1.5707963) < 1e-3);
	Check("z rotation unchanged", Matrix3D_GetZRotation(&frame) == 0.0);

	// Angle rotations against the sine / cosine forms with the game's tables.
	float const angle = 0.5f;
	float const sine = static_cast<float>(Math::sin(angle));
	float const cosine = static_cast<float>(Math::cos(angle));
	Matrix3D byAngle = rt;
	Matrix3D bySinCos = rt;
	Matrix3D_RotateX(&byAngle, angle);
	Matrix3D_RotateX(&bySinCos, sine, cosine);
	Check("rotate x by angle", std::memcmp(&byAngle, &bySinCos, sizeof(Matrix3D)) == 0);
	byAngle = rt;
	bySinCos = rt;
	Matrix3D_RotateY(&byAngle, angle);
	Matrix3D_RotateY(&bySinCos, sine, cosine);
	Check("rotate y by angle", std::memcmp(&byAngle, &bySinCos, sizeof(Matrix3D)) == 0);
	byAngle = rt;
	bySinCos = rt;
	Matrix3D_RotateZ(&byAngle, angle);
	Matrix3D_RotateZ(&bySinCos, sine, cosine);
	Check("rotate z by angle", std::memcmp(&byAngle, &bySinCos, sizeof(Matrix3D)) == 0);
	Check("rotate z turns x into y", byAngle.row[0][0] == static_cast<float>(static_cast<long double>(rt.row[0][0]) * cosine + static_cast<long double>(rt.row[0][1]) * sine));

	// The pre-rotations act on the rows, translation included: a pure
	// translation turned about Z.
	Matrix3D_MakeIdentity(&frame);
	Matrix3D_Translate(&frame, 10.0f, 20.0f, 30.0f);
	Matrix3D_PreRotateZ(&frame, angle);
	long double const lc = Math::cos(angle);
	Check("pre-rotate z", frame.row[0][3] == static_cast<float>(10.0L * lc + 20.0L * -static_cast<long double>(sine))
		&& frame.row[1][3] == static_cast<float>(10.0L * sine + 20.0L * lc) && frame.row[2][3] == 30.0f
		&& frame.row[0][0] == static_cast<float>(lc) && frame.row[0][1] == -sine && frame.row[1][0] == sine);
	Matrix3D_MakeIdentity(&frame);
	Matrix3D_Translate(&frame, 10.0f, 20.0f, 30.0f);
	Matrix3D_PreRotateX(&frame, angle);
	Check("pre-rotate x", frame.row[0][3] == 10.0f && frame.row[1][3] == static_cast<float>(20.0L * lc + 30.0L * -static_cast<long double>(sine))
		&& frame.row[2][3] == static_cast<float>(20.0L * sine + 30.0L * lc));
	Matrix3D_MakeIdentity(&frame);
	Matrix3D_Translate(&frame, 10.0f, 20.0f, 30.0f);
	Matrix3D_PreRotateY(&frame, angle);
	Check("pre-rotate y", frame.row[0][3] == static_cast<float>(10.0L * lc + 30.0L * sine) && frame.row[1][3] == 20.0f
		&& frame.row[2][3] == static_cast<float>(30.0L * lc + 10.0L * -static_cast<long double>(sine)));

	// Matrix3D(float, float): Z, X, -Z in that order.
	Matrix3D zxz;
	Matrix3D_MakeZXZ(&zxz, 0.5f, 0.25f);
	Matrix3D steps;
	Matrix3D_MakeIdentity(&steps);
	Matrix3D_RotateZ(&steps, 0.5f);
	Matrix3D_RotateX(&steps, 0.25f);
	Matrix3D_RotateZ(&steps, -0.5f);
	Check("zxz", std::memcmp(&zxz, &steps, sizeof(Matrix3D)) == 0);

	// A rotation about the Z axis built from axis and angle.
	Vector3D<float> const zAxis{0.0f, 0.0f, 1.0f};
	Matrix3D axis;
	Matrix3D_MakeAxisRotation(&axis, &zAxis, angle);
	Check("axis rotation", axis.row[0][0] == cosine && axis.row[0][1] == -sine && axis.row[1][0] == sine && axis.row[1][1] == cosine
		&& axis.row[2][2] == 1.0f && axis.row[0][2] == 0.0f && axis.row[2][0] == 0.0f && axis.row[0][3] == 0.0f && axis.row[2][3] == 0.0f);

	// LookAt2 straight up the Z axis without roll.
	Vector3D<float> const from{1.0f, 2.0f, 3.0f};
	Vector3D<float> const to{1.0f, 2.0f, 13.0f};
	Matrix3D look;
	Matrix3D_LookAt2(&look, &from, &to, 0.0f);
	Check("look at: translation", look.row[0][3] == 1.0f && look.row[1][3] == 2.0f && look.row[2][3] == 3.0f);
	Check("look at: z column is the direction", look.row[0][2] == 0.0f && look.row[1][2] == 0.0f && look.row[2][2] == 1.0f);
	// The trigonometry tables step by about 0.0015 radians, so the
	// columns of a quarter turn are only that close to 0 and -1.
	bool const columns = std::fabs(look.row[0][1] + 1.0f) < 5e-3f && std::fabs(look.row[1][0] + 1.0f) < 5e-3f
		&& std::fabs(look.row[2][1]) < 5e-3f && std::fabs(look.row[0][0]) < 5e-3f && std::fabs(look.row[1][1]) < 5e-3f;
	if (!columns) {
		std::printf("  look rows: %g %g %g / %g %g %g / %g %g %g\n", look.row[0][0], look.row[0][1], look.row[0][2],
			look.row[1][0], look.row[1][1], look.row[1][2], look.row[2][0], look.row[2][1], look.row[2][2]);
	}
	Check("look at: the other columns", columns);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
