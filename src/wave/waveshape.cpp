#include "wave/waveclass.h"

#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "library/delta6.h"
#include "library/library.h"
#include "runtime/cellcoords.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"

namespace {

// A corner of a wave's shape before it is turned: X along the wave (from
// its start), Y across it, Z 0.
struct Corner
{
	float X;
	float Y;
	float Z;
};

// The corners per kind (Sonic, BigLaser, Laser, Magnetron). In the
// original each drawer has a function-local static table, filled on its
// first call under bit 1 of a guard byte with its destructor registered
// through atexit (0x7C978A); constant here.
// Draw_NonMagnetic's: 0xB45DA8 (guard 0xB45DA0, destructor 0x762060).
// gamemd 0x762060 WaveClass::Draw_NonMagnetic NonMagneticCorners exit routine (?)
constexpr Corner NonMagneticCorners[4][4] = {
	{{-30.0f, -100.0f, 0.0f}, {-30.0f, 100.0f, 0.0f}, {30.0f, -100.0f, 0.0f}, {30.0f, 100.0f, 0.0f}},
	{{-34.0f, -44.0f, 0.0f}, {-34.0f, 44.0f, 0.0f}, {34.0f, -44.0f, 0.0f}, {34.0f, 44.0f, 0.0f}},
	{{-27.0f, -34.0f, 0.0f}, {-27.0f, 34.0f, 0.0f}, {27.0f, -34.0f, 0.0f}, {27.0f, 34.0f, 0.0f}},
	{{-30.0f, -50.0f, 0.0f}, {-30.0f, 50.0f, 0.0f}, {30.0f, -50.0f, 0.0f}, {30.0f, 50.0f, 0.0f}},
};
// Draw_Magnetic's: 0xB45CA0 (guard 0xB45D88, destructor 0x762AE0). The
// same but for the magnetron, whose corners are all on the ends (X 0).
// gamemd 0x762AE0 WaveClass::Draw_Magnetic MagneticCorners exit routine (?)
constexpr Corner MagneticCorners[4][4] = {
	{{-30.0f, -100.0f, 0.0f}, {-30.0f, 100.0f, 0.0f}, {30.0f, -100.0f, 0.0f}, {30.0f, 100.0f, 0.0f}},
	{{-34.0f, -44.0f, 0.0f}, {-34.0f, 44.0f, 0.0f}, {34.0f, -44.0f, 0.0f}, {34.0f, 44.0f, 0.0f}},
	{{-27.0f, -34.0f, 0.0f}, {-27.0f, 34.0f, 0.0f}, {27.0f, -34.0f, 0.0f}, {27.0f, 34.0f, 0.0f}},
	{{0.0f, -50.0f, 0.0f}, {0.0f, 50.0f, 0.0f}, {0.0f, -50.0f, 0.0f}, {0.0f, 50.0f, 0.0f}},
};

// How far each kind reaches along the line from `from` to `to` (0x7F6BB4,
// floats): the lasers 5% past both ends.
constexpr float Reach[4] = {1.0f, 1.05f, 1.05f, 1.0f};

// The ends of the wave, the same in both drawers (LerpCoords inlined, its
// products and sum in the same order): `end` is Reach of the way from
// `from` to `to`, raised 50 for a sonic or magnetron wave (two separate
// tests in the original); `start` is Reach of the way back from `to` to
// `from`. The kind indexes the table unchecked (0 to 3).
void FindEnds(WaveType type, CoordStruct const & from, CoordStruct const & to, CoordStruct * end,
	CoordStruct * start)
{
	float const reach = Reach[static_cast<int>(type)];
	LerpCoords(end, &from, &to, reach); // to * reach + from * (1 - reach)
	if (type == WaveType::Sonic) {
		end->Z += 50;
	}
	if (type == WaveType::Magnetron) {
		end->Z += 50;
	}
	LerpCoords(start, &to, &from, reach); // from * reach + to * (1 - reach)
}

// The square of a distance on the x87: each difference loaded as an
// integer (one of them through a float stored first), the products and
// sums chopped. Exact for any distance on a map.
double Square(double value)
{
	return FPU::Chop_Multiply(value, value);
}

// The corners of the shape, made from `table` and turned to lie along the
// wave: the far corners (0, 1) are `length` further along; each corner's
// height is its distance along times the rise from `start` to `end` over
// `run`, plus the height of `start` (stored as floats). The angle on the
// ground is the arc cosine of dx over the distance from `start` to `end`
// (dx clamped to plus or minus the distance), negative when `start` lies
// further down the map (larger Y) than `end`; the corners are turned by it
// about Z (an identity matrix turned by RotateZ, the angle stored as a
// float) and moved to `start`. Each coordinate is truncated (_ftol); the
// heights are the turned corners' own.
void PlaceCorners(Corner const (&table)[4], int length, int run, CoordStruct const & end, CoordStruct const & start,
	CoordStruct (&corners)[4])
{
	Vector3D<float> shape[4];
	for (int i = 0; i < 4; ++i) {
		shape[i].X = table[i].X;
		shape[i].Y = table[i].Y;
		shape[i].Z = table[i].Z;
	}
	shape[0].X = FPU::Chop_To_Float(static_cast<double>(length) + table[0].X); // fadds
	shape[1].X = FPU::Chop_To_Float(static_cast<double>(length) + table[1].X);

	double const rise = static_cast<double>(end.Z - start.Z);
	for (int i = 0; i < 4; ++i) {
		double const along = FPU::Chop_Divide(FPU::Chop_Multiply(shape[i].X, rise), static_cast<double>(run));
		shape[i].Z = FPU::Chop_To_Float(FPU::Chop_Add(along, static_cast<double>(start.Z)));
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 (Phobos 0.6): no length, no rise (not 0 / 0).
		if (Library::Delta6::Flat_Run(run)) {
			for (Vector3D<float> & corner : shape) {
				corner.Z = FPU::Chop_To_Float(static_cast<double>(start.Z));
			}
		}
	}

	// fcom against the distance: the first test takes the distance when it
	// is below dx or the comparison is unordered; the second takes minus
	// the distance only when minus dx is above it.
	int const dx = end.X - start.X;
	int const dy = end.Y - start.Y;
	double const across = FPU::Chop_To_Float(static_cast<double>(dx)); // fsts, reloaded
	double const distance = Math::sqrt(FPU::Chop_Add(Square(dy), Square(across)));
	double x = static_cast<double>(dx);
	if (!(distance >= x)) {
		x = distance;
	}
	if (-x > distance) {
		x = -distance;
	}
	double angle = Math::acos(FPU::Chop_Divide(x, distance));
	if (start.Y > end.Y) {
		angle = -angle;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 (Phobos 0.6): over its target, not turned (the arc
		// cosine of 0 / 0 is no angle).
		if (Library::Delta6::Upright_Wave(distance)) {
			angle = 0.0;
		}
	}

	Matrix3D turn;
	Matrix3D_MakeIdentity(&turn);
	Matrix3D_RotateZ(&turn, FPU::Chop_To_Float(angle));
	for (Vector3D<float> & corner : shape) {
		Vector3D<float> turned;
		Matrix3D_MatrixApply(&turned, &turn, &corner);
		corner = turned;
	}

	// The first corner adds the start's Y as loaded; the others reload it
	// from the float stored then (the same below 2^24).
	double const startX = static_cast<double>(start.X);
	double const startY = FPU::Chop_To_Float(static_cast<double>(start.Y));
	for (int i = 0; i < 4; ++i) {
		corners[i].X = FPU::Ftol(FPU::Chop_Add(startX, shape[i].X));
		corners[i].Y = FPU::Ftol(FPU::Chop_Add(i == 0 ? static_cast<double>(start.Y) : startY, shape[i].Y));
		corners[i].Z = FPU::Ftol(shape[i].Z);
	}
}

// The shape's points on the screen (TacticalClass::CoordsToClient, its
// answer not read): the far corners WaveEndSide1 and WaveEndSide2, the near
// ones WaveStartSide1 and WaveStartSide2, from their coordinates.
void PlaceSides(WaveClass & wave, CoordStruct const (&corners)[4])
{
	wave.WaveEndSide1Coord = corners[0];   // +0xFC
	wave.WaveEndSide2Coord = corners[1];   // +0x108
	wave.WaveStartSide1Coord = corners[2]; // +0x114
	wave.WaveStartSide2Coord = corners[3]; // +0x120
	TacticalClass * const tactical = TacticalClass::Instance; // 0x887324
	tactical->CoordsToClient(&wave.WaveEndSide1Coord, &wave.WaveEndSide1);     // +0xDC
	tactical->CoordsToClient(&wave.WaveEndSide2Coord, &wave.WaveEndSide2);     // +0xE4
	tactical->CoordsToClient(&wave.WaveStartSide1Coord, &wave.WaveStartSide1); // +0xEC
	tactical->CoordsToClient(&wave.WaveStartSide2Coord, &wave.WaveStartSide2); // +0xF4
}

// Both drawers end by copying the owner's SecondaryFacing (+0x3A0, six
// dwords) into Facing.
// FIX WaveNoOwnerFacing: the executable reads Owner unchecked, so a wave
// without one reads through null (a fault); this keeps its facing.
void TakeOwnerFacing(WaveClass & wave)
{
	if (!Fixes::Enabled || wave.Owner != nullptr) { // +0x1D4
		wave.Facing = wave.Owner->SecondaryFacing; // +0x1D8
	}
}

} // namespace

// gamemd 0x761640 WaveClass::Draw_NonMagnetic(CoordStruct const &, CoordStruct const &)
void WaveClass::Draw_NonMagnetic(CoordStruct const & from, CoordStruct const & to)
{
	CoordStruct end;
	CoordStruct start;
	FindEnds(Type, from, to, &end, &start); // +0xB0
	int const dx = start.X - end.X;
	int const dy = start.Y - end.Y;
	int const length = FPU::Ftol(Math::sqrt(FPU::Chop_Add(Square(dy), Square(dx)))); // 0x4CAC40, _ftol

	LimboCoords = start;       // +0xB4
	SetLocation(LimboCoords);  // slot 109
	Pos0 = end;                // +0xC0
	PointData_Counter = 6;     // +0x148
	PointData_Pointer = SonicPoints; // +0x14C, +0x150
	TacticalClass::Instance->CoordsToClient(&start, &WaveStartMiddle); // 0x6D2140; +0xCC
	TacticalClass::Instance->CoordsToClient(&end, &WaveEndMiddle);     // +0xD4
	PointData_Pointer[1] = WaveEndMiddle;
	PointData_Pointer[4] = WaveStartMiddle;

	// The ground length serves both for the far corners and the rise.
	CoordStruct corners[4];
	PlaceCorners(NonMagneticCorners[static_cast<int>(Type)], length, length, end, start, corners);
	PlaceSides(*this, corners);
	PointData_Pointer[0] = WaveEndSide1;
	PointData_Pointer[2] = WaveEndSide2;
	PointData_Pointer[3] = WaveStartSide2;
	PointData_Pointer[5] = WaveStartSide1;
	TakeOwnerFacing(*this);
}

// gamemd 0x762070 WaveClass::Draw_Magnetic(CoordStruct const &, CoordStruct const &)
void WaveClass::Draw_Magnetic(CoordStruct const & from, CoordStruct const & to)
{
	CoordStruct end;
	CoordStruct start;
	FindEnds(Type, from, to, &end, &start); // +0xB0
	int const dx = start.X - end.X;
	int const dy = start.Y - end.Y;
	int const dz = start.Z - end.Z;
	// The ground length is stored as a float at once and truncated later;
	// the full length (the height counted) is truncated at once.
	float const ground = FPU::Chop_To_Float(Math::sqrt(FPU::Chop_Add(Square(dy), Square(dx)))); // 0x4CAC40
	double const across = FPU::Chop_To_Float(static_cast<double>(dy)); // fstps, reloaded
	int const length = FPU::Ftol(Math::sqrt(FPU::Chop_Add(FPU::Chop_Add(Square(across), Square(dz)), Square(dx))));

	LimboCoords = start;       // +0xB4
	SetLocation(LimboCoords);  // slot 109
	Pos0 = end;                // +0xC0
	PointData_Counter = 4;     // +0x148
	PointData_Pointer = MagPoints; // +0x14C, +0x180
	TacticalClass::Instance->CoordsToClient(&start, &WaveStartMiddle); // 0x6D2140; +0xCC
	TacticalClass::Instance->CoordsToClient(&end, &WaveEndMiddle);     // +0xD4

	// The ground length for the far corners, the full length for the rise.
	CoordStruct corners[4];
	PlaceCorners(MagneticCorners[static_cast<int>(Type)], FPU::Ftol(ground), length, end, start, corners);
	PlaceSides(*this, corners);
	PointData_Pointer[0] = WaveEndSide1;
	PointData_Pointer[1] = WaveEndSide2;
	PointData_Pointer[2] = WaveStartSide2;
	PointData_Pointer[3] = WaveStartSide1;
	TakeOwnerFacing(*this);
}

