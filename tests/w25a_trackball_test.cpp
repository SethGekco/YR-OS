// The virtual trackball (wave 25a): Quaternion::Trackball turns screen
// point (x0, y0) into (x1, y1) on a ball of a radius.
// VERIFIES 0x646160
//
// Expected values by hand from the disassembly: the x87 steps written out
// below (Model) with fpu.h's chopped operations (53 bits, round toward
// zero; each fstp to a float chopped to 24) and the game's table routines
// (Math::sqrt with its float chop 0x4CAC40, asin 0x4CAD80, sin 0x4CACB0,
// cos 0x4CAD00, each pinned by its own test), plus the plain facts the
// tables cannot change: the identity for one point, the zero parts, the
// clamps, and the rotation within the tables' error of the exact one.
#include "graphics/quaternion.h"

#include "runtime/fpu.h"
#include "runtime/math.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned Bits(float value)
{
	unsigned bits;
	std::memcpy(&bits, &value, sizeof bits);
	return bits;
}

bool Same(Quaternion const & a, Quaternion const & b)
{
	return Bits(a.X) == Bits(b.X) && Bits(a.Y) == Bits(b.Y) && Bits(a.Z) == Bits(b.Z) && Bits(a.W) == Bits(b.W);
}

bool Near(float a, double b)
{
	return std::fabs(static_cast<double>(a) - b) < 5e-3;
}

double M(double a, double b) { return FPU::Chop_Multiply(a, b); }
double A(double a, double b) { return FPU::Chop_Add(a, b); }
double S(double a, double b) { return FPU::Chop_Subtract(a, b); }
double D(double a, double b) { return FPU::Chop_Divide(a, b); }
float F(double value) { return FPU::Chop_To_Float(value); }

// 0x6461CE on, step by step. st() names what the x87 holds.
Quaternion Model(float x0, float y0, float x1, float y1, float r)
{
	float const c = 0x1.6a09e6p-1f; // 0x7F0280 and 0x7F027C: 0.70710677
	float const edge = F(M(r, c));  // fstp [esp + 0x10]
	// Point 0: d0 = sqrt(x0 x0 + y0 y0); below edge: sqrt(r r - d0 d0),
	// else (r c)(r c) / d0; fstp to a float.
	double const d0 = Math::sqrt(A(M(x0, x0), M(y0, y0)));
	float z0;
	if (!(d0 >= edge)) { // below, or unordered
		z0 = F(Math::sqrt(S(M(r, r), M(d0, d0))));
	} else {
		double const t = M(r, c);
		z0 = F(D(M(t, t), d0));
	}
	// Point 1: the same, left on the stack.
	double const d1 = Math::sqrt(A(M(x1, x1), M(y1, y1)));
	double z1;
	if (!(d1 >= edge)) {
		z1 = Math::sqrt(S(M(r, r), M(d1, d1)));
	} else {
		double const t = M(r, c);
		z1 = D(M(t, t), d1);
	}
	// 0x64628B: z0 y1 - z1 y0, z1 x0 - z0 x1, y0 x1 - x0 y1, each stored.
	float a0 = F(S(M(z0, y1), M(z1, y0)));
	float a1 = F(S(M(z1, x0), M(z0, x1)));
	float a2 = F(S(M(y0, x1), M(x0, y1)));
	// x0 - x1, y0 - y1, z0 - z1 stored; summed x x + z z, then + y y.
	float const ex = F(S(x0, x1));
	float const ey = F(S(y0, y1));
	float const ez = F(S(z0, z1));
	double ratio = D(Math::sqrt(A(A(M(ex, ex), M(ez, ez)), M(ey, ey))), A(r, r));
	if (ratio > 1.0) {
		ratio = 1.0;
	} else if (ratio < -1.0 || ratio != ratio) {
		ratio = -1.0;
	}
	double const arc = Math::asin(ratio);
	float const phi = F(A(arc, arc));
	double const n = Math::sqrt(A(A(M(a2, a2), M(a1, a1)), M(a0, a0)));
	if (n != 0.0 && n == n) {
		a2 = F(D(a2, n));
		a1 = F(D(a1, n));
		a0 = F(D(a0, n));
	}
	double const half = M(phi, 0.5f);
	float const s = F(Math::sin(half));
	Quaternion q{F(M(s, a0)), F(M(s, a1)), F(M(s, a2)), F(Math::cos(half))};
	return q;
}

void TestIdentity()
{
	Quaternion q{7.0f, 7.0f, 7.0f, 7.0f};
	Check("one point: the result answered", Quaternion::Trackball(&q, 0.25f, 0.5f, 0.25f, 0.5f, 1.0f) == &q);
	Check("one point: (0, 0, 0, 1)", q.X == 0.0f && q.Y == 0.0f && q.Z == 0.0f && q.W == 1.0f);
	// 0.0 and -0.0 compare equal.
	q = Quaternion{7.0f, 7.0f, 7.0f, 7.0f};
	Quaternion::Trackball(&q, 0.0f, -0.0f, -0.0f, 0.0f, 1.0f);
	Check("signed zeros: (0, 0, 0, 1)", q.X == 0.0f && q.W == 1.0f);
	// Unordered coordinates count as equal (C3 is set for both).
	float const nan = std::numeric_limits<float>::quiet_NaN();
	q = Quaternion{7.0f, 7.0f, 7.0f, 7.0f};
	Quaternion::Trackball(&q, nan, 0.5f, 0.75f, 0.5f, 1.0f);
	Check("unordered x: (0, 0, 0, 1)", q.X == 0.0f && q.Y == 0.0f && q.Z == 0.0f && q.W == 1.0f);
	q = Quaternion{7.0f, 7.0f, 7.0f, 7.0f};
	Quaternion::Trackball(&q, 0.25f, 0.5f, 0.25f, nan, 1.0f);
	Check("unordered y: (0, 0, 0, 1)", q.W == 1.0f && q.Z == 0.0f);
	// Only x equal: a turn.
	q = Quaternion{7.0f, 7.0f, 7.0f, 7.0f};
	Quaternion::Trackball(&q, 0.25f, 0.5f, 0.25f, 0.25f, 1.0f);
	Check("only x equal: a turn", q.W != 1.0f && q.W < 1.0f && !(q.X == 0.0f && q.Y == 0.0f && q.Z == 0.0f));
}

void TestSphere()
{
	// Both points on the sphere (inside 0.70710677): from the centre (z0 =
	// 1) to (0.5, 0) (z1 = sqrt(0.75)). The axis p1 x p0 = (0, -0.5 z0,
	// 0), normalized to -Y; the chord |(-0.5, 0, 1 - z1)| = 0.5176 over 2
	// is sin 15 degrees: a 30 degree turn about -Y.
	Quaternion q{};
	Quaternion::Trackball(&q, 0.0f, 0.0f, 0.5f, 0.0f, 1.0f);
	Check("sphere: the model", Same(q, Model(0.0f, 0.0f, 0.5f, 0.0f, 1.0f)));
	Check("sphere: about -Y", q.X == 0.0f && q.Z == 0.0f && q.Y < 0.0f);
	Check("sphere: 30 degrees", Near(q.Y, -0.258819) && Near(q.W, 0.965926));

	// Off the axes, both on the sphere.
	Quaternion::Trackball(&q, 0.125f, -0.25f, 0.375f, 0.0625f, 1.0f);
	Check("sphere, general: the model", Same(q, Model(0.125f, -0.25f, 0.375f, 0.0625f, 1.0f)));
	// The exact turn: p = (x, y, sqrt(1 - x x - y y)), axis p1 x p0,
	// angle 2 asin(|p0 - p1| / 2).
	double const p0[3] = {0.125, -0.25, std::sqrt(1 - 0.125 * 0.125 - 0.0625)};
	double const p1[3] = {0.375, 0.0625, std::sqrt(1 - 0.375 * 0.375 - 0.0625 * 0.0625)};
	double axis[3] = {p1[1] * p0[2] - p1[2] * p0[1], p1[2] * p0[0] - p1[0] * p0[2], p1[0] * p0[1] - p1[1] * p0[0]};
	double const length = std::sqrt(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
	double const chord = std::sqrt((p0[0] - p1[0]) * (p0[0] - p1[0]) + (p0[1] - p1[1]) * (p0[1] - p1[1])
		+ (p0[2] - p1[2]) * (p0[2] - p1[2]));
	double const half = std::asin(chord / 2);
	Check("sphere, general: near the exact turn", Near(q.X, axis[0] / length * std::sin(half))
		&& Near(q.Y, axis[1] / length * std::sin(half)) && Near(q.Z, axis[2] / length * std::sin(half))
		&& Near(q.W, std::cos(half)));
}

void TestSheet()
{
	// Both points past the edge: z = (0.70710677)^2 / 0.9 each, the first
	// stored as a float, the second kept. The axis p1 x p0 = (0.9 z0, 0.9
	// z1, -0.81).
	Quaternion q{};
	Quaternion::Trackball(&q, 0.9f, 0.0f, 0.0f, 0.9f, 1.0f);
	Check("sheet: the model", Same(q, Model(0.9f, 0.0f, 0.0f, 0.9f, 1.0f)));
	Check("sheet: the axis's signs", q.X > 0.0f && q.Y > 0.0f && q.Z < 0.0f);
	// One on each: (0.2, 0.1) on the sphere, (-1.5, 0.5) on the sheet.
	Quaternion::Trackball(&q, 0.2f, 0.1f, -1.5f, 0.5f, 1.0f);
	Check("sphere to sheet: the model", Same(q, Model(0.2f, 0.1f, -1.5f, 0.5f, 1.0f)));
	// A radius of 2 scales the edge (1.4142135) and the sheet.
	Quaternion::Trackball(&q, 1.0f, 0.5f, -1.75f, 0.25f, 2.0f);
	Check("radius 2: the model", Same(q, Model(1.0f, 0.5f, -1.75f, 0.25f, 2.0f)));
}

void TestClamps()
{
	// Radius 0.5, (-2, 0) to (2, 0): the chord 4 over 1 is clamped to 1, a
	// half turn (asin 1 from the table) about -Y.
	Quaternion q{};
	Quaternion::Trackball(&q, -2.0f, 0.0f, 2.0f, 0.0f, 0.5f);
	Check("clamped to 1: the model", Same(q, Model(-2.0f, 0.0f, 2.0f, 0.0f, 0.5f)));
	double const arc = Math::asin(1.0);
	float const phi = F(A(arc, arc));
	Check("clamped to 1: W the cosine of asin 1", Bits(q.W) == Bits(F(Math::cos(M(phi, 0.5f)))));
	Check("clamped to 1: about -Y", q.X == 0.0f && q.Z == 0.0f && Near(q.Y, -1.0) && Near(q.W, 0.0));

	// Radius -1: the sum of the radii is -2, the ratio -2 clamped to -1.
	Quaternion::Trackball(&q, -2.0f, 0.0f, 2.0f, 0.0f, -1.0f);
	Check("clamped to -1: the model", Same(q, Model(-2.0f, 0.0f, 2.0f, 0.0f, -1.0f)));
	double const low = Math::asin(-1.0);
	float const lowPhi = F(A(low, low));
	Check("clamped to -1: W the cosine of asin -1", Bits(q.W) == Bits(F(Math::cos(M(lowPhi, 0.5f)))));

	// An unordered radius: the edge test takes the sphere for both
	// (sqrt of NaN is 0 in the game's root), the ratio is unordered and
	// becomes -1. (1, 0) to (0, 1): the axis (0, 0, -1).
	float const nan = std::numeric_limits<float>::quiet_NaN();
	Quaternion::Trackball(&q, 1.0f, 0.0f, 0.0f, 1.0f, nan);
	Check("unordered ratio: the model", Same(q, Model(1.0f, 0.0f, 0.0f, 1.0f, nan)));
	Check("unordered ratio: -1, a half turn back", Bits(q.W) == Bits(F(Math::cos(M(lowPhi, 0.5f))))
		&& q.X == 0.0f && q.Y == 0.0f && Near(q.Z, 1.0));
}

void TestZeroAxis()
{
	// Radius 0: the edge is 0 and both points lie on the sheet at z = 0 /
	// d = 0; on the x axis the axis is (0, 0, 0), its length 0: left as it
	// is. The ratio 1 / 0 is +inf (a float divide), clamped to 1.
	Quaternion q{7.0f, 7.0f, 7.0f, 7.0f};
	Quaternion::Trackball(&q, 1.0f, 0.0f, 2.0f, 0.0f, 0.0f);
	Check("zero axis: the model", Same(q, Model(1.0f, 0.0f, 2.0f, 0.0f, 0.0f)));
	double const arc = Math::asin(1.0);
	float const phi = F(A(arc, arc));
	Check("zero axis: no vector part, W the cosine", q.X == 0.0f && q.Y == 0.0f && q.Z == 0.0f
		&& Bits(q.W) == Bits(F(Math::cos(M(phi, 0.5f)))));
}

} // namespace

int main()
{
	TestIdentity();
	TestSphere();
	TestSheet();
	TestClamps();
	TestZeroAxis();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
