// Math (src/runtime/math.cpp) and CRC (src/runtime/crc.cpp) against the
// executable. The trig tables are the executable's start-up ones: host.c
// runs its static initializers, which build them (Build_*_Table have no
// callers but the .CRT$XCU list).
#include "match.h"

#include "runtime/crc.h"
#include "runtime/math.h"

using Match::Cdecl;
using Match::Fastcall;
using Match::Stdcall;

namespace {

// A double or float argument for the trig functions: mostly angles and
// ratios, with the generator's edges and raw bits mixed in; never NaN
// (the "of NaN" cases take those).
double Angle(Match::Context & c)
{
	switch (c.Random.Range(0, 3)) {
	case 0: return c.Random.Uniform(-7.0, 7.0);
	case 1: return c.Random.Uniform(-1.0, 1.0);
	case 2: return c.Random.Uniform(-1000.0, 1000.0);
	default:
		for (;;) {
			double const x = c.Random.AnyDouble();
			if (x == x)
				return x;
		}
	}
}

// asin and acos index their table by the argument: outside -1..1 they read
// whatever lies beyond it (the executable's own memory, faults included),
// which no conversion can give back. Only the domain is compared.
double Ratio(Match::Context & c)
{
	static double const edges[] = {1.0, -1.0, 0.0, -0.0, 0.5, -0.5, 0.9999999, -0.9999999, 1e-9, -1e-9};
	if (c.Random.Chance(15))
		return edges[c.Random.Range(0, 9)];
	return c.Random.Uniform(-1.0, 1.0);
}

// The NaNs a game can make: the x87's own (0/0, inf-inf: negative, quiet)
// and others.
double A_NaN(Match::Context & c)
{
	static unsigned long long const bits[] = {0xFFF8000000000000ull, 0x7FF8000000000000ull, 0x7FF0000000000001ull,
		0xFFF0000000000001ull, 0x7FFFFFFFFFFFFFFFull, 0xFFFFFFFFFFFFFFFFull};
	double value;
	unsigned long long const b = bits[c.Random.Range(0, 5)];
	std::memcpy(&value, &b, 8);
	return value;
}

template<class F>
void One_Double(Match::Context & c, unsigned address, F ours, double (*input)(Match::Context &) = Angle)
{
	double const x = input(c);
	c.Note("%.17g", x);
	double theirs = 0, mine = 0;
	if (!c.Theirs([&] { theirs = Cdecl<double>(address, x); }) || !c.Ours([&] { mine = ours(x); }))
		return;
	c.Expect("result", theirs, mine);
}

template<class R, class F>
void One_Float(Match::Context & c, unsigned address, F ours, double (*input)(Match::Context &) = Angle)
{
	float const x = static_cast<float>(input(c));
	c.Note("%.9g", static_cast<double>(x));
	R theirs = 0, mine = 0;
	// The executable returns on the x87 stack; R is what its callers store.
	if (!c.Theirs([&] { theirs = static_cast<R>(Stdcall<double>(address, x)); }) || !c.Ours([&] { mine = ours(x); }))
		return;
	c.Expect("result", theirs, mine);
}

} // namespace

MATCH(0x4CAC40, "Math::sqrt", 5000)
{
	double x = c.Random.Chance(70) ? c.Random.Uniform(0.0, 1e7) : c.Random.AnyDouble();
	if (c.Random.Chance(20))
		x = static_cast<double>(c.Random.Range(0, 1 << 30));
	c.Note("%.17g", x);
	double theirs = 0, ours = 0;
	if (!c.Theirs([&] { theirs = Cdecl<double>(0x4CAC40, x); }) || !c.Ours([&] { ours = Math::sqrt(x); }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x4CACB0, "Math::sin", 5000) { One_Double(c, 0x4CACB0, [](double x) { return Math::sin(x); }); }
MATCH(0x4CAD00, "Math::cos", 5000) { One_Double(c, 0x4CAD00, [](double x) { return Math::cos(x); }); }
MATCH(0x4CAD50, "Math::tan", 5000) { One_Double(c, 0x4CAD50, [](double x) { return Math::tan(x); }); }
MATCH(0x4CAD80, "Math::asin", 5000) { One_Double(c, 0x4CAD80, [](double x) { return Math::asin(x); }, Ratio); }
MATCH(0x4CADB0, "Math::acos", 5000) { One_Double(c, 0x4CADB0, [](double x) { return Math::acos(x); }, Ratio); }
MATCH(0x4CADE0, "Math::atan", 5000) { One_Double(c, 0x4CADE0, [](double x) { return Math::atan(x); }); }

MATCH(0x4CAE30, "Math::atan2", 5000)
{
	double const y = Angle(c), x = c.Random.Chance(10) ? 0.0 : Angle(c);
	c.Note("y %.17g, x %.17g", y, x);
	double theirs = 0, ours = 0;
	if (!c.Theirs([&] { theirs = Cdecl<double>(0x4CAE30, y, x); }) || !c.Ours([&] { ours = Math::atan2(y, x); }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x4CB060, "Math::sqrtf", 5000) { One_Float<float>(c, 0x4CB060, [](float x) { return Math::sqrtf(x); }); }
MATCH(0x4CB150, "Math::sinf", 5000) { One_Float<float>(c, 0x4CB150, [](float x) { return Math::sinf(x); }); }
MATCH(0x4CB1A0, "Math::cosf", 5000) { One_Float<float>(c, 0x4CB1A0, [](float x) { return Math::cosf(x); }); }
MATCH(0x4CB260, "Math::asinf", 5000) { One_Float<float>(c, 0x4CB260, [](float x) { return Math::asinf(x); }, Ratio); }
MATCH(0x4CB290, "Math::acosf", 5000) { One_Float<double>(c, 0x4CB290, [](float x) { return Math::acosf(x); }, Ratio); }
MATCH(0x4CB320, "Math::tanf", 5000) { One_Float<float>(c, 0x4CB320, [](float x) { return Math::tanf(x); }); }
MATCH(0x4CB480, "Math::atanf", 5000) { One_Float<float>(c, 0x4CB480, [](float x) { return Math::atanf(x); }); }

MATCH(0x4CB3D0, "Math::atan2f", 5000)
{
	float const y = static_cast<float>(Angle(c)), x = c.Random.Chance(10) ? 0.0f : static_cast<float>(Angle(c));
	c.Note("y %.9g, x %.9g", static_cast<double>(y), static_cast<double>(x));
	double theirs = 0, ours = 0;
	if (!c.Theirs([&] { theirs = Stdcall<double>(0x4CB3D0, y, x); }) || !c.Ours([&] { ours = Math::atan2f(y, x); }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x4A1FB0, "Crc32_Words", 3000)
{
	unsigned char bytes[96];
	c.Random.Fill(bytes, sizeof bytes);
	int const count = c.Random.Range(0, 96);
	unsigned const crc = c.Random.AnyUnsigned();
	c.Note("crc 0x%08x, %d bytes", crc, count);
	unsigned theirs = 0, ours = 0;
	if (!c.Theirs([&] { theirs = Fastcall<unsigned>(0x4A1FB0, bytes, count, crc); })
		|| !c.Ours([&] { ours = Crc32_Words(crc, bytes, count); }))
		return;
	c.Expect("crc", theirs, ours);
}

MATCH(0x4A1FF0, "Crc32_String", 3000)
{
	char text[80];
	int const length = c.Random.Range(0, 79);
	for (int i = 0; i < length; ++i)
		text[i] = static_cast<char>(c.Random.Range(1, 255));
	text[length] = '\0';
	unsigned const crc = c.Random.AnyUnsigned();
	c.Note("crc 0x%08x, %d characters", crc, length);
	unsigned theirs = 0, ours = 0;
	if (!c.Theirs([&] { theirs = Fastcall<unsigned>(0x4A1FF0, static_cast<char const *>(text), crc); })
		|| !c.Ours([&] { ours = Crc32_String(text, crc); }))
		return;
	c.Expect("crc", theirs, ours);
}

// NaN arguments, apart: the x87 compares a NaN as "unordered", which a
// conversion's C++ comparisons answer otherwise unless they model it.
MATCH(0x4CAC40, "Math::sqrt of NaN", 60) { One_Double(c, 0x4CAC40, [](double x) { return Math::sqrt(x); }, A_NaN); }
MATCH(0x4CACB0, "Math::sin of NaN", 60) { One_Double(c, 0x4CACB0, [](double x) { return Math::sin(x); }, A_NaN); }
MATCH(0x4CAD00, "Math::cos of NaN", 60) { One_Double(c, 0x4CAD00, [](double x) { return Math::cos(x); }, A_NaN); }
MATCH(0x4CAD50, "Math::tan of NaN", 60) { One_Double(c, 0x4CAD50, [](double x) { return Math::tan(x); }, A_NaN); }
MATCH(0x4CADE0, "Math::atan of NaN", 60) { One_Double(c, 0x4CADE0, [](double x) { return Math::atan(x); }, A_NaN); }
MATCH(0x4CB480, "Math::atanf of NaN", 60) { One_Float<float>(c, 0x4CB480, [](float x) { return Math::atanf(x); }, A_NaN); }
MATCH(0x4CAE30, "Math::atan2 of NaN", 200)
{
	double const y = c.Random.Chance(50) ? A_NaN(c) : Angle(c);
	double const x = y != y && c.Random.Chance(50) ? Angle(c) : A_NaN(c);
	c.Note("y %.17g, x %.17g", y, x);
	double theirs = 0, ours = 0;
	if (!c.Theirs([&] { theirs = Cdecl<double>(0x4CAE30, y, x); }) || !c.Ours([&] { ours = Math::atan2(y, x); }))
		return;
	c.Expect("result", theirs, ours);
}
MATCH(0x4CB3D0, "Math::atan2f of NaN", 200)
{
	float const y = static_cast<float>(c.Random.Chance(50) ? A_NaN(c) : Angle(c));
	float const x = static_cast<float>(y != y && c.Random.Chance(50) ? Angle(c) : A_NaN(c));
	c.Note("y %.9g, x %.9g", static_cast<double>(y), static_cast<double>(x));
	double theirs = 0, ours = 0;
	if (!c.Theirs([&] { theirs = Stdcall<double>(0x4CB3D0, y, x); }) || !c.Ours([&] { ours = Math::atan2f(y, x); }))
		return;
	c.Expect("result", theirs, ours);
}
