#include "graphics/matrix3d.h"
#include "graphics/voxeltables.h"

Matrix3D VoxelRampMatrix[21] = {};
Matrix3D VoxelDefaultMatrix = {}; // 0xB44318
Matrix3D VoxelCliffMatrix[4] = {}; // 0xB450B8

// gamemd 0x755C60 GetCliffMatrix(Matrix3D * out, int direction) (?)
// named by behavior, see the header
Matrix3D * GetCliffMatrix(Matrix3D * out, int direction)
{
	if (direction >= 4) {
		direction -= 4;
	}
	// Twelve dword copies (rep movsd); the output pointer comes back.
	*out = VoxelCliffMatrix[direction];
	return out;
}

// gamemd 0x754BE0 GetVoxelDefaultMatrix(Matrix3D * result) (?)
// named by behavior, see the header
Matrix3D * GetVoxelDefaultMatrix(Matrix3D * result)
{
	// Twelve dword copies (rep movsd); the result pointer comes back.
	*result = VoxelDefaultMatrix;
	return result;
}

// gamemd 0x7559B0 CopyVoxelRampMatrix(Matrix3D * out, int ramp)
// (?) named by behavior, see the header
void CopyVoxelRampMatrix(Matrix3D * out, int ramp)
{
	// Twelve dword copies from the table entry; no bound on `ramp`.
	*out = VoxelRampMatrix[ramp];
}

// gamemd 0x755990 CopyVoxelSlopeMatrix(int, Matrix3D *) (?)
void CopyVoxelSlopeMatrix(int slope, Matrix3D * out)
{
	*out = VoxelSlopeMatrix[slope]; // 0xB43F10, twelve dwords
}

#include "graphics/quaternion.h"
#include "runtime/fpu.h"
#include "runtime/math.h"

namespace {

// The x87 arithmetic of the two conversions: every operation rounds toward
// zero at double precision, and a value the original stores in a float
// variable is chopped to float.
double Mul(double a, double b) { return FPU::Chop_Multiply(a, b); }
double Add(double a, double b) { return FPU::Chop_Add(a, b); }
double Sub(double a, double b) { return FPU::Chop_Subtract(a, b); }
float Store(double value) { return FPU::Chop_To_Float(value); }

} // namespace

// gamemd 0x646980 Matrix3D::FromQuaternion(Matrix3D*, const Quaternion*)
void Matrix3D::FromQuaternion(Matrix3D * out, Quaternion const * quaternion)
{
	double const x = quaternion->X;
	double const y = quaternion->Y;
	double const z = quaternion->Z;
	double const w = quaternion->W;

	// The squares are stored as floats and reused across the diagonal.
	float const zz = Store(Mul(z, z));
	float const yy = Store(Mul(y, y));
	float sum = Store(Add(yy, zz));
	float cross;

	Matrix3D result;
	result.row[0][0] = Store(Sub(1.0, Add(sum, sum)));
	cross = Store(Sub(Mul(y, x), Mul(w, z)));
	result.row[0][1] = Store(Add(cross, cross));
	cross = Store(Add(Mul(x, z), Mul(w, y)));
	result.row[0][2] = Store(Add(cross, cross));
	result.row[0][3] = 0.0f;

	cross = Store(Add(Mul(w, z), Mul(y, x)));
	result.row[1][0] = Store(Add(cross, cross));
	float const xx = Store(Mul(x, x));
	sum = Store(Add(xx, zz));
	result.row[1][1] = Store(Sub(1.0, Add(sum, sum)));
	cross = Store(Sub(Mul(y, z), Mul(w, x)));
	result.row[1][2] = Store(Add(cross, cross));
	result.row[1][3] = 0.0f;

	cross = Store(Sub(Mul(x, z), Mul(w, y)));
	result.row[2][0] = Store(Add(cross, cross));
	cross = Store(Add(Mul(w, x), Mul(y, z)));
	result.row[2][1] = Store(Add(cross, cross));
	sum = Store(Add(xx, yy));
	result.row[2][2] = Store(Sub(1.0, Add(sum, sum)));
	result.row[2][3] = 0.0f;

	// Twelve dword copies from the stack temporary.
	*out = result;
}

// gamemd 0x646730 Matrix3D::ToQuaternion(Quaternion*, const Matrix3D*)
Quaternion * Matrix3D::ToQuaternion(Quaternion * out, Matrix3D const * matrix)
{
	// The matrix as the twelve floats the original indexes (row * 4 + col).
	float const * m = &matrix->row[0][0];
	float q[4] = {0.0f, 0.0f, 0.0f, 1.0f};

	// (m22 + m11) + m00, stored as a float before the tests.
	float const trace = Store(Add(Add(m[10], m[5]), m[0]));
	if (trace == 0.0f) {
		// Quirk: a zero trace is answered with the identity quaternion
		// before the diagonal is looked at.
		out->X = 0.0f;
		out->Y = 0.0f;
		out->Z = 0.0f;
		out->W = 1.0f;
		return out;
	}

	double w;
	if (trace <= 0.0f) {
		// The largest diagonal element decides the axis; the other two
		// follow cyclically.
		int const diagonal[3] = {0, 5, 10};
		int i = (m[0] < m[5]) ? 1 : 0;
		if (m[diagonal[i]] < m[10]) {
			i = 2;
		}
		int j;
		int k;
		if (i == 1) {
			j = 2;
			k = 0;
		} else if (i == 2) {
			j = 0;
			k = 1;
		} else {
			j = 1;
			k = 2;
		}
		double s = Math::sqrt(Add(Sub(m[diagonal[i]], Add(m[diagonal[k]], m[diagonal[j]])), 1.0));
		q[i] = Store(Mul(s, 0.5));
		s = FPU::Chop_Divide(0.5, s);
		w = Mul(Sub(m[j + k * 4], m[k + j * 4]), s);
		q[j] = Store(Mul(Add(m[i + j * 4], m[j + i * 4]), s));
		q[k] = Store(Mul(Add(m[i + k * 4], m[k + i * 4]), s));
	} else {
		double s = Math::sqrt(Add(trace, 1.0));
		w = Mul(s, 0.5);
		s = FPU::Chop_Divide(0.5, s);
		q[0] = Store(Mul(Sub(m[9], m[6]), s));
		q[1] = Store(Mul(Sub(m[2], m[8]), s));
		q[2] = Store(Mul(Sub(m[4], m[1]), s));
	}
	q[3] = Store(w);
	out->X = q[0];
	out->Y = q[1];
	out->Z = q[2];
	out->W = q[3];
	return out;
}
