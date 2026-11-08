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

// gamemd 0x5AFB80 Matrix3D::MatrixApply(Vector3D<float> *, Matrix3D const *, Vector3D<float> const *)
void Matrix3D_MatrixApply(Vector3D<float> * result, Matrix3D const * matrix, Vector3D<float> const * vector)
{
	// The original keeps every product and sum on the x87 stack (extended
	// precision) and stores once per component; long double stands in for
	// that here. The sums are formed in the original's order, which differs
	// between the first row and the other two.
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
