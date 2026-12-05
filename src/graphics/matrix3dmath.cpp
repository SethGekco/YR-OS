#include "graphics/matrix3dmath.h"

#include "runtime/fpu.h"
#include "runtime/math.h"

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
	long double const lx = x;
	long double const ly = y;
	long double const lz = z;
	float (&r0)[4] = matrix->row[0];
	float (&r1)[4] = matrix->row[1];
	float (&r2)[4] = matrix->row[2];
	// The first row sums x, z, y; the other two z, y, x.
	r0[3] = static_cast<float>(lx * r0[0] + lz * r0[2] + ly * r0[1] + r0[3]);
	r1[3] = static_cast<float>(lz * r1[2] + ly * r1[1] + lx * r1[0] + r1[3]);
	r2[3] = static_cast<float>(lz * r2[2] + ly * r2[1] + lx * r2[0] + r2[3]);
}

// gamemd 0x5AE8F0 Matrix3D::Translate(Vector3D<U> const &)
void Matrix3D_TranslateVector(Matrix3D * matrix, Vector3D<float> const * offset)
{
	// Axis by axis, with a float store between: TranslateX, Y, Z inlined.
	for (int axis = 0; axis < 3; ++axis) {
		long double const v = axis == 0 ? offset->X : axis == 1 ? offset->Y : offset->Z;
		for (int row = 0; row < 3; ++row) {
			float (&r)[4] = matrix->row[row];
			r[3] = static_cast<float>(v * r[axis] + r[3]);
		}
	}
}

// gamemd 0x5AE980 Matrix3D::TranslateX(float)
void Matrix3D_TranslateX(Matrix3D * matrix, float x)
{
	long double const v = x;
	for (int row = 0; row < 3; ++row) {
		float (&r)[4] = matrix->row[row];
		r[3] = static_cast<float>(v * r[0] + r[3]);
	}
}

// gamemd 0x5AE9B0 Matrix3D::TranslateY(float)
void Matrix3D_TranslateY(Matrix3D * matrix, float y)
{
	long double const v = y;
	for (int row = 0; row < 3; ++row) {
		float (&r)[4] = matrix->row[row];
		r[3] = static_cast<float>(v * r[1] + r[3]);
	}
}

// gamemd 0x5AE9E0 Matrix3D::TranslateZ(float)
void Matrix3D_TranslateZ(Matrix3D * matrix, float z)
{
	long double const v = z;
	for (int row = 0; row < 3; ++row) {
		float (&r)[4] = matrix->row[row];
		r[3] = static_cast<float>(v * r[2] + r[3]);
	}
}

// gamemd 0x5AEA10 Matrix3D::Scale(float)
void Matrix3D_Scale(Matrix3D * matrix, float factor)
{
	long double const f = factor;
	for (int column = 0; column < 3; ++column) {
		for (int row = 0; row < 3; ++row) {
			matrix->row[row][column] = static_cast<float>(f * matrix->row[row][column]);
		}
	}
}

// gamemd 0x5AEAD0 Matrix3D::ScaleX(float)
void Matrix3D_ScaleX(Matrix3D * matrix, float factor)
{
	long double const f = factor;
	for (int row = 0; row < 3; ++row) {
		matrix->row[row][0] = static_cast<float>(f * matrix->row[row][0]);
	}
}

// gamemd 0x5AEAF0 Matrix3D::ScaleY(float)
void Matrix3D_ScaleY(Matrix3D * matrix, float factor)
{
	long double const f = factor;
	for (int row = 0; row < 3; ++row) {
		matrix->row[row][1] = static_cast<float>(f * matrix->row[row][1]);
	}
}

// gamemd 0x5AEB20 Matrix3D::ScaleZ(float)
void Matrix3D_ScaleZ(Matrix3D * matrix, float factor)
{
	long double const f = factor;
	for (int row = 0; row < 3; ++row) {
		matrix->row[row][2] = static_cast<float>(f * matrix->row[row][2]);
	}
}

// gamemd 0x5AF000 Matrix3D::RotateX(float, float)
void Matrix3D_RotateX(Matrix3D * matrix, float sine, float cosine)
{
	long double const s = sine;
	long double const c = cosine;
	for (int row = 0; row < 3; ++row) {
		float (&r)[4] = matrix->row[row];
		long double const y = r[1];
		r[1] = static_cast<float>(y * c + r[2] * s);
		r[2] = static_cast<float>(r[2] * c - y * s);
	}
}

// gamemd 0x5AF120 Matrix3D::RotateY(float, float)
void Matrix3D_RotateY(Matrix3D * matrix, float sine, float cosine)
{
	long double const s = sine;
	long double const c = cosine;
	for (int row = 0; row < 3; ++row) {
		float (&r)[4] = matrix->row[row];
		long double const x = r[0];
		r[0] = static_cast<float>(x * c - r[2] * s);
		r[2] = static_cast<float>(r[2] * c + x * s);
	}
}

// gamemd 0x5AF4D0 Matrix3D::__RotateVector(Vector3D<float> *, Vector3D<float> *)
void Matrix3D_RotateVector(Vector3D<float> * result, Matrix3D const * matrix, Vector3D<float> const * vector)
{
	long double const x = vector->X;
	long double const y = vector->Y;
	long double const z = vector->Z;
	float const (&r0)[4] = matrix->row[0];
	float const (&r1)[4] = matrix->row[1];
	float const (&r2)[4] = matrix->row[2];
	// The first row sums x, z, y; the other two z, x, y.
	result->X = static_cast<float>(x * r0[0] + r0[2] * z + r0[1] * y);
	result->Y = static_cast<float>(r1[2] * z + r1[0] * x + r1[1] * y);
	result->Z = static_cast<float>(r2[2] * z + r2[0] * x + r2[1] * y);
}

// gamemd 0x5AFB80 Matrix3D::MatrixApply(Vector3D<float> *, Matrix3D const *, Vector3D<float> const *)
void Matrix3D_MatrixApply(Vector3D<float> * result, Matrix3D const * matrix, Vector3D<float> const * vector)
{
	// The sums are formed in the original's order, which differs between
	// the first row and the other two.
	long double const x = vector->X;
	long double const y = vector->Y;
	long double const z = vector->Z;
	float const (&r0)[4] = matrix->row[0];
	float const (&r1)[4] = matrix->row[1];
	float const (&r2)[4] = matrix->row[2];

	result->X = static_cast<float>(r0[0] * x + r0[1] * y + r0[2] * z + r0[3]);
	result->Y = static_cast<float>(r1[1] * y + r1[2] * z + r1[0] * x + r1[3]);
	result->Z = static_cast<float>(r2[1] * y + r2[2] * z + r2[0] * x + r2[3]);
}

// gamemd 0x5AF980 Matrix3D::MatrixMultiply(Matrix3D *, Matrix3D const *, Matrix3D const *)
void Matrix3D_MatrixMultiply(Matrix3D * result, Matrix3D const * a, Matrix3D const * b)
{
	Matrix3D temp;
	for (int row = 0; row < 3; ++row) {
		float const (&ar)[4] = a->row[row];
		for (int column = 0; column < 4; ++column) {
			long double sum = static_cast<long double>(ar[0]) * b->row[0][column]
				+ static_cast<long double>(ar[1]) * b->row[1][column]
				+ static_cast<long double>(ar[2]) * b->row[2][column];
			if (column == 3) {
				sum += ar[3];
			}
			temp.row[row][column] = static_cast<float>(sum);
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
	// The new translation is -(R^T t), each summed as rows 1, 2, 0 of the
	// source.
	for (int row = 0; row < 3; ++row) {
		long double const sum = static_cast<long double>(s[1][row]) * s[1][3]
			+ static_cast<long double>(s[2][row]) * s[2][3]
			+ static_cast<long double>(s[0][row]) * s[0][3];
		temp.row[row][3] = static_cast<float>(-sum);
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
	// The cosine is stored as a float, the sine kept on the stack.
	float const c = static_cast<float>(Math::cos(angle));
	long double const s = Math::sin(angle);
	long double const x = axis->X;
	long double const y = axis->Y;
	long double const z = axis->Z;
	long double const oneMinusC = 1.0L - c;
	float (&r0)[4] = matrix->row[0];
	float (&r1)[4] = matrix->row[1];
	float (&r2)[4] = matrix->row[2];
	float const xx = static_cast<float>(x * x);
	r0[0] = static_cast<float>((1.0L - xx) * c + xx);
	r0[1] = static_cast<float>(x * y * oneMinusC - s * z);
	r0[3] = 0.0f;
	r0[2] = static_cast<float>(s * y + z * x * oneMinusC);
	r1[0] = static_cast<float>(s * z + x * y * oneMinusC);
	float const yy = static_cast<float>(y * y);
	r1[1] = static_cast<float>((1.0L - yy) * c + yy);
	r1[3] = 0.0f;
	r1[2] = static_cast<float>(z * y * oneMinusC - s * x);
	r2[0] = static_cast<float>(z * x * oneMinusC - s * y);
	r2[1] = static_cast<float>(s * x + z * y * oneMinusC);
	float const zz = static_cast<float>(z * z);
	r2[3] = 0.0f;
	r2[2] = static_cast<float>((1.0L - zz) * c + zz);
}

// gamemd 0x5AEA70 Matrix3D::Scale(float, float, float)
void Matrix3D_Scale(Matrix3D * matrix, float x, float y, float z)
{
	for (int row = 0; row < 3; ++row) {
		matrix->row[row][0] = static_cast<float>(static_cast<long double>(x) * matrix->row[row][0]);
	}
	for (int row = 0; row < 3; ++row) {
		matrix->row[row][1] = static_cast<float>(static_cast<long double>(y) * matrix->row[row][1]);
	}
	for (int row = 0; row < 3; ++row) {
		matrix->row[row][2] = static_cast<float>(static_cast<long double>(z) * matrix->row[row][2]);
	}
}

// gamemd 0x5AEB50 Matrix3D::ShearYZ(float, float)
void Matrix3D_ShearYZ(Matrix3D * matrix, float y, float z)
{
	long double const ly = y;
	long double const lz = z;
	for (int row = 0; row < 3; ++row) {
		float (&r)[4] = matrix->row[row];
		r[0] = static_cast<float>(lz * r[2] + ly * r[1] + r[0]);
	}
}

// gamemd 0x5AEBA0 Matrix3D::ShearXY(float, float)
void Matrix3D_ShearXY(Matrix3D * matrix, float x, float y)
{
	long double const lx = x;
	long double const ly = y;
	float (&r0)[4] = matrix->row[0];
	float (&r1)[4] = matrix->row[1];
	float (&r2)[4] = matrix->row[2];
	// The first row sums x then y, the other two y then x.
	r0[2] = static_cast<float>(lx * r0[0] + ly * r0[1] + r0[2]);
	r1[2] = static_cast<float>(ly * r1[1] + lx * r1[0] + r1[2]);
	r2[2] = static_cast<float>(ly * r2[1] + lx * r2[0] + r2[2]);
}

// gamemd 0x5AEBF0 Matrix3D::ShearXZ(float, float)
void Matrix3D_ShearXZ(Matrix3D * matrix, float x, float z)
{
	long double const lx = x;
	long double const lz = z;
	float (&r0)[4] = matrix->row[0];
	float (&r1)[4] = matrix->row[1];
	float (&r2)[4] = matrix->row[2];
	r0[1] = static_cast<float>(lx * r0[0] + lz * r0[2] + r0[1]);
	r1[1] = static_cast<float>(lz * r1[2] + lx * r1[0] + r1[1]);
	r2[1] = static_cast<float>(lz * r2[2] + lx * r2[0] + r2[1]);
}

// gamemd 0x5AEC40 Matrix3D::PreRotateX(float)
void Matrix3D_PreRotateX(Matrix3D * matrix, float angle)
{
	// The sine is stored as a float, the cosine kept on the stack; all four
	// columns, translation included.
	float const s = static_cast<float>(Math::sin(angle));
	long double const c = Math::cos(angle);
	long double const ns = -static_cast<long double>(s);
	float (&r1)[4] = matrix->row[1];
	float (&r2)[4] = matrix->row[2];
	float const old1[4] = {r1[0], r1[1], r1[2], r1[3]};
	for (int column = 0; column < 4; ++column) {
		r1[column] = static_cast<float>(old1[column] * c + r2[column] * ns);
	}
	for (int column = 0; column < 4; ++column) {
		r2[column] = static_cast<float>(old1[column] * s + r2[column] * c);
	}
}

// gamemd 0x5AED50 Matrix3D::PreRotateY(float)
void Matrix3D_PreRotateY(Matrix3D * matrix, float angle)
{
	float const s = static_cast<float>(Math::sin(angle));
	long double const c = Math::cos(angle);
	long double const ns = -static_cast<long double>(s);
	float (&r0)[4] = matrix->row[0];
	float (&r2)[4] = matrix->row[2];
	float const old0[4] = {r0[0], r0[1], r0[2], r0[3]};
	for (int column = 0; column < 4; ++column) {
		r0[column] = static_cast<float>(old0[column] * c + r2[column] * s);
	}
	for (int column = 0; column < 4; ++column) {
		r2[column] = static_cast<float>(r2[column] * c + old0[column] * ns);
	}
}

// gamemd 0x5AEE50 Matrix3D::PreRotateZ(float)
void Matrix3D_PreRotateZ(Matrix3D * matrix, float angle)
{
	float const s = static_cast<float>(Math::sin(angle));
	long double const c = Math::cos(angle);
	long double const ns = -static_cast<long double>(s);
	float (&r0)[4] = matrix->row[0];
	float (&r1)[4] = matrix->row[1];
	float const old0[4] = {r0[0], r0[1], r0[2], r0[3]};
	for (int column = 0; column < 4; ++column) {
		r0[column] = static_cast<float>(old0[column] * c + r1[column] * ns);
	}
	for (int column = 0; column < 4; ++column) {
		r1[column] = static_cast<float>(old0[column] * s + r1[column] * c);
	}
}

// gamemd 0x5AEF60 Matrix3D::RotateX(float)
void Matrix3D_RotateX(Matrix3D * matrix, float angle)
{
	// Sine first (stored as a float), then cosine; the rotation part only.
	float const s = static_cast<float>(Math::sin(angle));
	long double const c = Math::cos(angle);
	for (int row = 0; row < 3; ++row) {
		float (&r)[4] = matrix->row[row];
		long double const y = r[1];
		r[1] = static_cast<float>(r[2] * s + y * c);
		r[2] = static_cast<float>(r[2] * c - y * s);
	}
}

// gamemd 0x5AF080 Matrix3D::RotateY(float)
void Matrix3D_RotateY(Matrix3D * matrix, float angle)
{
	float const s = static_cast<float>(Math::sin(angle));
	long double const c = Math::cos(angle);
	for (int row = 0; row < 3; ++row) {
		float (&r)[4] = matrix->row[row];
		long double const x = r[0];
		r[0] = static_cast<float>(x * c - r[2] * s);
		r[2] = static_cast<float>(x * s + r[2] * c);
	}
}

// gamemd 0x5AF1A0 Matrix3D::RotateZ(float)
void Matrix3D_RotateZ(Matrix3D * matrix, float angle)
{
	// Cosine first here (stored as a float), then sine.
	float const c = static_cast<float>(Math::cos(angle));
	long double const s = Math::sin(angle);
	for (int row = 0; row < 3; ++row) {
		float (&r)[4] = matrix->row[row];
		long double const x = r[0];
		r[0] = static_cast<float>(x * c + r[1] * s);
		r[1] = static_cast<float>(r[1] * c - x * s);
	}
}

// gamemd 0x5AF240 Matrix3D::RotateZ(float, float)
void Matrix3D_RotateZ(Matrix3D * matrix, float sine, float cosine)
{
	long double const s = sine;
	long double const c = cosine;
	for (int row = 0; row < 3; ++row) {
		float (&r)[4] = matrix->row[row];
		long double const x = r[0];
		r[0] = static_cast<float>(x * c + r[1] * s);
		r[1] = static_cast<float>(r[1] * c - x * s);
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
	// The direction, in floats.
	float dx = to->X - from->X;
	float dy = to->Y - from->Y;
	float dz = to->Z - from->Z;
	// Yaw: atan2(dy, dx), 0 when both are zero. Pitch: atan2(-dz, length
	// of the ground projection). Both narrowed to floats.
	float yaw = 0.0f;
	if (!(dy == 0.0f && dx == 0.0f)) {
		yaw = static_cast<float>(Math::atan2(dy, dx));
	}
	float const ground = static_cast<float>(Math::sqrt(static_cast<double>(dx * dx + dy * dy)));
	float const pitch = static_cast<float>(Math::atan2(-dz, ground));
	float const cosYaw = static_cast<float>(Math::cos(yaw));
	float const sinYaw = static_cast<float>(Math::sin(yaw));
	float const cosPitch = static_cast<float>(Math::cos(pitch));
	float const sinPitch = static_cast<float>(Math::sin(pitch));
	long double const cosRoll = Math::cos(roll);
	long double const sinRoll = Math::sin(roll);
	long double const t = static_cast<long double>(static_cast<float>(cosRoll)) * sinPitch;
	float const f1 = static_cast<float>(sinRoll * sinYaw + t * cosYaw);
	float const f2 = static_cast<float>(t * sinYaw - sinRoll * cosYaw);
	float const f4 = static_cast<float>(cosRoll) * cosPitch;
	// The direction normalized (left alone when its length is zero).
	long double const length = Math::sqrt(static_cast<double>(dz * dz + dx * dx + dy * dy));
	if (length != 0.0L) {
		dx = static_cast<float>(dx / length);
		dy = static_cast<float>(dy / length);
		dz = static_cast<float>(dz / length);
	}
	float (&r0)[4] = matrix->row[0];
	float (&r1)[4] = matrix->row[1];
	float (&r2)[4] = matrix->row[2];
	r0[1] = f1;
	r0[2] = dx;
	r0[0] = dy * f4 - dz * f2;
	r0[3] = from->X;
	r1[0] = dz * f1 - dx * f4;
	r1[1] = f2;
	r1[2] = dy;
	r1[3] = from->Y;
	r2[0] = dx * f2 - dy * f1;
	r2[1] = f4;
	r2[2] = dz;
	r2[3] = from->Z;
}

namespace {

// fcom against 0.0 with only C3 tested afterwards: set when the two are
// equal, and also when they do not compare at all (a NaN).
bool ZeroOrUnordered(double value)
{
	return !(value < 0.0 || value > 0.0);
}

} // namespace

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
