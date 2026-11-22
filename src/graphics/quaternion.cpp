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

#include "runtime/fpu.h"

// gamemd 0x645D00 Quaternion::Component(int) (?)
float * Quaternion::Component(int index)
{
	// lea eax, [ecx + index * 4]: no bound.
	return reinterpret_cast<float *>(this) + index;
}

namespace {

double Mul(double a, double b) { return FPU::Chop_Multiply(a, b); }
double Add(double a, double b) { return FPU::Chop_Add(a, b); }
double Sub(double a, double b) { return FPU::Chop_Subtract(a, b); }
double Div(double a, double b) { return FPU::Chop_Divide(a, b); }
float Store(double value) { return FPU::Chop_To_Float(value); }

} // namespace

// gamemd 0x645ED0 Quaternion::Multiply(Quaternion *, Quaternion const *, Quaternion const *) (?)
Quaternion * Quaternion::Multiply(Quaternion * result, Quaternion const * a, Quaternion const * b)
{
	// In the original's order: the products with the other's W are stored
	// as floats (a.X b.W stays on the x87 stack), the cross product's
	// first part stays on the stack, the other two are stored.
	double const xw = Mul(a->X, b->W);
	float const yw = Store(Mul(a->Y, b->W));
	float const zw = Store(Mul(a->Z, b->W));
	float const wx = Store(Mul(a->W, b->X));
	float const wy = Store(Mul(b->Y, a->W));
	float const wz = Store(Mul(b->Z, a->W));
	double const crossX = Sub(Mul(a->Y, b->Z), Mul(a->Z, b->Y));       // a x b
	float const crossY = Store(Sub(Mul(a->Z, b->X), Mul(b->Z, a->X)));
	float const crossZ = Store(Sub(Mul(b->Y, a->X), Mul(a->Y, b->X)));
	float x = Store(Add(Add(crossX, wx), xw));
	float y = Store(Add(Add(yw, wy), crossY));
	float z = Store(Add(Add(zw, wz), crossZ));
	double const dot = Add(Add(Mul(a->Z, b->Z), Mul(a->Y, b->Y)), Mul(a->X, b->X));
	float w = Store(Sub(Mul(a->W, b->W), dot));
	double const squared = Add(Add(Add(Mul(z, z), Mul(y, y)), Mul(w, w)), Mul(x, x));
	// fcom against 0.0: equal (or unordered, a NaN) leaves the parts.
	if (!(squared == 0.0 || squared != squared)) {
		x = Store(Div(x, squared));
		y = Store(Div(y, squared));
		z = Store(Div(z, squared));
		w = Store(Div(w, squared));
	}
	result->X = x;
	result->Y = y;
	result->Z = z;
	result->W = w;
	return result;
}

// gamemd 0x645C50 Quaternion::Set(float, float, float, float) (?)
void Quaternion::Set(float x, float y, float z, float w)
{
	// Four plain word stores (no x87).
	X = x;
	Y = y;
	Z = z;
	W = w;
}

// gamemd 0x645CD0 Quaternion::Scale(float) (?)
void Quaternion::Scale(float factor)
{
	// fld factor, fmul part, fstp part, in X, Y, Z, W order: the product
	// of two floats is exact on the x87, the store chops it to float.
	X = Store(Mul(factor, X));
	Y = Store(Mul(factor, Y));
	Z = Store(Mul(factor, Z));
	W = Store(Mul(factor, W));
}
