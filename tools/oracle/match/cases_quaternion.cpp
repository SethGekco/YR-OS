// Quaternion (src/graphics/quaternion.cpp) against the executable: 16
// bytes in both, X +0x00, Y +0x04, Z +0x08, W +0x0C.
//
// Parts are what the voxel renderer turns things by: unit quaternions
// mostly, other finite floats besides. NaN and infinite parts go to the
// "of NaN" cases; signalling NaNs are kept out (no arithmetic makes one,
// and the executable's fld of one quiets it where a plain copy keeps it).
#include "match.h"

#include <cmath>
#include <new>

#include "core/basicstructures.h"
#include "graphics/quaternion.h"

using Match::Fastcall;
using Match::Thiscall;

namespace {

static_assert(sizeof(Quaternion) == 0x10);
static_assert(sizeof(Vector3D<float>) == 12);

// A finite part: within [-1, 1] mostly, the edges, and larger values.
float Part(Match::Context & c)
{
	static float const edges[] = {0.0f, -0.0f, 1.0f, -1.0f, 0.5f, -0.5f, 0.70710677f, -0.70710677f, 1e-20f, -1e-20f,
		1e-40f, 2.0f, 1e20f, -1e20f, 3.4028235e38f};
	switch (c.Random.Range(0, 5)) {
	case 0:
	case 1: return static_cast<float>(c.Random.Uniform(-1.0, 1.0));
	case 2: return edges[c.Random.Range(0, static_cast<int>(sizeof edges / sizeof edges[0]) - 1)];
	case 3: return static_cast<float>(c.Random.Uniform(-100.0, 100.0));
	case 4: return static_cast<float>(c.Random.Uniform(-1e6, 1e6));
	default:
		for (;;) {
			float const x = c.Random.AnyFloat();
			if (std::isfinite(x))
				return x;
		}
	}
}

// A quiet NaN or an infinity.
float Not_Finite(Match::Context & c)
{
	static unsigned const bits[] = {0x7FC00000u, 0xFFC00000u, 0x7FC12345u, 0xFFFFFFFFu, 0x7F800000u, 0xFF800000u};
	unsigned const b = bits[c.Random.Range(0, static_cast<int>(sizeof bits / sizeof bits[0]) - 1)];
	float value;
	std::memcpy(&value, &b, 4);
	return value;
}

// A unit quaternion (60 %), or four parts of any size.
Quaternion Any_Quaternion(Match::Context & c)
{
	if (c.Random.Chance(60)) {
		double x, y, z, w, length;
		do {
			x = c.Random.Uniform(-1.0, 1.0);
			y = c.Random.Uniform(-1.0, 1.0);
			z = c.Random.Uniform(-1.0, 1.0);
			w = c.Random.Uniform(-1.0, 1.0);
			length = std::sqrt(x * x + y * y + z * z + w * w);
		} while (length < 1e-3);
		return Quaternion(static_cast<float>(x / length), static_cast<float>(y / length), static_cast<float>(z / length),
			static_cast<float>(w / length));
	}
	return Quaternion(Part(c), Part(c), Part(c), Part(c));
}

// One to four parts made a NaN or an infinity.
Quaternion Any_Not_Finite(Match::Context & c)
{
	Quaternion q = Any_Quaternion(c);
	float * parts = &q.X;
	parts[c.Random.Range(0, 3)] = Not_Finite(c);
	for (int i = 0; i < 4; ++i) {
		if (c.Random.Chance(20))
			parts[i] = Not_Finite(c);
	}
	return q;
}

void Note(Match::Context & c, char const * what, Quaternion const & q)
{
	c.Note("%s (%.9g, %.9g, %.9g, %.9g)", what, static_cast<double>(q.X), static_cast<double>(q.Y),
		static_cast<double>(q.Z), static_cast<double>(q.W));
}

// Two result buffers filled alike with garbage.
struct Results
{
	Quaternion Theirs;
	Quaternion Ours;

	explicit Results(Match::Context & c)
	{
		c.Random.Fill(&Theirs, sizeof Theirs);
		Ours = Theirs;
	}

	void Compare(Match::Context & c) { c.Expect_Bytes("quaternion", &Theirs, &Ours, sizeof Ours); }
};

} // namespace

MATCH(0x645C30, "Quaternion::Quaternion(float, float, float, float)")
{
	float const x = Part(c), y = Part(c), z = Part(c), w = Part(c);
	Results r(c);
	void * theirReturn = nullptr;
	if (!c.Theirs([&] { theirReturn = Thiscall<void *>(0x645C30, &r.Theirs, x, y, z, w); })
		|| !c.Ours([&] { new (&r.Ours) Quaternion(x, y, z, w); }))
		return;
	r.Compare(c);
	c.Expect("returns this", theirReturn == &r.Theirs, true);
}

MATCH(0x645C50, "Quaternion::Set")
{
	float const x = Part(c), y = Part(c), z = Part(c), w = Part(c);
	Results r(c);
	if (!c.Theirs([&] { Thiscall<void>(0x645C50, &r.Theirs, x, y, z, w); }) || !c.Ours([&] { r.Ours.Set(x, y, z, w); }))
		return;
	r.Compare(c);
}

MATCH(0x645C70, "Quaternion::Normalize", 5000)
{
	Results r(c);
	r.Theirs = r.Ours = Any_Quaternion(c);
	Note(c, "q", r.Ours);
	if (!c.Theirs([&] { Thiscall<void>(0x645C70, &r.Theirs); }) || !c.Ours([&] { r.Ours.Normalize(); }))
		return;
	r.Compare(c);
}

MATCH(0x645C70, "Quaternion::Normalize of NaN")
{
	Results r(c);
	r.Theirs = r.Ours = Any_Not_Finite(c);
	Note(c, "q", r.Ours);
	if (!c.Theirs([&] { Thiscall<void>(0x645C70, &r.Theirs); }) || !c.Ours([&] { r.Ours.Normalize(); }))
		return;
	r.Compare(c);
}

MATCH(0x645CD0, "Quaternion::Scale", 5000)
{
	Results r(c);
	r.Theirs = r.Ours = Any_Quaternion(c);
	float const factor = Part(c);
	Note(c, "q", r.Ours);
	c.Note("factor %.9g", static_cast<double>(factor));
	if (!c.Theirs([&] { Thiscall<void>(0x645CD0, &r.Theirs, factor); }) || !c.Ours([&] { r.Ours.Scale(factor); }))
		return;
	r.Compare(c);
}

MATCH(0x645CD0, "Quaternion::Scale of NaN")
{
	Results r(c);
	bool const nanFactor = c.Random.Chance(50);
	r.Theirs = r.Ours = nanFactor ? Any_Quaternion(c) : Any_Not_Finite(c);
	float const factor = nanFactor ? Not_Finite(c) : Part(c);
	Note(c, "q", r.Ours);
	c.Note("factor %.9g", static_cast<double>(factor));
	if (!c.Theirs([&] { Thiscall<void>(0x645CD0, &r.Theirs, factor); }) || !c.Ours([&] { r.Ours.Scale(factor); }))
		return;
	r.Compare(c);
}

// The address only (nothing is read): any index.
MATCH(0x645D00, "Quaternion::Component")
{
	Quaternion q = Any_Quaternion(c);
	int const index = c.Random.Chance(70) ? c.Random.Range(0, 3) : c.Random.Range(-100000, 100000);
	float * theirs = nullptr;
	float * ours = nullptr;
	if (!c.Theirs([&] { theirs = Thiscall<float *>(0x645D00, &q, index); }) || !c.Ours([&] { ours = q.Component(index); }))
		return;
	c.Expect("offset", static_cast<long long>(theirs - &q.X), static_cast<long long>(ours - &q.X));
}

// Indexes 0 to 3: another reads past the quaternion.
MATCH(0x645D10, "Quaternion::Get")
{
	Quaternion const q = c.Random.Chance(80) ? Any_Quaternion(c) : Any_Not_Finite(c);
	int const index = c.Random.Range(0, 3);
	float theirs = 0, ours = 0;
	if (!c.Theirs([&] { theirs = Thiscall<float>(0x645D10, &q, index); }) || !c.Ours([&] { ours = q.Get(index); }))
		return;
	c.Expect("part", theirs, ours);
}

MATCH(0x645D20, "Quaternion::Assign")
{
	Quaternion const other = c.Random.Chance(80) ? Any_Quaternion(c) : Any_Not_Finite(c);
	Results self(c), result(c);
	Note(c, "other", other);
	Quaternion * theirReturn = nullptr;
	Quaternion * myReturn = nullptr;
	if (!c.Theirs([&] { theirReturn = Thiscall<Quaternion *>(0x645D20, &self.Theirs, &result.Theirs, &other); })
		|| !c.Ours([&] { myReturn = self.Ours.Assign(&result.Ours, other); }))
		return;
	self.Compare(c);
	result.Compare(c);
	c.Expect("returns the result", theirReturn == &result.Theirs, myReturn == &result.Ours);
}

namespace {

void Nearest(Match::Context & c, Quaternion const & self, Quaternion const & other)
{
	Results r(c);
	r.Theirs = r.Ours = self;
	Note(c, "this", self);
	Note(c, "other", other);
	Quaternion * theirReturn = nullptr;
	Quaternion * myReturn = nullptr;
	if (!c.Theirs([&] { theirReturn = Thiscall<Quaternion *>(0x645D60, &r.Theirs, &other); })
		|| !c.Ours([&] { myReturn = &r.Ours.Nearest(other); }))
		return;
	r.Compare(c);
	c.Expect("returns this", theirReturn == &r.Theirs, myReturn == &r.Ours);
}

} // namespace

MATCH(0x645D60, "Quaternion::Nearest", 5000)
{
	Quaternion const self = Any_Quaternion(c);
	Quaternion other = Any_Quaternion(c);
	if (c.Random.Chance(15))
		other = self;
	Nearest(c, self, other);
}

MATCH(0x645D60, "Quaternion::Nearest of NaN")
{
	bool const first = c.Random.Chance(50);
	Quaternion const self = first ? Any_Not_Finite(c) : Any_Quaternion(c);
	Quaternion const other = first ? Any_Quaternion(c) : Any_Not_Finite(c);
	Nearest(c, self, other);
}

namespace {

// Multiply and Divide: `result` in ECX, `a` in EDX, `b` on the stack.
template<class F>
void Product(Match::Context & c, unsigned address, Quaternion const & a, Quaternion const & b, F ours)
{
	Results r(c);
	Note(c, "a", a);
	Note(c, "b", b);
	Quaternion * theirReturn = nullptr;
	Quaternion * myReturn = nullptr;
	if (!c.Theirs([&] { theirReturn = Fastcall<Quaternion *>(address, &r.Theirs, &a, &b); })
		|| !c.Ours([&] { myReturn = ours(&r.Ours, &a, &b); }))
		return;
	r.Compare(c);
	c.Expect("returns the result", theirReturn == &r.Theirs, myReturn == &r.Ours);
}

} // namespace

MATCH(0x645ED0, "Quaternion::Multiply", 5000)
{
	Quaternion const a = Any_Quaternion(c);
	Quaternion const b = c.Random.Chance(10) ? a : Any_Quaternion(c);
	Product(c, 0x645ED0, a, b, Quaternion::Multiply);
}

MATCH(0x645ED0, "Quaternion::Multiply of NaN")
{
	bool const first = c.Random.Chance(50);
	Product(c, 0x645ED0, first ? Any_Not_Finite(c) : Any_Quaternion(c), first ? Any_Quaternion(c) : Any_Not_Finite(c),
		Quaternion::Multiply);
}

MATCH(0x646040, "Quaternion::Divide", 5000)
{
	Quaternion const a = Any_Quaternion(c);
	Quaternion const b = c.Random.Chance(10) ? a : Any_Quaternion(c);
	Product(c, 0x646040, a, b, Quaternion::Divide);
}

MATCH(0x646040, "Quaternion::Divide of NaN")
{
	bool const first = c.Random.Chance(50);
	Product(c, 0x646040, first ? Any_Not_Finite(c) : Any_Quaternion(c), first ? Any_Quaternion(c) : Any_Not_Finite(c),
		Quaternion::Divide);
}

namespace {

// Conjugate and Inverse: `result` in ECX, `q` in EDX; sometimes the same
// quaternion.
template<class F>
void Turned(Match::Context & c, unsigned address, F ours)
{
	Quaternion const q = c.Random.Chance(80) ? Any_Quaternion(c) : Any_Not_Finite(c);
	Note(c, "q", q);
	bool const same = c.Random.Chance(25);
	Results r(c);
	Quaternion theirSource = q, mySource = q;
	Quaternion * const theirOut = same ? &theirSource : &r.Theirs;
	Quaternion * const myOut = same ? &mySource : &r.Ours;
	Quaternion * theirReturn = nullptr;
	Quaternion * myReturn = nullptr;
	if (!c.Theirs([&] { theirReturn = Fastcall<Quaternion *>(address, theirOut, &theirSource); })
		|| !c.Ours([&] { myReturn = ours(myOut, &mySource); }))
		return;
	r.Compare(c);
	c.Expect_Bytes("source", &theirSource, &mySource, sizeof mySource);
	c.Expect("returns the result", theirReturn == theirOut, myReturn == myOut);
}

} // namespace

MATCH(0x6460C0, "Quaternion::Conjugate") { Turned(c, 0x6460C0, Quaternion::Conjugate); }
MATCH(0x646110, "Quaternion::Inverse") { Turned(c, 0x646110, Quaternion::Inverse); }

namespace {

void Trackball(Match::Context & c, float x0, float y0, float x1, float y1, float radius)
{
	c.Note("(%.9g, %.9g) to (%.9g, %.9g), radius %.9g", static_cast<double>(x0), static_cast<double>(y0),
		static_cast<double>(x1), static_cast<double>(y1), static_cast<double>(radius));
	Results r(c);
	Quaternion * theirReturn = nullptr;
	Quaternion * myReturn = nullptr;
	if (!c.Theirs([&] { theirReturn = Fastcall<Quaternion *>(0x646160, &r.Theirs, x0, y0, x1, y1, radius); })
		|| !c.Ours([&] { myReturn = Quaternion::Trackball(&r.Ours, x0, y0, x1, y1, radius); }))
		return;
	r.Compare(c);
	c.Expect("returns the result", theirReturn == &r.Theirs, myReturn == &r.Ours);
}

} // namespace

// Points on a unit screen (radius about 0.8) or in pixels (radius in
// hundreds), the same point now and then, one coordinate shared.
MATCH(0x646160, "Quaternion::Trackball", 5000)
{
	bool const pixels = c.Random.Chance(40);
	double const extent = pixels ? 400.0 : 1.0;
	auto coordinate = [&] {
		return c.Random.Chance(10) ? 0.0f : static_cast<float>(c.Random.Uniform(-extent, extent));
	};
	float const x0 = coordinate(), y0 = coordinate();
	float x1 = coordinate(), y1 = coordinate();
	if (c.Random.Chance(10))
		x1 = x0;
	if (c.Random.Chance(10))
		y1 = y0;
	float const radius = c.Random.Chance(10) ? Part(c) : static_cast<float>(c.Random.Uniform(0.1, 1.5) * extent);
	Trackball(c, x0, y0, x1, y1, radius);
}

MATCH(0x646160, "Quaternion::Trackball of NaN")
{
	float v[5];
	for (float & x : v)
		x = static_cast<float>(c.Random.Uniform(-1.0, 1.0));
	v[4] = static_cast<float>(c.Random.Uniform(0.1, 1.5));
	v[c.Random.Range(0, 4)] = Not_Finite(c);
	if (c.Random.Chance(20))
		v[c.Random.Range(0, 4)] = Not_Finite(c);
	Trackball(c, v[0], v[1], v[2], v[3], v[4]);
}

namespace {

void From_Axis(Match::Context & c, Vector3D<float> const & axis, float angle)
{
	c.Note("axis (%.9g, %.9g, %.9g), angle %.9g", static_cast<double>(axis.X), static_cast<double>(axis.Y),
		static_cast<double>(axis.Z), static_cast<double>(angle));
	Results r(c);
	Quaternion * theirReturn = nullptr;
	Quaternion * myReturn = nullptr;
	if (!c.Theirs([&] { theirReturn = Fastcall<Quaternion *>(0x646480, &r.Theirs, &axis, angle); })
		|| !c.Ours([&] { myReturn = Quaternion::FromAxis(&r.Ours, axis, angle); }))
		return;
	r.Compare(c);
	c.Expect("returns the result", theirReturn == &r.Theirs, myReturn == &r.Ours);
}

} // namespace

// Axes of any length (unit ones mostly, the zero axis), angles within a few
// turns.
MATCH(0x646480, "Quaternion::FromAxis", 5000)
{
	Vector3D<float> axis;
	switch (c.Random.Range(0, 3)) {
	case 0: {
		Quaternion const q = Any_Quaternion(c);
		axis = Vector3D<float>(q.X, q.Y, q.Z);
		break;
	}
	case 1: axis = Vector3D<float>(c.Random.Chance(50) ? 0.0f : 1.0f, 0.0f, 0.0f); break; // zero, or the X axis
	default: axis = Vector3D<float>(Part(c), Part(c), Part(c)); break;
	}
	float const angle = c.Random.Chance(15) ? Part(c) : static_cast<float>(c.Random.Uniform(-12.6, 12.6));
	From_Axis(c, axis, angle);
}

MATCH(0x646480, "Quaternion::FromAxis of NaN")
{
	float v[4] = {Part(c), Part(c), Part(c), static_cast<float>(c.Random.Uniform(-6.3, 6.3))};
	v[c.Random.Range(0, 3)] = Not_Finite(c);
	From_Axis(c, Vector3D<float>(v[0], v[1], v[2]), v[3]);
}

namespace {

void Slerp(Match::Context & c, Quaternion const & a, Quaternion const & b, float t)
{
	Note(c, "a", a);
	Note(c, "b", b);
	c.Note("t %.9g", static_cast<double>(t));
	Results r(c);
	Quaternion * theirReturn = nullptr;
	Quaternion * myReturn = nullptr;
	if (!c.Theirs([&] { theirReturn = Fastcall<Quaternion *>(0x646590, &r.Theirs, &a, &b, t); })
		|| !c.Ours([&] { myReturn = Quaternion::Slerp(&r.Ours, a, b, t); }))
		return;
	r.Compare(c);
	c.Expect("returns the result", theirReturn == &r.Theirs, myReturn == &r.Ours);
}

} // namespace

// Unit quaternions (the same, opposite and near ones too), t within [0, 1]
// mostly.
MATCH(0x646590, "Quaternion::Slerp", 5000)
{
	Quaternion const a = Any_Quaternion(c);
	Quaternion b = Any_Quaternion(c);
	switch (c.Random.Range(0, 6)) {
	case 0: b = a; break;
	case 1: b = Quaternion(-a.X, -a.Y, -a.Z, -a.W); break;
	case 2: b = Quaternion(a.X + 1e-4f, a.Y, a.Z - 1e-4f, a.W); break;
	default: break;
	}
	float const t = c.Random.Chance(15) ? Part(c) : c.Random.Chance(10) ? static_cast<float>(c.Random.Range(0, 1))
																		  : static_cast<float>(c.Random.Uniform(0.0, 1.0));
	Slerp(c, a, b, t);
}

MATCH(0x646590, "Quaternion::Slerp of NaN")
{
	switch (c.Random.Range(0, 2)) {
	case 0: Slerp(c, Any_Not_Finite(c), Any_Quaternion(c), static_cast<float>(c.Random.Uniform(0.0, 1.0))); break;
	case 1: Slerp(c, Any_Quaternion(c), Any_Not_Finite(c), static_cast<float>(c.Random.Uniform(0.0, 1.0))); break;
	default: Slerp(c, Any_Quaternion(c), Any_Quaternion(c), Not_Finite(c)); break;
	}
}
