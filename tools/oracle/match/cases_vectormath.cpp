// The vector helpers of src/runtime/math.cpp (Length, MakeNonZero, Scale,
// Add) against the executable. Vector2D<double> is 16 bytes, Vector3D of
// double 24, of int and float 12: the executable's layouts.
#include "match.h"

#include "core/basicstructures.h"
#include "runtime/math.h"

using Match::Thiscall;

namespace {

// A component the game measures: distances in leptons and their ratios,
// with the generator's edges (huge, tiny, zero) mixed in; never NaN.
double Component(Match::Context & c)
{
	switch (c.Random.Range(0, 4)) {
	case 0: return c.Random.Uniform(-1000.0, 1000.0);
	case 1: return c.Random.Uniform(-1e6, 1e6);
	case 2: return static_cast<double>(c.Random.Range(-100000, 100000));
	case 3: return c.Random.Uniform(-1.0, 1.0);
	default:
		for (;;) {
			double const x = c.Random.AnyDouble();
			if (x == x)
				return x;
		}
	}
}

double A_NaN(Match::Context & c)
{
	static unsigned long long const bits[] = {0xFFF8000000000000ull, 0x7FF8000000000000ull, 0x7FF0000000000001ull,
		0xFFFFFFFFFFFFFFFFull};
	double value;
	unsigned long long const b = bits[c.Random.Range(0, 3)];
	std::memcpy(&value, &b, 8);
	return value;
}

float Float_Component(Match::Context & c)
{
	if (c.Random.Chance(10)) {
		for (;;) {
			float const x = c.Random.AnyFloat();
			if (x == x)
				return x;
		}
	}
	return static_cast<float>(Component(c));
}

} // namespace

MATCH(0x41C350, "Math::Length(Vector2D<double>)", 5000)
{
	Vector2D<double> const v(Component(c), Component(c));
	c.Note("(%.17g, %.17g)", v.X, v.Y);
	double theirs = 0, ours = 0;
	if (!c.Theirs([&] { theirs = Thiscall<double>(0x41C350, &v); }) || !c.Ours([&] { ours = Math::Length(v); }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x41C430, "Math::Length(Vector2D<double>) (second copy)", 5000)
{
	Vector2D<double> const v(Component(c), Component(c));
	c.Note("(%.17g, %.17g)", v.X, v.Y);
	double theirs = 0, ours = 0;
	if (!c.Theirs([&] { theirs = Thiscall<double>(0x41C430, &v); }) || !c.Ours([&] { ours = Math::Length(v); }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x41C380, "Math::Length(Vector3D<int>)", 5000)
{
	Vector3D<int> v;
	if (c.Random.Chance(60))
		v = Vector3D<int>(c.Random.Range(-0x40000, 0x40000), c.Random.Range(-0x40000, 0x40000), c.Random.Range(-50000, 50000));
	else
		v = Vector3D<int>(c.Random.AnyInt(), c.Random.AnyInt(), c.Random.AnyInt());
	c.Note("(%d, %d, %d)", v.X, v.Y, v.Z);
	int theirs = 0, ours = 0;
	if (!c.Theirs([&] { theirs = Thiscall<int>(0x41C380, &v); }) || !c.Ours([&] { ours = Math::Length(v); }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x41C3C0, "Math::Length(Vector3D<double>)", 5000)
{
	Vector3D<double> const v(Component(c), Component(c), Component(c));
	c.Note("(%.17g, %.17g, %.17g)", v.X, v.Y, v.Z);
	double theirs = 0, ours = 0;
	if (!c.Theirs([&] { theirs = Thiscall<double>(0x41C3C0, &v); }) || !c.Ours([&] { ours = Math::Length(v); }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x43A130, "Math::Length(Vector3D<float>)", 5000)
{
	Vector3D<float> const v(Float_Component(c), Float_Component(c), Float_Component(c));
	c.Note("(%.9g, %.9g, %.9g)", static_cast<double>(v.X), static_cast<double>(v.Y), static_cast<double>(v.Z));
	double theirs = 0, ours = 0;
	if (!c.Theirs([&] { theirs = Thiscall<double>(0x43A130, &v); }) || !c.Ours([&] { ours = Math::Length(v); }))
		return;
	c.Expect("result", theirs, ours);
}

namespace {

double Zero_Or(Match::Context & c)
{
	if (c.Random.Chance(60))
		return c.Random.Chance(50) ? 0.0 : -0.0;
	return Component(c);
}

} // namespace

MATCH(0x41C460, "Math::MakeNonZero(Vector2D<double>)")
{
	Vector2D<double> const v(Zero_Or(c), Zero_Or(c));
	c.Note("(%.17g, %.17g)", v.X, v.Y);
	Vector2D<double> theirs = v, ours = v;
	if (!c.Theirs([&] { Thiscall<void>(0x41C460, &theirs); }) || !c.Ours([&] { Math::MakeNonZero(ours); }))
		return;
	c.Expect("vector", theirs, ours);
}

MATCH(0x41C3F0, "Math::MakeNonZero(Vector3D<double>)")
{
	Vector3D<double> const v(Zero_Or(c), Zero_Or(c), Zero_Or(c));
	c.Note("(%.17g, %.17g, %.17g)", v.X, v.Y, v.Z);
	Vector3D<double> theirs = v, ours = v;
	if (!c.Theirs([&] { Thiscall<void>(0x41C3F0, &theirs); }) || !c.Ours([&] { Math::MakeNonZero(ours); }))
		return;
	c.Expect("vector", theirs, ours);
}

MATCH(0x43A0D0, "Math::Scale(Vector3D<float>, float)", 5000)
{
	Vector3D<float> const v(Float_Component(c), Float_Component(c), Float_Component(c));
	float const factor = c.Random.Chance(50) ? static_cast<float>(c.Random.Uniform(-4.0, 4.0)) : Float_Component(c);
	c.Note("(%.9g, %.9g, %.9g) * %.9g", static_cast<double>(v.X), static_cast<double>(v.Y), static_cast<double>(v.Z),
		static_cast<double>(factor));
	Vector3D<float> theirs = v, ours = v;
	if (!c.Theirs([&] { Thiscall<void>(0x43A0D0, &theirs, factor); }) || !c.Ours([&] { Math::Scale(ours, factor); }))
		return;
	c.Expect("vector", theirs, ours);
}

MATCH(0x43A100, "Math::Add(Vector3D<float>, Vector3D<float>)", 5000)
{
	Vector3D<float> const v(Float_Component(c), Float_Component(c), Float_Component(c));
	Vector3D<float> const w(Float_Component(c), Float_Component(c), Float_Component(c));
	c.Note("(%.9g, %.9g, %.9g) + (%.9g, %.9g, %.9g)", static_cast<double>(v.X), static_cast<double>(v.Y),
		static_cast<double>(v.Z), static_cast<double>(w.X), static_cast<double>(w.Y), static_cast<double>(w.Z));
	Vector3D<float> theirs = v, ours = v;
	if (!c.Theirs([&] { Thiscall<void>(0x43A100, &theirs, &w); }) || !c.Ours([&] { Math::Add(ours, w); }))
		return;
	c.Expect("vector", theirs, ours);
}

// NaN components, apart.
MATCH(0x41C460, "Math::MakeNonZero(Vector2D<double>) of NaN", 200)
{
	Vector2D<double> const v(c.Random.Chance(70) ? A_NaN(c) : Zero_Or(c), c.Random.Chance(70) ? A_NaN(c) : Zero_Or(c));
	c.Note("(%.17g, %.17g)", v.X, v.Y);
	Vector2D<double> theirs = v, ours = v;
	if (!c.Theirs([&] { Thiscall<void>(0x41C460, &theirs); }) || !c.Ours([&] { Math::MakeNonZero(ours); }))
		return;
	c.Expect_Bytes("vector", &theirs, &ours, sizeof theirs);
}

MATCH(0x41C3F0, "Math::MakeNonZero(Vector3D<double>) of NaN", 200)
{
	Vector3D<double> const v(c.Random.Chance(70) ? A_NaN(c) : Zero_Or(c), c.Random.Chance(70) ? A_NaN(c) : Zero_Or(c),
		c.Random.Chance(70) ? A_NaN(c) : Zero_Or(c));
	c.Note("(%.17g, %.17g, %.17g)", v.X, v.Y, v.Z);
	Vector3D<double> theirs = v, ours = v;
	if (!c.Theirs([&] { Thiscall<void>(0x41C3F0, &theirs); }) || !c.Ours([&] { Math::MakeNonZero(ours); }))
		return;
	c.Expect_Bytes("vector", &theirs, &ours, sizeof theirs);
}

MATCH(0x41C3C0, "Math::Length(Vector3D<double>) of NaN", 200)
{
	Vector3D<double> v(Component(c), Component(c), Component(c));
	(&v.X)[c.Random.Range(0, 2)] = A_NaN(c);
	c.Note("(%.17g, %.17g, %.17g)", v.X, v.Y, v.Z);
	double theirs = 0, ours = 0;
	if (!c.Theirs([&] { theirs = Thiscall<double>(0x41C3C0, &v); }) || !c.Ours([&] { ours = Math::Length(v); }))
		return;
	c.Expect("result", theirs, ours);
}
