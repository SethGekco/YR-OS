#include "graphics/quaternion.h"

#include "runtime/math.h"

// gamemd 0x646480 Quaternion::FromAxis(Quaternion*, const Vector3D<float>&, float)
Quaternion * Quaternion::FromAxis(Quaternion * result, Vector3D<float> const & axis, float angle)
{
	double x = axis.X;
	double y = axis.Y;
	double z = axis.Z;
	// The squared length is summed in float before the square root.
	float const squared = axis.X * axis.X + axis.Y * axis.Y + axis.Z * axis.Z;
	double const length = Math::sqrt(static_cast<double>(squared));
	if (length != 0.0) {
		x = static_cast<float>(x / length);
		y = static_cast<float>(y / length);
		z = static_cast<float>(z / length);
	}
	double const half = static_cast<double>(angle * 0.5f);
	double const s = Math::sin(half);
	double const c = Math::cos(half);
	result->X = static_cast<float>(x * s);
	result->Y = static_cast<float>(y * s);
	result->Z = static_cast<float>(z * s);
	result->W = static_cast<float>(c);
	return result;
}

// gamemd 0x646590 Quaternion::Slerp(Quaternion*, const Quaternion&, const Quaternion&, float)
Quaternion * Quaternion::Slerp(Quaternion * result, Quaternion const & a, Quaternion const & b, float t)
{
	float out[4] = {0.0f, 0.0f, 0.0f, 1.0f};
	float const * const from = &a.X;
	float const * const to = &b.X;
	// The dot product is summed in float.
	float const dot = a.X * b.X + a.Y * b.Y + a.Z * b.Z + a.W * b.W;
	if (dot + 1.0f <= 1e-05f) {
		// Opposite rotations: blended by the sines of the quarter turn.
		double const weightA = Math::sin(static_cast<double>((1.0f - t) * 1.5707964f));
		double const weightB = Math::sin(static_cast<double>(t * 1.5707964f));
		for (int i = 0; i < 4; ++i) {
			out[i] = static_cast<float>(from[i] * weightA + to[i] * weightB);
		}
	} else {
		double weightA;
		double weightB;
		if (1.0 - static_cast<double>(dot) <= 1e-05) {
			weightA = 1.0f - t;
			weightB = t;
		} else {
			double const theta = Math::acos(static_cast<double>(dot));
			double const sine = Math::sin(theta);
			weightA = static_cast<float>(Math::sin(static_cast<double>((1.0f - t) * static_cast<float>(theta))) / sine);
			weightB = Math::sin(static_cast<double>(t * static_cast<float>(theta))) / sine;
		}
		for (int i = 0; i < 4; ++i) {
			out[i] = static_cast<float>(from[i] * weightA + to[i] * weightB);
		}
	}
	result->X = out[0];
	result->Y = out[1];
	result->Z = out[2];
	result->W = out[3];
	return result;
}

// gamemd 0x645D20 Quaternion::Assign(Quaternion *, Quaternion const &) (?)
Quaternion * Quaternion::Assign(Quaternion * result, Quaternion const & other)
{
	X = other.X; // fld / fstp, float to float: the value is unchanged
	Y = other.Y;
	Z = other.Z;
	W = other.W;
	*result = *this;
	return result;
}
