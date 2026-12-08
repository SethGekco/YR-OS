#include "graphics/matrix3dmath.h"

#include "runtime/fpu.h"
#include "runtime/math.h"

namespace {

// The x87 arithmetic (fpu.h): each operation chopped to double, each float
// store chopped; a product of two floats is exact. The operands are taken
// in the original's order, which differs between rows and functions.
double Mul(double a, double b) { return FPU::Chop_Multiply(a, b); }
double Add(double a, double b) { return FPU::Chop_Add(a, b); }
double Sub(double a, double b) { return FPU::Chop_Subtract(a, b); }
double Div(double a, double b) { return FPU::Chop_Divide(a, b); }
float Store(double value) { return FPU::Chop_To_Float(value); }

// fcom(p) against 0.0 with only C3 tested afterwards: set when the two are
// equal, and also when they do not compare at all (a NaN).
bool ZeroOrUnordered(double value)
{
	return !(value < 0.0 || value > 0.0);
}

} // namespace

// gamemd 0x5AE860 Matrix3D::MakeIdentity()
void Matrix3D_MakeIdentity(Matrix3D * matrix)
{
	for (int row = 0; row < 3; ++row) {
		for (int column = 0; column < 4; ++column) {
			matrix->row[row][column] = (row == column) ? 1.0f : 0.0f;
		}
	}
}

// gamemd 0x5AE610 Matrix3D::Matrix3D(Matrix3D const &)
void Matrix3D_Assign(Matrix3D * matrix, Matrix3D const * other)
{
	*matrix = *other;
}

// gamemd 0x5AE5E0 Matrix3D::operator=(Matrix3D const &) (?)
Matrix3D * Matrix3D_OperatorAssign(Matrix3D * matrix, Matrix3D const * other)
{
	// Twelve dwords, one at a time (0x5AE610 copies them with rep movs).
	*matrix = *other;
	return matrix;
}

// gamemd 0x5AFC00 Matrix3D::Copy(Matrix3D *, Matrix3D const *) (?)
Matrix3D * Matrix3D_Copy(Matrix3D * matrix, Matrix3D const * other)
{
	*matrix = *other; // twelve dwords, rep movs
	return matrix;
}

// gamemd 0x5AE890 Matrix3D::Translate(float, float, float)
void Matrix3D_Translate(Matrix3D * matrix, float x, float y, float z)
{
	float (&r0)[4] = matrix->row[0];
	float (&r1)[4] = matrix->row[1];
	float (&r2)[4] = matrix->row[2];
	// The first row sums y, z, x; the other two x, y, z; the translation
	// is added last.
	r0[3] = Store(Add(Add(Add(Mul(y, r0[1]), Mul(z, r0[2])), Mul(x, r0[0])), r0[3]));
	r1[3] = Store(Add(Add(Add(Mul(x, r1[0]), Mul(y, r1[1])), Mul(z, r1[2])), r1[3]));
	r2[3] = Store(Add(Add(Add(Mul(x, r2[0]), Mul(y, r2[1])), Mul(z, r2[2])), r2[3]));
}

// gamemd 0x5AE8F0 Matrix3D::Translate(Vector3D<U> const &)
void Matrix3D_TranslateVector(Matrix3D * matrix, Vector3D<float> const * offset)
{
	// Axis by axis (TranslateX, Y, Z inlined): the first two rows' sums are
	// stored as floats between the axes; the last row's stays on the x87
	// through all three (stored after each too).
	float const x = offset->X;
	float const y = offset->Y;
	float const z = offset->Z;
	float (&r0)[4] = matrix->row[0];
	float (&r1)[4] = matrix->row[1];
	float (&r2)[4] = matrix->row[2];
	r0[3] = Store(Add(Mul(x, r0[0]), r0[3]));
	r1[3] = Store(Add(Mul(x, r1[0]), r1[3]));
	double last = Add(Mul(x, r2[0]), r2[3]);
	r2[3] = Store(last);
	r0[3] = Store(Add(Mul(y, r0[1]), r0[3]));
	r1[3] = Store(Add(Mul(y, r1[1]), r1[3]));
	last = Add(last, Mul(y, r2[1]));
	r2[3] = Store(last);
	r0[3] = Store(Add(Mul(z, r0[2]), r0[3]));
	r1[3] = Store(Add(Mul(z, r1[2]), r1[3]));
	last = Add(Mul(z, r2[2]), last);
	r2[3] = Store(last);
}

// gamemd 0x5AE980 Matrix3D::TranslateX(float)
void Matrix3D_TranslateX(Matrix3D * matrix, float x)
{
	for (int row = 0; row < 3; ++row) {
		float (&r)[4] = matrix->row[row];
		r[3] = Store(Add(Mul(x, r[0]), r[3]));
	}
}

// gamemd 0x5AE9B0 Matrix3D::TranslateY(float)
void Matrix3D_TranslateY(Matrix3D * matrix, float y)
{
	for (int row = 0; row < 3; ++row) {
		float (&r)[4] = matrix->row[row];
		r[3] = Store(Add(Mul(y, r[1]), r[3]));
	}
}

// gamemd 0x5AE9E0 Matrix3D::TranslateZ(float)
void Matrix3D_TranslateZ(Matrix3D * matrix, float z)
{
	for (int row = 0; row < 3; ++row) {
		float (&r)[4] = matrix->row[row];
		r[3] = Store(Add(Mul(z, r[2]), r[3]));
	}
}

// gamemd 0x5AEA10 Matrix3D::Scale(float)
void Matrix3D_Scale(Matrix3D * matrix, float factor)
{
	for (int column = 0; column < 3; ++column) {
		for (int row = 0; row < 3; ++row) {
			matrix->row[row][column] = Store(Mul(factor, matrix->row[row][column]));
		}
	}
}

// gamemd 0x5AEAD0 Matrix3D::ScaleX(float)
void Matrix3D_ScaleX(Matrix3D * matrix, float factor)
{
	for (int row = 0; row < 3; ++row) {
		matrix->row[row][0] = Store(Mul(factor, matrix->row[row][0]));
	}
}

// gamemd 0x5AEAF0 Matrix3D::ScaleY(float)
void Matrix3D_ScaleY(Matrix3D * matrix, float factor)
{
	for (int row = 0; row < 3; ++row) {
		matrix->row[row][1] = Store(Mul(factor, matrix->row[row][1]));
	}
}

// gamemd 0x5AEB20 Matrix3D::ScaleZ(float)
void Matrix3D_ScaleZ(Matrix3D * matrix, float factor)
{
	for (int row = 0; row < 3; ++row) {
		matrix->row[row][2] = Store(Mul(factor, matrix->row[row][2]));
	}
}

// gamemd 0x5AF000 Matrix3D::RotateX(float, float)
void Matrix3D_RotateX(Matrix3D * matrix, float sine, float cosine)
{
	for (int row = 0; row < 3; ++row) {
		float (&r)[4] = matrix->row[row];
		float const y = r[1];
		float const z = r[2];
		r[1] = Store(Add(Mul(z, sine), Mul(y, cosine)));
		r[2] = Store(Sub(Mul(z, cosine), Mul(y, sine)));
	}
}

// gamemd 0x5AF120 Matrix3D::RotateY(float, float)
void Matrix3D_RotateY(Matrix3D * matrix, float sine, float cosine)
{
	for (int row = 0; row < 3; ++row) {
		float (&r)[4] = matrix->row[row];
		float const x = r[0];
		float const z = r[2];
		r[0] = Store(Sub(Mul(x, cosine), Mul(z, sine)));
		r[2] = Store(Add(Mul(x, sine), Mul(z, cosine)));
	}
}

// gamemd 0x5AF4D0 Matrix3D::__RotateVector(Vector3D<float> *, Vector3D<float> *)
Vector3D<float> * Matrix3D_RotateVector(Vector3D<float> * result, Matrix3D const * matrix, Vector3D<float> const * vector)
{
	float const x = vector->X;
	float const y = vector->Y;
	float const z = vector->Z;
	float const (&r0)[4] = matrix->row[0];
	float const (&r1)[4] = matrix->row[1];
	float const (&r2)[4] = matrix->row[2];
	// The first row sums y, z, x; the other two y, x, z. Into locals
	// first, then the result.
	float const rx = Store(Add(Add(Mul(r0[1], y), Mul(r0[2], z)), Mul(x, r0[0])));
	float const ry = Store(Add(Add(Mul(r1[1], y), Mul(r1[0], x)), Mul(r1[2], z)));
	float const rz = Store(Add(Add(Mul(r2[1], y), Mul(r2[0], x)), Mul(r2[2], z)));
	result->X = rx;
	result->Y = ry;
	result->Z = rz;
	return result;
}

// gamemd 0x5AFB80 Matrix3D::MatrixApply(Vector3D<float> *, Matrix3D const *, Vector3D<float> const *)
Vector3D<float> * Matrix3D_MatrixApply(Vector3D<float> * result, Matrix3D const * matrix, Vector3D<float> const * vector)
{
	float const x = vector->X;
	float const y = vector->Y;
	float const z = vector->Z;
	float const (&r0)[4] = matrix->row[0];
	float const (&r1)[4] = matrix->row[1];
	float const (&r2)[4] = matrix->row[2];
	// The first row sums z, y, x; the other two x, z, y; the translation
	// last. Into locals first, then the result.
	float const rx = Store(Add(Add(Add(Mul(r0[2], z), Mul(r0[1], y)), Mul(r0[0], x)), r0[3]));
	float const ry = Store(Add(Add(Add(Mul(r1[0], x), Mul(r1[2], z)), Mul(r1[1], y)), r1[3]));
	float const rz = Store(Add(Add(Add(Mul(r2[0], x), Mul(r2[2], z)), Mul(r2[1], y)), r2[3]));
	result->X = rx;
	result->Y = ry;
	result->Z = rz;
	return result;
}

// gamemd 0x5AF980 Matrix3D::MatrixMultiply(Matrix3D *, Matrix3D const *, Matrix3D const *)
void Matrix3D_MatrixMultiply(Matrix3D * result, Matrix3D const * a, Matrix3D const * b)
{
	// Each element sums the products with a's third, second, then first
	// column (a's translation last in the fourth column), into a
	// temporary.
	Matrix3D temp;
	for (int row = 0; row < 3; ++row) {
		float const (&ar)[4] = a->row[row];
		for (int column = 0; column < 4; ++column) {
			double sum = Add(Add(Mul(ar[2], b->row[2][column]), Mul(ar[1], b->row[1][column])), Mul(ar[0], b->row[0][column]));
			if (column == 3) {
				sum = Add(sum, ar[3]);
			}
			temp.row[row][column] = Store(sum);
		}
	}
	*result = temp;
}

// gamemd 0x5AFC20 Matrix3D::TransposeMatrix(Matrix3D *, Matrix3D const *)
void Matrix3D_TransposeMatrix(Matrix3D * result, Matrix3D const * source)
{
	Matrix3D temp;
	float const (&s)[3][4] = source->row;
	for (int row = 0; row < 3; ++row) {
		for (int column = 0; column < 3; ++column) {
			temp.row[row][column] = s[column][row];
		}
	}
	// The new translation is -(R^T t), each summed as rows 0, 2, 1 of the
	// source, then negated (fchs).
	for (int row = 0; row < 3; ++row) {
		double const sum = Add(Add(Mul(s[0][row], s[0][3]), Mul(s[2][row], s[2][3])), Mul(s[1][row], s[1][3]));
		temp.row[row][3] = Store(-sum);
	}
	*result = temp;
}

// gamemd 0x5AE630 Matrix3D::Matrix3D(float, float, float, float, float, float, float, float, float, float, float, float)
void Matrix3D_Set(Matrix3D * matrix,
	float m00, float m01, float m02, float m03,
	float m10, float m11, float m12, float m13,
	float m20, float m21, float m22, float m23)
{
	matrix->row[0][0] = m00;
	matrix->row[0][1] = m01;
	matrix->row[0][2] = m02;
	matrix->row[0][3] = m03;
	matrix->row[1][0] = m10;
	matrix->row[1][1] = m11;
	matrix->row[1][2] = m12;
	matrix->row[1][3] = m13;
	matrix->row[2][0] = m20;
	matrix->row[2][1] = m21;
	matrix->row[2][2] = m22;
	matrix->row[2][3] = m23;
}

// gamemd 0x5AE690 Matrix3D::Matrix3D(Vector3D<float> const&, Vector3D<float> const&, Vector3D<float> const&, Vector3D<float> const&)
void Matrix3D_SetColumns(Matrix3D * matrix, Vector3D<float> const * x, Vector3D<float> const * y,
	Vector3D<float> const * z, Vector3D<float> const * position)
{
	matrix->row[0][0] = x->X;
	matrix->row[0][1] = x->Y;
	matrix->row[0][2] = x->Z;
	matrix->row[0][3] = position->X;
	matrix->row[1][0] = y->X;
	matrix->row[1][1] = y->Y;
	matrix->row[1][2] = y->Z;
	matrix->row[1][3] = position->Y;
	matrix->row[2][0] = z->X;
	matrix->row[2][1] = z->Y;
	matrix->row[2][2] = z->Z;
	matrix->row[2][3] = position->Z;
}

// gamemd 0x5AE6F0 Matrix3D::Matrix3D(float, float)
void Matrix3D_MakeZXZ(Matrix3D * matrix, float z, float x)
{
	// The identity written out, then the three rotations.
	Matrix3D_MakeIdentity(matrix);
	Matrix3D_RotateZ(matrix, z);
	Matrix3D_RotateX(matrix, x);
	Matrix3D_RotateZ(matrix, -z);
}

// gamemd 0x5AE750 Matrix3D::Matrix3D(Vector3D<float>*, float)
void Matrix3D_MakeAxisRotation(Matrix3D * matrix, Vector3D<float> const * axis, float angle)
{
	// The cosine is stored as a float, the sine kept on the x87; the
	// squares of the axis stay on the x87 too.
	float const c = Store(Math::cos(angle)); // 0x4CAD00
	double const s = Math::sin(angle);       // 0x4CACB0
	float const x = axis->X;
	float const y = axis->Y;
	float const z = axis->Z;
	float (&r0)[4] = matrix->row[0];
	float (&r1)[4] = matrix->row[1];
	float (&r2)[4] = matrix->row[2];
	double const xx = Mul(x, x);
	r0[0] = Store(Add(Mul(Sub(1.0, xx), c), xx));
	double const oneMinusC = Sub(1.0, c);
	r0[1] = Store(Sub(Mul(Mul(x, y), oneMinusC), Mul(s, z)));
	r0[2] = Store(Add(Mul(Mul(z, x), oneMinusC), Mul(s, y)));
	r0[3] = 0.0f;
	r1[0] = Store(Add(Mul(Mul(x, y), oneMinusC), Mul(s, z)));
	double const yy = Mul(y, y);
	r1[1] = Store(Add(Mul(Sub(1.0, yy), c), yy));
	r1[3] = 0.0f;
	r1[2] = Store(Sub(Mul(Mul(z, y), oneMinusC), Mul(s, x)));
	r2[0] = Store(Sub(Mul(Mul(z, x), oneMinusC), Mul(s, y)));
	r2[1] = Store(Add(Mul(Mul(z, y), oneMinusC), Mul(s, x)));
	double const zz = Mul(z, z);
	r2[3] = 0.0f;
	r2[2] = Store(Add(Mul(Sub(1.0, zz), c), zz));
}

// gamemd 0x5AEA70 Matrix3D::Scale(float, float, float)
void Matrix3D_Scale(Matrix3D * matrix, float x, float y, float z)
{
	for (int row = 0; row < 3; ++row) {
		matrix->row[row][0] = Store(Mul(x, matrix->row[row][0]));
	}
	for (int row = 0; row < 3; ++row) {
		matrix->row[row][1] = Store(Mul(y, matrix->row[row][1]));
	}
	for (int row = 0; row < 3; ++row) {
		matrix->row[row][2] = Store(Mul(z, matrix->row[row][2]));
	}
}

// gamemd 0x5AEB50 Matrix3D::ShearYZ(float, float)
void Matrix3D_ShearYZ(Matrix3D * matrix, float y, float z)
{
	for (int row = 0; row < 3; ++row) {
		float (&r)[4] = matrix->row[row];
		r[0] = Store(Add(Add(Mul(y, r[1]), Mul(z, r[2])), r[0]));
	}
}

// gamemd 0x5AEBA0 Matrix3D::ShearXY(float, float)
void Matrix3D_ShearXY(Matrix3D * matrix, float x, float y)
{
	float (&r0)[4] = matrix->row[0];
	float (&r1)[4] = matrix->row[1];
	float (&r2)[4] = matrix->row[2];
	// The first row sums y then x, the other two x then y.
	r0[2] = Store(Add(Add(Mul(y, r0[1]), Mul(x, r0[0])), r0[2]));
	r1[2] = Store(Add(Add(Mul(x, r1[0]), Mul(y, r1[1])), r1[2]));
	r2[2] = Store(Add(Add(Mul(x, r2[0]), Mul(y, r2[1])), r2[2]));
}

// gamemd 0x5AEBF0 Matrix3D::ShearXZ(float, float)
void Matrix3D_ShearXZ(Matrix3D * matrix, float x, float z)
{
	float (&r0)[4] = matrix->row[0];
	float (&r1)[4] = matrix->row[1];
	float (&r2)[4] = matrix->row[2];
	r0[1] = Store(Add(Add(Mul(z, r0[2]), Mul(x, r0[0])), r0[1]));
	r1[1] = Store(Add(Add(Mul(x, r1[0]), Mul(z, r1[2])), r1[1]));
	r2[1] = Store(Add(Add(Mul(x, r2[0]), Mul(z, r2[2])), r2[1]));
}

// gamemd 0x5AEC40 Matrix3D::PreRotateX(float)
void Matrix3D_PreRotateX(Matrix3D * matrix, float angle)
{
	// The sine is stored as a float (and negated, fchs), the cosine kept
	// on the x87; all four columns, translation included, from copies of
	// the two rows.
	float const s = Store(Math::sin(angle));
	double const c = Math::cos(angle);
	float const ns = -s;
	float (&r1)[4] = matrix->row[1];
	float (&r2)[4] = matrix->row[2];
	float const old1[4] = {r1[0], r1[1], r1[2], r1[3]};
	float const old2[4] = {r2[0], r2[1], r2[2], r2[3]};
	for (int column = 0; column < 4; ++column) {
		r1[column] = Store(Add(Mul(old2[column], ns), Mul(old1[column], c)));
	}
	for (int column = 0; column < 4; ++column) {
		r2[column] = Store(Add(Mul(old2[column], c), Mul(old1[column], s)));
	}
}

// gamemd 0x5AED50 Matrix3D::PreRotateY(float)
void Matrix3D_PreRotateY(Matrix3D * matrix, float angle)
{
	float const s = Store(Math::sin(angle));
	double const c = Math::cos(angle);
	float const ns = -s;
	float (&r0)[4] = matrix->row[0];
	float (&r2)[4] = matrix->row[2];
	float const old0[4] = {r0[0], r0[1], r0[2], r0[3]};
	float const old2[4] = {r2[0], r2[1], r2[2], r2[3]};
	for (int column = 0; column < 4; ++column) {
		r0[column] = Store(Add(Mul(old2[column], s), Mul(old0[column], c)));
	}
	for (int column = 0; column < 4; ++column) {
		r2[column] = Store(Add(Mul(old2[column], c), Mul(old0[column], ns)));
	}
}

// gamemd 0x5AEE50 Matrix3D::PreRotateZ(float)
void Matrix3D_PreRotateZ(Matrix3D * matrix, float angle)
{
	float const s = Store(Math::sin(angle));
	double const c = Math::cos(angle);
	float const ns = -s;
	float (&r0)[4] = matrix->row[0];
	float (&r1)[4] = matrix->row[1];
	float const old0[4] = {r0[0], r0[1], r0[2], r0[3]};
	float const old1[4] = {r1[0], r1[1], r1[2], r1[3]};
	for (int column = 0; column < 4; ++column) {
		r0[column] = Store(Add(Mul(old1[column], ns), Mul(old0[column], c)));
	}
	for (int column = 0; column < 4; ++column) {
		r1[column] = Store(Add(Mul(old1[column], c), Mul(old0[column], s)));
	}
}

// gamemd 0x5AEF60 Matrix3D::RotateX(float)
void Matrix3D_RotateX(Matrix3D * matrix, float angle)
{
	// Sine first (stored as a float), then cosine (kept on the x87); the
	// rotation part only.
	float const s = Store(Math::sin(angle));
	double const c = Math::cos(angle);
	for (int row = 0; row < 3; ++row) {
		float (&r)[4] = matrix->row[row];
		float const y = r[1];
		float const z = r[2];
		r[1] = Store(Add(Mul(y, c), Mul(z, s)));
		r[2] = Store(Sub(Mul(z, c), Mul(y, s)));
	}
}

// gamemd 0x5AF080 Matrix3D::RotateY(float)
void Matrix3D_RotateY(Matrix3D * matrix, float angle)
{
	float const s = Store(Math::sin(angle));
	double const c = Math::cos(angle);
	for (int row = 0; row < 3; ++row) {
		float (&r)[4] = matrix->row[row];
		float const x = r[0];
		float const z = r[2];
		r[0] = Store(Sub(Mul(x, c), Mul(z, s)));
		r[2] = Store(Add(Mul(z, c), Mul(x, s)));
	}
}

// gamemd 0x5AF1A0 Matrix3D::RotateZ(float)
void Matrix3D_RotateZ(Matrix3D * matrix, float angle)
{
	// Cosine first here (stored as a float), then sine (kept).
	float const c = Store(Math::cos(angle));
	double const s = Math::sin(angle);
	for (int row = 0; row < 3; ++row) {
		float (&r)[4] = matrix->row[row];
		float const x = r[0];
		float const y = r[1];
		r[0] = Store(Add(Mul(y, s), Mul(x, c)));
		r[1] = Store(Sub(Mul(y, c), Mul(x, s)));
	}
}

// gamemd 0x5AF240 Matrix3D::RotateZ(float, float)
void Matrix3D_RotateZ(Matrix3D * matrix, float sine, float cosine)
{
	for (int row = 0; row < 3; ++row) {
		float (&r)[4] = matrix->row[row];
		float const x = r[0];
		float const y = r[1];
		r[0] = Store(Add(Mul(y, sine), Mul(x, cosine)));
		r[1] = Store(Sub(Mul(y, cosine), Mul(x, sine)));
	}
}

namespace {

// MatrixApply of a fixed vector, as the getters below do it.
Vector3D<float> Apply(Matrix3D const * matrix, float x, float y, float z)
{
	Vector3D<float> const vector{x, y, z};
	Vector3D<float> result{};
	Matrix3D_MatrixApply(&result, matrix, &vector);
	return result;
}

} // namespace

// gamemd 0x5AF2C0 Matrix3D::GetXVal()
float Matrix3D_GetXVal(Matrix3D const * matrix)
{
	return Apply(matrix, 0.0f, 0.0f, 0.0f).X;
}

// gamemd 0x5AF310 Matrix3D::GetYVal()
float Matrix3D_GetYVal(Matrix3D const * matrix)
{
	return Apply(matrix, 0.0f, 0.0f, 0.0f).Y;
}

// gamemd 0x5AF360 Matrix3D::GetZVal()
float Matrix3D_GetZVal(Matrix3D const * matrix)
{
	return Apply(matrix, 0.0f, 0.0f, 0.0f).Z;
}

// gamemd 0x5AF3B0 Matrix3D::GetXRotation()
double Matrix3D_GetXRotation(Matrix3D const * matrix)
{
	// The transformed Y axis: atan2 of its Z over its Y.
	Vector3D<float> const v = Apply(matrix, 0.0f, 1.0f, 0.0f);
	return Math::atan2(v.Z, v.Y);
}

// gamemd 0x5AF410 Matrix3D::GetYRotation()
double Matrix3D_GetYRotation(Matrix3D const * matrix)
{
	// The transformed Z axis: atan2 of its X over its Z.
	Vector3D<float> const v = Apply(matrix, 0.0f, 0.0f, 1.0f);
	return Math::atan2(v.X, v.Z);
}

// gamemd 0x5AF470 Matrix3D::GetZRotation()
double Matrix3D_GetZRotation(Matrix3D const * matrix)
{
	// The transformed X axis: atan2 of its Y over its X.
	Vector3D<float> const v = Apply(matrix, 1.0f, 0.0f, 0.0f);
	return Math::atan2(v.Y, v.X);
}

// gamemd 0x5AF710 Matrix3D::LookAt2(Vector3D<float>&, Vector3D<float>&, float)
void Matrix3D_LookAt2(Matrix3D * matrix, Vector3D<float> const * from, Vector3D<float> const * to, float roll)
{
	// The direction, stored as floats.
	float dx = Store(Sub(to->X, from->X));
	float dy = Store(Sub(to->Y, from->Y));
	float dz = Store(Sub(to->Z, from->Z));
	// Yaw: atan2(dy, dx), 0 when each is zero or unordered (fcomp 0.0f /
	// test ah, 0x40). Pitch: atan2(-dz, the root of dx dx + dy dy, the
	// first square unstored). Both stored as floats; so are the sines and
	// cosines, but for the roll's sine.
	float yaw = 0.0f;
	if (!(ZeroOrUnordered(dy) && ZeroOrUnordered(dx))) {
		yaw = Store(Math::atan2(dy, dx)); // 0x4CAE30
	}
	float const yy = Store(Mul(dy, dy));
	double const xxWide = Mul(dx, dx);
	float const xx = Store(xxWide);
	double const ground = Math::sqrt(Add(xxWide, yy)); // 0x4CAC40, kept a double
	float const pitch = Store(Math::atan2(-dz, ground));
	float const cosYaw = Store(Math::cos(yaw));
	float const sinYaw = Store(Math::sin(yaw));
	float const cosPitch = Store(Math::cos(pitch));
	float const sinPitch = Store(Math::sin(pitch));
	float const cosRoll = Store(Math::cos(roll));
	double const sinRoll = Math::sin(roll);
	double const t = Mul(cosRoll, sinPitch);
	float const f1 = Store(Add(Mul(t, cosYaw), Mul(sinRoll, sinYaw)));
	float const f2 = Store(Sub(Mul(t, sinYaw), Mul(sinRoll, cosYaw)));
	float const f4 = Store(Mul(cosRoll, cosPitch));
	// The direction normalized: its length from dz dz (unstored) and the
	// two stored squares; left alone when that is zero or unordered.
	double const length = Math::sqrt(Add(Add(Mul(dz, dz), xx), yy));
	if (!ZeroOrUnordered(length)) {
		dx = Store(Div(dx, length));
		dy = Store(Div(dy, length));
		dz = Store(Div(dz, length));
	}
	float (&r0)[4] = matrix->row[0];
	float (&r1)[4] = matrix->row[1];
	float (&r2)[4] = matrix->row[2];
	float const m00 = Store(Sub(Mul(dy, f4), Mul(dz, f2)));
	float const m10 = Store(Sub(Mul(dz, f1), Mul(dx, f4)));
	float const m20 = Store(Sub(Mul(dx, f2), Mul(dy, f1)));
	r0[1] = f1;
	r0[2] = dx;
	r0[0] = m00;
	r0[3] = from->X;
	r1[0] = m10;
	r1[1] = f2;
	r1[2] = dy;
	r1[3] = from->Y;
	r2[0] = m20;
	r2[1] = f4;
	r2[2] = dz;
	r2[3] = from->Z;
}

// gamemd 0x5AF550 Matrix3D::LookAt1(Vector3D<float>&, Vector3D<float>&, float)
void Matrix3D_LookAt1(Matrix3D * matrix, Vector3D<float> const * from, Vector3D<float> const * to, float roll)
{
	// The direction. X and Y are stored as floats at once. Z is stored too,
	// but its square is taken with the unstored difference still on the x87
	// stack: the unrounded value times the stored one.
	float const dx = FPU::Chop_To_Float(FPU::Chop_Subtract(to->X, from->X));
	float const dy = FPU::Chop_To_Float(FPU::Chop_Subtract(to->Y, from->Y));
	double const dzWide = FPU::Chop_Subtract(to->Z, from->Z);
	float const dz = FPU::Chop_To_Float(dzWide);
	float const zz = FPU::Chop_To_Float(FPU::Chop_Multiply(dzWide, dz));
	float const xx = FPU::Chop_To_Float(FPU::Chop_Multiply(dx, dx));
	// The length of the direction, narrowed to a float, and of its part in
	// the X-Z plane, which stays on the stack (the two squares stored
	// above are reused; the Y square is not stored).
	float const length = FPU::Chop_To_Float(
		Math::sqrt(FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(dy, dy), xx), zz)));
	double const flat = Math::sqrt(FPU::Chop_Add(xx, zz));

	// The climb: sine dy / length, cosine flat / length; none when the
	// direction has no length.
	float climbSine = 0.0f;
	float climbCosine = 1.0f;
	if (!ZeroOrUnordered(length)) {
		climbSine = FPU::Chop_To_Float(FPU::Chop_Divide(dy, length));
		climbCosine = FPU::Chop_To_Float(FPU::Chop_Divide(flat, length));
	}
	// The heading: sine dx / flat, cosine dz / flat; none when the
	// direction is straight up or down.
	float headingSine = 0.0f;
	float headingCosine = 1.0f;
	if (!ZeroOrUnordered(flat)) {
		headingSine = FPU::Chop_To_Float(FPU::Chop_Divide(dx, flat));
		headingCosine = FPU::Chop_To_Float(FPU::Chop_Divide(dz, flat));
	}

	// The identity, moved to `from`: MakeIdentity and the one-axis-at-a-time
	// Translate, both inlined. Each coordinate is added to a zero on the
	// way, so a negative zero arrives as a positive one.
	Matrix3D_MakeIdentity(matrix);
	matrix->row[0][3] = from->X + 0.0f;
	matrix->row[1][3] = from->Y + 0.0f;
	matrix->row[2][3] = 0.0f + from->Z;

	Matrix3D_RotateY(matrix, headingSine, headingCosine);
	Matrix3D_RotateX(matrix, -climbSine, climbCosine);
	Matrix3D_RotateZ(matrix, roll);
}
