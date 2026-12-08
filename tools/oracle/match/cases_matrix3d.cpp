// Matrix3D (src/graphics/matrix3d.cpp, the quaternion conversions and the
// voxel table copies, and src/graphics/matrix3dmath.cpp, the matrix's own
// arithmetic) against the executable. A Matrix3D is twelve floats, row by
// row, in both; a Vector3D<float> three, a Quaternion four.
//
// Matrices are what the voxel renderer builds: rotations (from a unit
// quaternion) with a translation in leptons mostly, any twelve finite
// floats besides. NaN and infinite elements go to the "of NaN" cases.
#include "match.h"

#include <cmath>
#include <new>

#include "core/basicstructures.h"
#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "graphics/quaternion.h"
#include "graphics/voxeltables.h"

using Match::Fastcall;
using Match::Global;
using Match::Thiscall;

namespace {

static_assert(sizeof(Matrix3D) == 0x30);
static_assert(sizeof(Vector3D<float>) == 12);
static_assert(sizeof(Quaternion) == 0x10);

// A finite float: within [-1, 1] mostly, the edges, and larger values.
float Part(Match::Context & c)
{
	static float const edges[] = {0.0f, -0.0f, 1.0f, -1.0f, 0.5f, -0.5f, 0.70710677f, -0.70710677f, 1e-20f, -1e-20f,
		1e-40f, 2.0f, 256.0f, 1e20f, -1e20f};
	switch (c.Random.Range(0, 5)) {
	case 0:
	case 1: return static_cast<float>(c.Random.Uniform(-1.0, 1.0));
	case 2: return edges[c.Random.Range(0, static_cast<int>(sizeof edges / sizeof edges[0]) - 1)];
	case 3: return static_cast<float>(c.Random.Uniform(-100.0, 100.0));
	case 4: return static_cast<float>(c.Random.Uniform(-30000.0, 30000.0));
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

// An angle in radians: within a turn or two mostly, any finite float now
// and then.
float Angle(Match::Context & c)
{
	switch (c.Random.Range(0, 5)) {
	case 0: return 0.0f;
	case 1: return Part(c);
	default: return static_cast<float>(c.Random.Uniform(-7.0, 7.0));
	}
}

Quaternion Unit_Quaternion(Match::Context & c)
{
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

// A rotation with a translation (60 %; in double, rounded to floats), or
// twelve finite floats.
Matrix3D Any_Matrix(Match::Context & c)
{
	Matrix3D m;
	if (c.Random.Chance(60)) {
		Quaternion const q = Unit_Quaternion(c);
		double const x = q.X, y = q.Y, z = q.Z, w = q.W;
		double const r[3][3] = {
			{1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)},
			{2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)},
			{2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)},
		};
		double const scale = c.Random.Chance(20) ? c.Random.Uniform(0.1, 10.0) : 1.0;
		for (int i = 0; i < 3; ++i) {
			for (int j = 0; j < 3; ++j)
				m.row[i][j] = static_cast<float>(r[i][j] * scale);
			m.row[i][3] = c.Random.Chance(20) ? 0.0f : static_cast<float>(c.Random.Uniform(-3000.0, 3000.0));
		}
		return m;
	}
	for (auto & row : m.row) {
		for (float & x : row)
			x = Part(c);
	}
	return m;
}

// One to three elements made a NaN or an infinity.
Matrix3D Any_Not_Finite(Match::Context & c)
{
	Matrix3D m = Any_Matrix(c);
	float * elements = &m.row[0][0];
	for (int i = c.Random.Range(1, 3); i > 0; --i)
		elements[c.Random.Range(0, 11)] = Not_Finite(c);
	return m;
}

Vector3D<float> Any_Vector(Match::Context & c)
{
	if (c.Random.Chance(50))
		return Vector3D<float>(static_cast<float>(c.Random.Uniform(-3000.0, 3000.0)),
			static_cast<float>(c.Random.Uniform(-3000.0, 3000.0)), static_cast<float>(c.Random.Uniform(-3000.0, 3000.0)));
	return Vector3D<float>(Part(c), Part(c), Part(c));
}

Vector3D<float> Not_Finite_Vector(Match::Context & c)
{
	Vector3D<float> v = Any_Vector(c);
	(&v.X)[c.Random.Range(0, 2)] = Not_Finite(c);
	return v;
}

void Note(Match::Context & c, char const * what, Matrix3D const & m)
{
	c.Note("%s [%.9g %.9g %.9g %.9g | %.9g %.9g %.9g %.9g | %.9g %.9g %.9g %.9g]", what, static_cast<double>(m.row[0][0]),
		static_cast<double>(m.row[0][1]), static_cast<double>(m.row[0][2]), static_cast<double>(m.row[0][3]),
		static_cast<double>(m.row[1][0]), static_cast<double>(m.row[1][1]), static_cast<double>(m.row[1][2]),
		static_cast<double>(m.row[1][3]), static_cast<double>(m.row[2][0]), static_cast<double>(m.row[2][1]),
		static_cast<double>(m.row[2][2]), static_cast<double>(m.row[2][3]));
}

void Note(Match::Context & c, char const * what, Vector3D<float> const & v)
{
	c.Note("%s (%.9g, %.9g, %.9g)", what, static_cast<double>(v.X), static_cast<double>(v.Y), static_cast<double>(v.Z));
}

// A matrix on both sides, the same bytes.
struct Pair
{
	Matrix3D Theirs;
	Matrix3D Ours;

	Pair(Match::Context & c, Matrix3D const & m, char const * what = "matrix")
	{
		Theirs = Ours = m;
		Note(c, what, m);
	}

	// Garbage, alike.
	explicit Pair(Match::Context & c)
	{
		c.Random.Fill(&Theirs, sizeof Theirs);
		Ours = Theirs;
	}

	void Compare(Match::Context & c, char const * what = "matrix")
	{
		c.Expect_Bytes(what, &Theirs, &Ours, sizeof Ours);
	}
};

// A method changing the matrix in place: `call` runs the executable's
// (given its this), `ours` the conversion.
template<class T, class O>
void In_Place(Match::Context & c, Matrix3D const & m, T theirs, O ours)
{
	Pair p(c, m);
	if (!c.Theirs([&] { theirs(&p.Theirs); }) || !c.Ours([&] { ours(&p.Ours); }))
		return;
	p.Compare(c);
}

} // namespace

// ---------------------------------------------------------------------------
// matrix3d.cpp

namespace {

void To_Quaternion(Match::Context & c, Matrix3D const & m)
{
	Note(c, "matrix", m);
	Quaternion theirs, ours;
	c.Random.Fill(&theirs, sizeof theirs);
	ours = theirs;
	Quaternion * theirReturn = nullptr;
	Quaternion * myReturn = nullptr;
	if (!c.Theirs([&] { theirReturn = Fastcall<Quaternion *>(0x646730, &theirs, &m); })
		|| !c.Ours([&] { myReturn = Matrix3D::ToQuaternion(&ours, &m); }))
		return;
	c.Expect_Bytes("quaternion", &theirs, &ours, sizeof ours);
	c.Expect("returns the quaternion", theirReturn == &theirs, myReturn == &ours);
}

} // namespace

// Rotations, their negated traces (the largest diagonal element decides),
// zero traces, and any twelve floats.
MATCH(0x646730, "Matrix3D::ToQuaternion", 5000)
{
	Matrix3D m = Any_Matrix(c);
	if (c.Random.Chance(10))
		m.row[2][2] = -(m.row[0][0] + m.row[1][1]); // a zero trace, or nearly
	To_Quaternion(c, m);
}

MATCH(0x646730, "Matrix3D::ToQuaternion of NaN") { To_Quaternion(c, Any_Not_Finite(c)); }

namespace {

void From_Quaternion(Match::Context & c, Quaternion const & q)
{
	c.Note("quaternion (%.9g, %.9g, %.9g, %.9g)", static_cast<double>(q.X), static_cast<double>(q.Y),
		static_cast<double>(q.Z), static_cast<double>(q.W));
	Pair p(c);
	if (!c.Theirs([&] { Fastcall<void>(0x646980, &p.Theirs, &q); }) || !c.Ours([&] { Matrix3D::FromQuaternion(&p.Ours, &q); }))
		return;
	p.Compare(c);
}

} // namespace

MATCH(0x646980, "Matrix3D::FromQuaternion", 5000)
{
	From_Quaternion(c, c.Random.Chance(70) ? Unit_Quaternion(c) : Quaternion(Part(c), Part(c), Part(c), Part(c)));
}

MATCH(0x646980, "Matrix3D::FromQuaternion of NaN")
{
	Quaternion q = Unit_Quaternion(c);
	(&q.X)[c.Random.Range(0, 3)] = Not_Finite(c);
	From_Quaternion(c, q);
}

// The voxel tables: the executable's and ours filled with the same bytes.
MATCH(0x754BE0, "GetVoxelDefaultMatrix")
{
	c.Random.Fill(&VoxelDefaultMatrix, sizeof VoxelDefaultMatrix);
	std::memcpy(&Global<unsigned char>(0xB44318), &VoxelDefaultMatrix, sizeof VoxelDefaultMatrix);
	Pair p(c);
	Matrix3D * theirReturn = nullptr;
	Matrix3D * myReturn = nullptr;
	if (!c.Theirs([&] { theirReturn = Fastcall<Matrix3D *>(0x754BE0, &p.Theirs); })
		|| !c.Ours([&] { myReturn = GetVoxelDefaultMatrix(&p.Ours); }))
		return;
	p.Compare(c);
	c.Expect("returns the result", theirReturn == &p.Theirs, myReturn == &p.Ours);
}

MATCH(0x755990, "CopyVoxelSlopeMatrix")
{
	c.Random.Fill(VoxelSlopeMatrix, sizeof VoxelSlopeMatrix);
	std::memcpy(&Global<unsigned char>(0xB43F10), VoxelSlopeMatrix, sizeof VoxelSlopeMatrix);
	int const slope = c.Random.Range(0, 20);
	c.Note("slope %d", slope);
	Pair p(c);
	if (!c.Theirs([&] { Fastcall<void>(0x755990, slope, &p.Theirs); }) || !c.Ours([&] { CopyVoxelSlopeMatrix(slope, &p.Ours); }))
		return;
	p.Compare(c);
}

MATCH(0x7559B0, "CopyVoxelRampMatrix")
{
	c.Random.Fill(VoxelRampMatrix, sizeof VoxelRampMatrix);
	std::memcpy(&Global<unsigned char>(0xB45188), VoxelRampMatrix, sizeof VoxelRampMatrix);
	int const ramp = c.Random.Range(0, 20);
	c.Note("ramp %d", ramp);
	Pair p(c);
	if (!c.Theirs([&] { Fastcall<void>(0x7559B0, &p.Theirs, ramp); }) || !c.Ours([&] { CopyVoxelRampMatrix(&p.Ours, ramp); }))
		return;
	p.Compare(c);
}

// Directions 0 to 7 (4 to 7 take the entry four before).
MATCH(0x755C60, "GetCliffMatrix")
{
	c.Random.Fill(VoxelCliffMatrix, sizeof VoxelCliffMatrix);
	std::memcpy(&Global<unsigned char>(0xB450B8), VoxelCliffMatrix, sizeof VoxelCliffMatrix);
	int const direction = c.Random.Range(0, 7);
	c.Note("direction %d", direction);
	Pair p(c);
	Matrix3D * theirReturn = nullptr;
	Matrix3D * myReturn = nullptr;
	if (!c.Theirs([&] { theirReturn = Fastcall<Matrix3D *>(0x755C60, &p.Theirs, direction); })
		|| !c.Ours([&] { myReturn = GetCliffMatrix(&p.Ours, direction); }))
		return;
	p.Compare(c);
	c.Expect("returns the result", theirReturn == &p.Theirs, myReturn == &p.Ours);
}

// ---------------------------------------------------------------------------
// matrix3dmath.cpp: the copies and constructors

MATCH(0x5AE860, "Matrix3D::MakeIdentity")
{
	Pair p(c);
	if (!c.Theirs([&] { Thiscall<void>(0x5AE860, &p.Theirs); }) || !c.Ours([&] { Matrix3D_MakeIdentity(&p.Ours); }))
		return;
	p.Compare(c);
}

MATCH(0x5AE610, "Matrix3D::Matrix3D(Matrix3D const &)")
{
	Matrix3D const other = c.Random.Chance(80) ? Any_Matrix(c) : Any_Not_Finite(c);
	Pair p(c);
	if (!c.Theirs([&] { Thiscall<void *>(0x5AE610, &p.Theirs, &other); }) || !c.Ours([&] { Matrix3D_Assign(&p.Ours, &other); }))
		return;
	p.Compare(c);
}

MATCH(0x5AE5E0, "Matrix3D::operator=")
{
	Matrix3D const other = c.Random.Chance(80) ? Any_Matrix(c) : Any_Not_Finite(c);
	Pair p(c);
	Matrix3D * theirReturn = nullptr;
	Matrix3D * myReturn = nullptr;
	if (!c.Theirs([&] { theirReturn = Thiscall<Matrix3D *>(0x5AE5E0, &p.Theirs, &other); })
		|| !c.Ours([&] { myReturn = Matrix3D_OperatorAssign(&p.Ours, &other); }))
		return;
	p.Compare(c);
	c.Expect("returns this", theirReturn == &p.Theirs, myReturn == &p.Ours);
}

MATCH(0x5AFC00, "Matrix3D::Copy")
{
	Matrix3D const other = c.Random.Chance(80) ? Any_Matrix(c) : Any_Not_Finite(c);
	Pair p(c);
	Matrix3D * theirReturn = nullptr;
	Matrix3D * myReturn = nullptr;
	if (!c.Theirs([&] { theirReturn = Fastcall<Matrix3D *>(0x5AFC00, &p.Theirs, &other); })
		|| !c.Ours([&] { myReturn = Matrix3D_Copy(&p.Ours, &other); }))
		return;
	p.Compare(c);
	c.Expect("returns this", theirReturn == &p.Theirs, myReturn == &p.Ours);
}

MATCH(0x5AE630, "Matrix3D::Matrix3D(12 floats)")
{
	float v[12];
	for (float & x : v)
		x = c.Random.Chance(95) ? Part(c) : Not_Finite(c);
	Pair p(c);
	if (!c.Theirs([&] { Thiscall<void *>(0x5AE630, &p.Theirs, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], v[11]); })
		|| !c.Ours([&] { Matrix3D_Set(&p.Ours, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], v[11]); }))
		return;
	p.Compare(c);
}

MATCH(0x5AE690, "Matrix3D::Matrix3D(4 vectors)")
{
	Vector3D<float> const x = Any_Vector(c), y = Any_Vector(c), z = Any_Vector(c), position = Any_Vector(c);
	Pair p(c);
	if (!c.Theirs([&] { Thiscall<void *>(0x5AE690, &p.Theirs, &x, &y, &z, &position); })
		|| !c.Ours([&] { Matrix3D_SetColumns(&p.Ours, &x, &y, &z, &position); }))
		return;
	p.Compare(c);
}

MATCH(0x5AE6F0, "Matrix3D::Matrix3D(float, float)", 5000)
{
	float const z = Angle(c), x = Angle(c);
	c.Note("z %.9g, x %.9g", static_cast<double>(z), static_cast<double>(x));
	Pair p(c);
	if (!c.Theirs([&] { Thiscall<void *>(0x5AE6F0, &p.Theirs, z, x); }) || !c.Ours([&] { Matrix3D_MakeZXZ(&p.Ours, z, x); }))
		return;
	p.Compare(c);
}

namespace {

void Axis_Rotation(Match::Context & c, Vector3D<float> const & axis, float angle)
{
	Note(c, "axis", axis);
	c.Note("angle %.9g", static_cast<double>(angle));
	Pair p(c);
	if (!c.Theirs([&] { Thiscall<void *>(0x5AE750, &p.Theirs, &axis, angle); })
		|| !c.Ours([&] { Matrix3D_MakeAxisRotation(&p.Ours, &axis, angle); }))
		return;
	p.Compare(c);
}

} // namespace

// Unit axes mostly.
MATCH(0x5AE750, "Matrix3D::Matrix3D(Vector3D<float> *, float)", 5000)
{
	Vector3D<float> axis;
	if (c.Random.Chance(70)) {
		Quaternion const q = Unit_Quaternion(c);
		double const length = std::sqrt(double(q.X) * q.X + double(q.Y) * q.Y + double(q.Z) * q.Z);
		axis = length > 1e-3 ? Vector3D<float>(static_cast<float>(q.X / length), static_cast<float>(q.Y / length),
								   static_cast<float>(q.Z / length))
							 : Vector3D<float>(0.0f, 0.0f, 1.0f);
	} else {
		axis = Any_Vector(c);
	}
	Axis_Rotation(c, axis, Angle(c));
}

MATCH(0x5AE750, "Matrix3D::Matrix3D(Vector3D<float> *, float) of NaN")
{
	bool const angle = c.Random.Chance(30);
	Axis_Rotation(c, angle ? Any_Vector(c) : Not_Finite_Vector(c), angle ? Not_Finite(c) : Angle(c));
}

// ---------------------------------------------------------------------------
// The in-place operations, each also "of NaN" (a matrix or an argument not
// finite).

namespace {

// An offset or a factor: leptons, ratios, the edges.
float Amount(Match::Context & c)
{
	return c.Random.Chance(40) ? static_cast<float>(c.Random.Uniform(-3000.0, 3000.0)) : Part(c);
}

// A sine or cosine pair's member: within [-1, 1] mostly.
float Unit(Match::Context & c)
{
	return c.Random.Chance(80) ? static_cast<float>(c.Random.Uniform(-1.0, 1.0)) : Part(c);
}

void Translate_3(Matrix3D * m, float x, float y, float z) { Matrix3D_Translate(m, x, y, z); }
void Scale_1(Matrix3D * m, float f) { Matrix3D_Scale(m, f); }
void Scale_3(Matrix3D * m, float x, float y, float z) { Matrix3D_Scale(m, x, y, z); }
void RotateX_2(Matrix3D * m, float s, float c) { Matrix3D_RotateX(m, s, c); }
void RotateY_2(Matrix3D * m, float s, float c) { Matrix3D_RotateY(m, s, c); }
void RotateZ_2(Matrix3D * m, float s, float c) { Matrix3D_RotateZ(m, s, c); }
void RotateX_1(Matrix3D * m, float a) { Matrix3D_RotateX(m, a); }
void RotateY_1(Matrix3D * m, float a) { Matrix3D_RotateY(m, a); }
void RotateZ_1(Matrix3D * m, float a) { Matrix3D_RotateZ(m, a); }

// An operation of one, two or three float arguments, on a finite matrix
// and arguments, or (`nan`) with the matrix or an argument not finite.
template<int N, class O>
void Operation(Match::Context & c, unsigned address, O ours, float (*argument)(Match::Context &), bool nan)
{
	bool const matrix = nan && c.Random.Chance(50);
	float v[3] = {argument(c), argument(c), argument(c)};
	if (nan && !matrix)
		v[c.Random.Range(0, N - 1)] = Not_Finite(c);
	c.Note("arguments %.9g, %.9g, %.9g (of %d)", static_cast<double>(v[0]), static_cast<double>(v[1]), static_cast<double>(v[2]), N);
	In_Place(c, matrix ? Any_Not_Finite(c) : Any_Matrix(c),
		[&](Matrix3D * m) {
			if constexpr (N == 1)
				Thiscall<void>(address, m, v[0]);
			else if constexpr (N == 2)
				Thiscall<void>(address, m, v[0], v[1]);
			else
				Thiscall<void>(address, m, v[0], v[1], v[2]);
		},
		[&](Matrix3D * m) {
			if constexpr (N == 1)
				ours(m, v[0]);
			else if constexpr (N == 2)
				ours(m, v[0], v[1]);
			else
				ours(m, v[0], v[1], v[2]);
		});
}

} // namespace

MATCH(0x5AE890, "Matrix3D::Translate(float, float, float)", 3000) { Operation<3>(c, 0x5AE890, Translate_3, Amount, false); }
MATCH(0x5AE890, "Matrix3D::Translate(float, float, float) of NaN", 1000) { Operation<3>(c, 0x5AE890, Translate_3, Amount, true); }
MATCH(0x5AE980, "Matrix3D::TranslateX", 3000) { Operation<1>(c, 0x5AE980, Matrix3D_TranslateX, Amount, false); }
MATCH(0x5AE980, "Matrix3D::TranslateX of NaN", 1000) { Operation<1>(c, 0x5AE980, Matrix3D_TranslateX, Amount, true); }
MATCH(0x5AE9B0, "Matrix3D::TranslateY", 3000) { Operation<1>(c, 0x5AE9B0, Matrix3D_TranslateY, Amount, false); }
MATCH(0x5AE9B0, "Matrix3D::TranslateY of NaN", 1000) { Operation<1>(c, 0x5AE9B0, Matrix3D_TranslateY, Amount, true); }
MATCH(0x5AE9E0, "Matrix3D::TranslateZ", 3000) { Operation<1>(c, 0x5AE9E0, Matrix3D_TranslateZ, Amount, false); }
MATCH(0x5AE9E0, "Matrix3D::TranslateZ of NaN", 1000) { Operation<1>(c, 0x5AE9E0, Matrix3D_TranslateZ, Amount, true); }
MATCH(0x5AEA10, "Matrix3D::Scale(float)", 3000) { Operation<1>(c, 0x5AEA10, Scale_1, Amount, false); }
MATCH(0x5AEA10, "Matrix3D::Scale(float) of NaN", 1000) { Operation<1>(c, 0x5AEA10, Scale_1, Amount, true); }
MATCH(0x5AEAD0, "Matrix3D::ScaleX", 3000) { Operation<1>(c, 0x5AEAD0, Matrix3D_ScaleX, Amount, false); }
MATCH(0x5AEAD0, "Matrix3D::ScaleX of NaN", 1000) { Operation<1>(c, 0x5AEAD0, Matrix3D_ScaleX, Amount, true); }
MATCH(0x5AEAF0, "Matrix3D::ScaleY", 3000) { Operation<1>(c, 0x5AEAF0, Matrix3D_ScaleY, Amount, false); }
MATCH(0x5AEAF0, "Matrix3D::ScaleY of NaN", 1000) { Operation<1>(c, 0x5AEAF0, Matrix3D_ScaleY, Amount, true); }
MATCH(0x5AEB20, "Matrix3D::ScaleZ", 3000) { Operation<1>(c, 0x5AEB20, Matrix3D_ScaleZ, Amount, false); }
MATCH(0x5AEB20, "Matrix3D::ScaleZ of NaN", 1000) { Operation<1>(c, 0x5AEB20, Matrix3D_ScaleZ, Amount, true); }
MATCH(0x5AEA70, "Matrix3D::Scale(float, float, float)", 3000) { Operation<3>(c, 0x5AEA70, Scale_3, Amount, false); }
MATCH(0x5AEA70, "Matrix3D::Scale(float, float, float) of NaN", 1000) { Operation<3>(c, 0x5AEA70, Scale_3, Amount, true); }
MATCH(0x5AEB50, "Matrix3D::ShearYZ", 3000) { Operation<2>(c, 0x5AEB50, Matrix3D_ShearYZ, Amount, false); }
MATCH(0x5AEB50, "Matrix3D::ShearYZ of NaN", 1000) { Operation<2>(c, 0x5AEB50, Matrix3D_ShearYZ, Amount, true); }
MATCH(0x5AEBA0, "Matrix3D::ShearXY", 3000) { Operation<2>(c, 0x5AEBA0, Matrix3D_ShearXY, Amount, false); }
MATCH(0x5AEBA0, "Matrix3D::ShearXY of NaN", 1000) { Operation<2>(c, 0x5AEBA0, Matrix3D_ShearXY, Amount, true); }
MATCH(0x5AEBF0, "Matrix3D::ShearXZ", 3000) { Operation<2>(c, 0x5AEBF0, Matrix3D_ShearXZ, Amount, false); }
MATCH(0x5AEBF0, "Matrix3D::ShearXZ of NaN", 1000) { Operation<2>(c, 0x5AEBF0, Matrix3D_ShearXZ, Amount, true); }
MATCH(0x5AF000, "Matrix3D::RotateX(float, float)", 3000) { Operation<2>(c, 0x5AF000, RotateX_2, Unit, false); }
MATCH(0x5AF000, "Matrix3D::RotateX(float, float) of NaN", 1000) { Operation<2>(c, 0x5AF000, RotateX_2, Unit, true); }
MATCH(0x5AF120, "Matrix3D::RotateY(float, float)", 3000) { Operation<2>(c, 0x5AF120, RotateY_2, Unit, false); }
MATCH(0x5AF120, "Matrix3D::RotateY(float, float) of NaN", 1000) { Operation<2>(c, 0x5AF120, RotateY_2, Unit, true); }
MATCH(0x5AF240, "Matrix3D::RotateZ(float, float)", 3000) { Operation<2>(c, 0x5AF240, RotateZ_2, Unit, false); }
MATCH(0x5AF240, "Matrix3D::RotateZ(float, float) of NaN", 1000) { Operation<2>(c, 0x5AF240, RotateZ_2, Unit, true); }
MATCH(0x5AEC40, "Matrix3D::PreRotateX", 3000) { Operation<1>(c, 0x5AEC40, Matrix3D_PreRotateX, Angle, false); }
MATCH(0x5AEC40, "Matrix3D::PreRotateX of NaN", 1000) { Operation<1>(c, 0x5AEC40, Matrix3D_PreRotateX, Angle, true); }
MATCH(0x5AED50, "Matrix3D::PreRotateY", 3000) { Operation<1>(c, 0x5AED50, Matrix3D_PreRotateY, Angle, false); }
MATCH(0x5AED50, "Matrix3D::PreRotateY of NaN", 1000) { Operation<1>(c, 0x5AED50, Matrix3D_PreRotateY, Angle, true); }
MATCH(0x5AEE50, "Matrix3D::PreRotateZ", 3000) { Operation<1>(c, 0x5AEE50, Matrix3D_PreRotateZ, Angle, false); }
MATCH(0x5AEE50, "Matrix3D::PreRotateZ of NaN", 1000) { Operation<1>(c, 0x5AEE50, Matrix3D_PreRotateZ, Angle, true); }
MATCH(0x5AEF60, "Matrix3D::RotateX(float)", 3000) { Operation<1>(c, 0x5AEF60, RotateX_1, Angle, false); }
MATCH(0x5AEF60, "Matrix3D::RotateX(float) of NaN", 1000) { Operation<1>(c, 0x5AEF60, RotateX_1, Angle, true); }
MATCH(0x5AF080, "Matrix3D::RotateY(float)", 3000) { Operation<1>(c, 0x5AF080, RotateY_1, Angle, false); }
MATCH(0x5AF080, "Matrix3D::RotateY(float) of NaN", 1000) { Operation<1>(c, 0x5AF080, RotateY_1, Angle, true); }
MATCH(0x5AF1A0, "Matrix3D::RotateZ(float)", 3000) { Operation<1>(c, 0x5AF1A0, RotateZ_1, Angle, false); }
MATCH(0x5AF1A0, "Matrix3D::RotateZ(float) of NaN", 1000) { Operation<1>(c, 0x5AF1A0, RotateZ_1, Angle, true); }

namespace {

void Translate_Vector(Match::Context & c, Matrix3D const & m, Vector3D<float> const & v)
{
	Note(c, "offset", v);
	In_Place(c, m, [&](Matrix3D * t) { Thiscall<void>(0x5AE8F0, t, &v); }, [&](Matrix3D * o) { Matrix3D_TranslateVector(o, &v); });
}

} // namespace

MATCH(0x5AE8F0, "Matrix3D::Translate(Vector3D<float> const &)", 3000) { Translate_Vector(c, Any_Matrix(c), Any_Vector(c)); }

MATCH(0x5AE8F0, "Matrix3D::Translate(Vector3D<float> const &) of NaN", 1000)
{
	bool const matrix = c.Random.Chance(50);
	Translate_Vector(c, matrix ? Any_Not_Finite(c) : Any_Matrix(c), matrix ? Any_Vector(c) : Not_Finite_Vector(c));
}

// ---------------------------------------------------------------------------
// Vectors through a matrix, products, the transpose, the getters.

namespace {

// RotateVector (a __thiscall: the matrix in ECX, then the result and the
// vector) and MatrixApply (a __fastcall: the result in ECX, the matrix in
// EDX, the vector on the stack).
void Vector_Through(Match::Context & c, bool apply, Matrix3D const & m, Vector3D<float> const & v)
{
	Note(c, "matrix", m);
	Note(c, "vector", v);
	Vector3D<float> theirs, ours;
	c.Random.Fill(&theirs, sizeof theirs);
	ours = theirs;
	Vector3D<float> * theirReturn = nullptr;
	if (!c.Theirs([&] {
			theirReturn = apply ? Fastcall<Vector3D<float> *>(0x5AFB80, &theirs, &m, &v) : Thiscall<Vector3D<float> *>(0x5AF4D0, &m, &theirs, &v);
		})
		|| !c.Ours([&] {
			   if (apply)
				   Matrix3D_MatrixApply(&ours, &m, &v);
			   else
				   Matrix3D_RotateVector(&ours, &m, &v);
		   }))
		return;
	c.Expect_Bytes("vector", &theirs, &ours, sizeof ours);
	c.Expect("returns the result", theirReturn == &theirs, true);
}

} // namespace

MATCH(0x5AF4D0, "Matrix3D::RotateVector", 5000) { Vector_Through(c, false, Any_Matrix(c), Any_Vector(c)); }
MATCH(0x5AF4D0, "Matrix3D::RotateVector of NaN", 1000)
{
	bool const matrix = c.Random.Chance(50);
	Vector_Through(c, false, matrix ? Any_Not_Finite(c) : Any_Matrix(c), matrix ? Any_Vector(c) : Not_Finite_Vector(c));
}
MATCH(0x5AFB80, "Matrix3D::MatrixApply", 5000) { Vector_Through(c, true, Any_Matrix(c), Any_Vector(c)); }
MATCH(0x5AFB80, "Matrix3D::MatrixApply of NaN", 1000)
{
	bool const matrix = c.Random.Chance(50);
	Vector_Through(c, true, matrix ? Any_Not_Finite(c) : Any_Matrix(c), matrix ? Any_Vector(c) : Not_Finite_Vector(c));
}

namespace {

// MatrixMultiply: the result in ECX, `a` in EDX, `b` on the stack; the
// result may be either operand.
void Multiply(Match::Context & c, Matrix3D const & a, Matrix3D const & b)
{
	Note(c, "a", a);
	Note(c, "b", b);
	int const into = c.Random.Range(0, 2); // 0 apart, 1 into a, 2 into b
	c.Note("result %s", into == 0 ? "apart" : into == 1 ? "into a" : "into b");
	Pair pa(c, a, "a"), pb(c, b, "b"), result(c);
	Matrix3D * const theirOut = into == 0 ? &result.Theirs : into == 1 ? &pa.Theirs : &pb.Theirs;
	Matrix3D * const myOut = into == 0 ? &result.Ours : into == 1 ? &pa.Ours : &pb.Ours;
	if (!c.Theirs([&] { Fastcall<void>(0x5AF980, theirOut, &pa.Theirs, &pb.Theirs); })
		|| !c.Ours([&] { Matrix3D_MatrixMultiply(myOut, &pa.Ours, &pb.Ours); }))
		return;
	result.Compare(c, "result");
	pa.Compare(c, "a");
	pb.Compare(c, "b");
}

void Transpose(Match::Context & c, Matrix3D const & m)
{
	bool const same = c.Random.Chance(30);
	c.Note("result %s", same ? "into the source" : "apart");
	Pair source(c, m, "source"), result(c);
	Matrix3D * const theirOut = same ? &source.Theirs : &result.Theirs;
	Matrix3D * const myOut = same ? &source.Ours : &result.Ours;
	if (!c.Theirs([&] { Fastcall<void>(0x5AFC20, theirOut, &source.Theirs); })
		|| !c.Ours([&] { Matrix3D_TransposeMatrix(myOut, &source.Ours); }))
		return;
	result.Compare(c, "result");
	source.Compare(c, "source");
}

} // namespace

MATCH(0x5AF980, "Matrix3D::MatrixMultiply", 5000) { Multiply(c, Any_Matrix(c), Any_Matrix(c)); }
MATCH(0x5AF980, "Matrix3D::MatrixMultiply of NaN", 1000)
{
	bool const first = c.Random.Chance(50);
	Multiply(c, first ? Any_Not_Finite(c) : Any_Matrix(c), first ? Any_Matrix(c) : Any_Not_Finite(c));
}
MATCH(0x5AFC20, "Matrix3D::TransposeMatrix", 5000) { Transpose(c, Any_Matrix(c)); }
MATCH(0x5AFC20, "Matrix3D::TransposeMatrix of NaN", 1000) { Transpose(c, Any_Not_Finite(c)); }

namespace {

template<class R, class F>
void Getter(Match::Context & c, unsigned address, Matrix3D const & m, F ours)
{
	Note(c, "matrix", m);
	R theirs{}, mine{};
	if (!c.Theirs([&] { theirs = Thiscall<R>(address, &m); }) || !c.Ours([&] { mine = ours(&m); }))
		return;
	c.Expect("result", theirs, mine);
}

} // namespace

MATCH(0x5AF2C0, "Matrix3D::GetXVal") { Getter<float>(c, 0x5AF2C0, Any_Matrix(c), Matrix3D_GetXVal); }
MATCH(0x5AF310, "Matrix3D::GetYVal") { Getter<float>(c, 0x5AF310, Any_Matrix(c), Matrix3D_GetYVal); }
MATCH(0x5AF360, "Matrix3D::GetZVal") { Getter<float>(c, 0x5AF360, Any_Matrix(c), Matrix3D_GetZVal); }
MATCH(0x5AF3B0, "Matrix3D::GetXRotation", 5000) { Getter<double>(c, 0x5AF3B0, Any_Matrix(c), Matrix3D_GetXRotation); }
MATCH(0x5AF410, "Matrix3D::GetYRotation", 5000) { Getter<double>(c, 0x5AF410, Any_Matrix(c), Matrix3D_GetYRotation); }
MATCH(0x5AF470, "Matrix3D::GetZRotation", 5000) { Getter<double>(c, 0x5AF470, Any_Matrix(c), Matrix3D_GetZRotation); }
MATCH(0x5AF2C0, "Matrix3D::GetXVal of NaN") { Getter<float>(c, 0x5AF2C0, Any_Not_Finite(c), Matrix3D_GetXVal); }
MATCH(0x5AF310, "Matrix3D::GetYVal of NaN") { Getter<float>(c, 0x5AF310, Any_Not_Finite(c), Matrix3D_GetYVal); }
MATCH(0x5AF360, "Matrix3D::GetZVal of NaN") { Getter<float>(c, 0x5AF360, Any_Not_Finite(c), Matrix3D_GetZVal); }
MATCH(0x5AF3B0, "Matrix3D::GetXRotation of NaN") { Getter<double>(c, 0x5AF3B0, Any_Not_Finite(c), Matrix3D_GetXRotation); }
MATCH(0x5AF410, "Matrix3D::GetYRotation of NaN") { Getter<double>(c, 0x5AF410, Any_Not_Finite(c), Matrix3D_GetYRotation); }
MATCH(0x5AF470, "Matrix3D::GetZRotation of NaN") { Getter<double>(c, 0x5AF470, Any_Not_Finite(c), Matrix3D_GetZRotation); }

// ---------------------------------------------------------------------------
// LookAt1 and LookAt2: a __thiscall (the matrix, then from, to, roll).

namespace {

template<class F>
void Look_At(Match::Context & c, unsigned address, Vector3D<float> const & from, Vector3D<float> const & to, float roll, F ours)
{
	Note(c, "from", from);
	Note(c, "to", to);
	c.Note("roll %.9g", static_cast<double>(roll));
	Pair p(c);
	if (!c.Theirs([&] { Thiscall<void>(address, &p.Theirs, &from, &to, roll); }) || !c.Ours([&] { ours(&p.Ours, &from, &to, roll); }))
		return;
	p.Compare(c);
}

// Points in leptons; the same point, or one straight above, now and then.
void Look_At_Points(Match::Context & c, Vector3D<float> & from, Vector3D<float> & to)
{
	from = Any_Vector(c);
	to = Any_Vector(c);
	switch (c.Random.Range(0, 9)) {
	case 0: to = from; break;
	case 1: to = Vector3D<float>(from.X, from.Y, to.Z); break;
	case 2: to = Vector3D<float>(from.X, to.Y, from.Z); break;
	case 3: to = Vector3D<float>(to.X, from.Y, from.Z); break;
	default: break;
	}
}

} // namespace

MATCH(0x5AF710, "Matrix3D::LookAt2", 5000)
{
	Vector3D<float> from, to;
	Look_At_Points(c, from, to);
	Look_At(c, 0x5AF710, from, to, Angle(c), Matrix3D_LookAt2);
}

MATCH(0x5AF710, "Matrix3D::LookAt2 of NaN", 1000)
{
	Vector3D<float> from, to;
	Look_At_Points(c, from, to);
	float roll = Angle(c);
	switch (c.Random.Range(0, 2)) {
	case 0: from = Not_Finite_Vector(c); break;
	case 1: to = Not_Finite_Vector(c); break;
	default: roll = Not_Finite(c); break;
	}
	Look_At(c, 0x5AF710, from, to, roll, Matrix3D_LookAt2);
}

MATCH(0x5AF550, "Matrix3D::LookAt1", 5000)
{
	Vector3D<float> from, to;
	Look_At_Points(c, from, to);
	Look_At(c, 0x5AF550, from, to, Angle(c), Matrix3D_LookAt1);
}

MATCH(0x5AF550, "Matrix3D::LookAt1 of NaN", 1000)
{
	Vector3D<float> from, to;
	Look_At_Points(c, from, to);
	float roll = Angle(c);
	switch (c.Random.Range(0, 2)) {
	case 0: from = Not_Finite_Vector(c); break;
	case 1: to = Not_Finite_Vector(c); break;
	default: roll = Not_Finite(c); break;
	}
	Look_At(c, 0x5AF550, from, to, roll, Matrix3D_LookAt1);
}
