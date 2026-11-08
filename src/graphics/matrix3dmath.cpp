#include "graphics/matrix3dmath.h"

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
