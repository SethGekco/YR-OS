#include "graphics/quaternion.h"

#include "runtime/fpu.h"
#include "runtime/math.h"

namespace {

double Mul(double a, double b) { return FPU::Chop_Multiply(a, b); }
double Add(double a, double b) { return FPU::Chop_Add(a, b); }
double Sub(double a, double b) { return FPU::Chop_Subtract(a, b); }
double Div(double a, double b) { return FPU::Chop_Divide(a, b); }
float Store(double value) { return FPU::Chop_To_Float(value); }

} // namespace

// gamemd 0x646480 Quaternion::FromAxis(Quaternion*, const Vector3D<float>&, float)
Quaternion * Quaternion::FromAxis(Quaternion * result, Vector3D<float> const & axis, float angle)
{
	float x = axis.X;
	float y = axis.Y;
	float z = axis.Z;
	// The squared length on the x87, Z Z + Y Y then + X X (each product of
	// two floats exact), passed as a double: a float axis whose square
	// underflows a float is still measured.
	double const length = Math::sqrt(Add(Add(Mul(z, z), Mul(y, y)), Mul(x, x))); // 0x4CAC40
	// fcom 0.0 (0x7E2800) / test ah, 0x40: equal, or unordered, keeps the
	// axis as it is.
	if (!(length == 0.0 || length != length)) {
		x = Store(Div(axis.X, length));
		y = Store(Div(axis.Y, length));
		z = Store(Div(axis.Z, length));
	}
	// angle * 0.5f (0x7E5168), exact on the x87, stored as a double.
	double const half = Mul(angle, 0.5);
	double const s = Math::sin(half); // 0x4CACB0
	result->X = Store(Mul(x, s));
	result->Y = Store(Mul(y, s));
	result->Z = Store(Mul(z, s));
	result->W = Store(Math::cos(half)); // 0x4CAD00
	return result;
}

// gamemd 0x646590 Quaternion::Slerp(Quaternion*, const Quaternion&, const Quaternion&, float)
Quaternion * Quaternion::Slerp(Quaternion * result, Quaternion const & a, Quaternion const & b, float t)
{
	// pi/2 as the executable keeps it (0x7F0288, 0x3FF921FB54442D11: seven
	// ulps short of the double nearest pi/2).
	static constexpr double QuarterTurn = 0x1.921fb54442d11p+0;
	float out[4] = {0.0f, 0.0f, 0.0f, 1.0f};
	float const * const from = &a.X;
	float const * const to = &b.X;
	// The dot product on the x87, W first, kept as a double (each product
	// of two floats exact).
	double const dot = Add(Add(Add(Mul(a.W, b.W), Mul(a.Z, b.Z)), Mul(a.Y, b.Y)), Mul(a.X, b.X));
	double weightA;
	double weightB;
	// fcomp 1e-05 (0x7E3810) / test ah, 0x41: below, equal, or unordered (a
	// NaN dot product comes here too).
	if (!(Add(dot, 1.0) > 1e-05)) {
		// Opposite rotations: blended by the sines of the quarter turn.
		weightA = Math::sin(Mul(Sub(1.0, t), QuarterTurn));
		weightB = Math::sin(Mul(t, QuarterTurn));
	} else if (!(Sub(1.0, dot) > 1e-05)) {
		// (Nearly) the same rotation: a linear blend.
		weightA = Sub(1.0, t);
		weightB = t;
	} else {
		// The weights stay doubles: sin((1 - t) theta) / sin(theta) and
		// sin(t theta) / sin(theta).
		double const theta = Math::acos(dot);   // 0x4CADB0
		double const sine = Math::sin(theta);   // 0x4CACB0
		weightA = Div(Math::sin(Mul(Sub(1.0, t), theta)), sine);
		weightB = Div(Math::sin(Mul(t, theta)), sine);
	}
	// b[i] wB + a[i] wA, stored as a float.
	for (int i = 0; i < 4; ++i) {
		out[i] = Store(Add(Mul(to[i], weightB), Mul(from[i], weightA)));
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

// gamemd 0x645D00 Quaternion::Component(int) (?)
float * Quaternion::Component(int index)
{
	// lea eax, [ecx + index * 4]: no bound.
	return reinterpret_cast<float *>(this) + index;
}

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

// gamemd 0x646160 Quaternion::Trackball(Quaternion*, float, float, float, float, float)
Quaternion * Quaternion::Trackball(Quaternion * result, float x0, float y0, float x1, float y1, float radius)
{
	// fcomp / test ah, 0x40 (C3): equal, or unordered.
	auto same = [](float a, float b) { return !(a < b || a > b); };
	if (same(x0, x1) && same(y0, y1)) {
		// A local (0, 0, 0, 1) copied out word by word.
		result->X = 0.0f;
		result->Y = 0.0f;
		result->Z = 0.0f;
		result->W = 1.0f;
		return result;
	}
	// radius * 0.70710677 (0x7F0280), stored as a float: both points are
	// compared with it.
	float const edge = Store(Mul(radius, 0x1.6a09e6p-1f));
	// A point lifted onto the ball. fcom / test ah, 1: below the edge, or
	// unordered, takes the sphere; the sheet's radius * 0.70710677
	// (0x7F027C, the same float) stays on the x87.
	auto lift = [radius, edge](float x, float y) {
		double const d = Math::sqrt(Add(Mul(x, x), Mul(y, y))); // 0x4CAC40
		if (!(d >= edge)) {
			return Math::sqrt(Sub(Mul(radius, radius), Mul(d, d)));
		}
		double const t = Mul(radius, 0x1.6a09e6p-1f);
		return Div(Mul(t, t), d);
	};
	float const z0 = Store(lift(x0, y0)); // stored to the frame
	double const z1 = lift(x1, y1);       // kept on the x87
	// The axis p1 x p0, each part stored.
	float const ax = Store(Sub(Mul(z0, y1), Mul(z1, y0)));
	float const ay = Store(Sub(Mul(z1, x0), Mul(z0, x1)));
	float const az = Store(Sub(Mul(y0, x1), Mul(x0, y1)));
	// p0 - p1, each part stored, its length summed x, z, y.
	float const dx = Store(Sub(x0, x1));
	float const dy = Store(Sub(y0, y1));
	float const dz = Store(Sub(z0, z1));
	double const apart = Math::sqrt(Add(Add(Mul(dx, dx), Mul(dz, dz)), Mul(dy, dy)));
	double ratio = Div(apart, Add(radius, radius));
	// fcom 1.0f (0x7E2AC8) / test ah, 0x41: strictly above gives 1; then
	// fcom -1.0f (0x7F0278) / test ah, 1: below, or unordered, gives -1.
	if (ratio > 1.0) {
		ratio = 1.0;
	} else if (!(ratio >= -1.0)) {
		ratio = -1.0;
	}
	double const arc = Math::asin(ratio); // 0x4CAD80
	float const angle = Store(Add(arc, arc)); // fadd st, st
	// The axis normalized unless its length is 0.0 (0x7E2800) or
	// unordered (fcom / test ah, 0x40): Vector3D<float>(x, y, z) (0x43A0B0)
	// over the axis itself, Z, Y, X divided in that order.
	double const length = Math::sqrt(Add(Add(Mul(az, az), Mul(ay, ay)), Mul(ax, ax)));
	Quaternion turn;
	turn.X = ax;
	turn.Y = ay;
	turn.Z = az;
	if (!(length == 0.0 || length != length)) {
		turn.Z = Store(Div(az, length));
		turn.Y = Store(Div(ay, length));
		turn.X = Store(Div(ax, length));
	}
	// The local quaternion set to (0, 0, 0, 1) word by word, its vector
	// part the axis; Scale multiplies W too, which the cosine replaces.
	turn.W = 1.0f;
	double const halfAngle = Mul(angle, 0.5f); // 0x7E5168, stored as a double
	turn.Scale(Store(Math::sin(halfAngle))); // 0x4CACB0, its float in the argument's slot; 0x645CD0
	result->X = turn.X;
	result->Y = turn.Y;
	result->Z = turn.Z;
	result->W = Store(Math::cos(halfAngle)); // 0x4CAD00
	return result;
}

// gamemd 0x645C70 Quaternion::Normalize() (?)
void Quaternion::Normalize()
{
	double const squared = Add(Add(Add(Mul(X, X), Mul(Y, Y)), Mul(Z, Z)), Mul(W, W));
	// fcomp with 0.0 (0x7E1748): equal or unordered leaves the parts.
	if (squared == 0.0 || squared != squared) {
		return;
	}
	X = Store(Div(X, squared));
	Y = Store(Div(Y, squared));
	Z = Store(Div(Z, squared));
	W = Store(Div(W, squared));
}

// gamemd 0x645D10 Quaternion::Get(int) const (?)
float Quaternion::Get(int index) const
{
	return (&X)[index]; // unchecked
}

// gamemd 0x645D60 Quaternion::Nearest(Quaternion const &) (?)
Quaternion & Quaternion::Nearest(Quaternion const & other)
{
	Quaternion const copy = *this;
	Quaternion conjugate;
	Quaternion a;
	Multiply(&a, &copy, Conjugate(&conjugate, &other)); // 0x6460C0, 0x645ED0
	Quaternion const negated(-X, -Y, -Z, -W); // fchs each; 0x645C30
	Quaternion b;
	Multiply(&b, &negated, Conjugate(&conjugate, &other));
	double const lengthB = Add(Add(Add(Mul(b.W, b.W), Mul(b.Z, b.Z)), Mul(b.Y, b.Y)), Mul(b.X, b.X));
	double const lengthA = Add(Add(Add(Mul(a.W, a.W), Mul(a.Z, a.Z)), Mul(a.Y, a.Y)), Mul(a.X, a.X));
	// fcompp: below, equal or unordered (C0 or C3) keeps this.
	if (lengthA > lengthB) {
		X = -X;
		Y = -Y;
		Z = -Z;
		W = -W;
	}
	return *this;
}

// gamemd 0x646040 Quaternion::Divide(Quaternion *, Quaternion const *, Quaternion const *) (?)
Quaternion * Quaternion::Divide(Quaternion * result, Quaternion const * a, Quaternion const * b)
{
	Quaternion const conjugate(-b->X, -b->Y, -b->Z, b->W); // in line
	Quaternion product;
	Multiply(&product, a, &conjugate); // 0x645ED0
	*result = product;
	return result;
}

// gamemd 0x6460C0 Quaternion::Conjugate(Quaternion *, Quaternion const *) (?)
Quaternion * Quaternion::Conjugate(Quaternion * result, Quaternion const * q)
{
	Quaternion const conjugate(-q->X, -q->Y, -q->Z, q->W);
	*result = conjugate;
	return result;
}

// gamemd 0x646110 Quaternion::Inverse(Quaternion *, Quaternion const *) (?)
Quaternion * Quaternion::Inverse(Quaternion * result, Quaternion const * q)
{
	Quaternion const inverse(-q->X, -q->Y, -q->Z, q->W);
	*result = inverse;
	return result;
}
