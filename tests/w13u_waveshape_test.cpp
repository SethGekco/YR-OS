// WaveClass's layout and travel (wave 13b, upper range): the two shape
// drawers (the ends, the reach of the lasers, the ground length and the
// full length, the corners' rise, the turn and its sign, the points, the
// owner's facing), Update_Wave (the sonic end, the magnetron's frame 19,
// what stops a wave, the drawer and its ends per kind, the head, the tail
// and the end) and FindCells (the traveling walk, the stopped walk by
// side). Expected values by hand from the disassembly: exact for the
// waves along the X axis (no turn); for the turned ones the corners are
// checked against the plain geometry within two leptons (the tables of
// Math::acos, sin and cos and the float matrix make the last lepton
// theirs).
// VERIFIES 0x761640
// VERIFIES 0x762070
// VERIFIES 0x762AF0
// VERIFIES 0x7610F0
#include "w12n_common.h"

#include "library/library.h"
#include "runtime/fixes.h"
#include "runtime/math.h"
#include "runtime/pending.h"
#include "tactical/tacticalclass.h"
#include "wave/waveclass.h"

#include <cmath>
#include <cstring>
#include <string>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;
std::string steps; // x: UnInit (slot 62)
std::vector<CoordStruct> located;

struct TestWave : WaveClass
{
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
	void UnInit() override { steps.push_back('x'); }
	void SetLocation(CoordStruct const & coords) override
	{
		located.push_back(coords);
		ObjectClass::SetLocation(coords);
	}
};

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

bool Same(Point2D const & a, Point2D const & b)
{
	return a.X == b.X && a.Y == b.Y;
}

bool Near(CoordStruct const & a, double x, double y, int z)
{
	return std::fabs(a.X - x) <= 2.0 && std::fabs(a.Y - y) <= 2.0 && a.Z == z;
}

Point2D Client(CoordStruct const & coords)
{
	Point2D point{0, 0};
	TacticalClass::Instance->CoordsToClient(&coords, &point);
	return point;
}

// The screen points are the coordinates' own (CoordsToClient).
bool OnScreen(WaveClass const & wave)
{
	return Same(wave.WaveEndSide1, Client(wave.WaveEndSide1Coord)) && Same(wave.WaveEndSide2, Client(wave.WaveEndSide2Coord))
		&& Same(wave.WaveStartSide1, Client(wave.WaveStartSide1Coord))
		&& Same(wave.WaveStartSide2, Client(wave.WaveStartSide2Coord)) && Same(wave.WaveStartMiddle, Client(wave.LimboCoords))
		&& Same(wave.WaveEndMiddle, Client(wave.Pos0));
}

void TestNonMagnetic()
{
	world->Reset();
	FakeUnit owner;
	owner.SecondaryFacing.SetCurrent(Dir(0x1234));
	TestWave wave;
	wave.Owner = &owner;

	// A sonic wave along +X, 1,000 long (the table root of 1,000,000 is
	// 1,000): the end 50 higher; the corners (along, across) 970 / 30 by
	// 100 either side; the rise of 50 over 1,000 gives 48.5 and 1.5,
	// truncated.
	Check("the root of 1,000,000 is 1,000", FPU::Ftol(Math::sqrt(1000000.0)) == 1000
		&& FPU::Ftol(FPU::Chop_To_Float(Math::sqrt(1000000.0))) == 1000);
	located.clear();
	wave.Type = WaveType::Sonic;
	wave.Draw_NonMagnetic(CoordStruct{1000, 1000, 0}, CoordStruct{2000, 1000, 0});
	Check("sonic: the start, placed there", Same(wave.LimboCoords, CoordStruct{1000, 1000, 0}) && located.size() == 1
		&& Same(located[0], CoordStruct{1000, 1000, 0}) && Same(wave.Location, CoordStruct{1000, 1000, 0}));
	Check("sonic: the end raised", Same(wave.Pos0, CoordStruct{2000, 1000, 50}));
	Check("sonic: the corners", Same(wave.WaveEndSide1Coord, CoordStruct{1970, 900, 48})
		&& Same(wave.WaveEndSide2Coord, CoordStruct{1970, 1100, 48})
		&& Same(wave.WaveStartSide1Coord, CoordStruct{1030, 900, 1})
		&& Same(wave.WaveStartSide2Coord, CoordStruct{1030, 1100, 1}));
	Check("sonic: on the screen", OnScreen(wave));
	Check("sonic: six points", wave.PointData_Counter == 6 && wave.PointData_Pointer == wave.SonicPoints
		&& Same(wave.SonicPoints[0], wave.WaveEndSide1) && Same(wave.SonicPoints[1], wave.WaveEndMiddle)
		&& Same(wave.SonicPoints[2], wave.WaveEndSide2) && Same(wave.SonicPoints[3], wave.WaveStartSide2)
		&& Same(wave.SonicPoints[4], wave.WaveStartMiddle) && Same(wave.SonicPoints[5], wave.WaveStartSide1));
	Check("sonic: the owner's facing", std::memcmp(&wave.Facing, &owner.SecondaryFacing, sizeof(FacingClass)) == 0);

	// A laser reaches 1.05 (the float 1.0499999523...): the end at 2,000 +
	// 49.99995, truncated 2,049; the start at 1,000 - 49.99995, 950. Its
	// corners 27 / 34; no rise, no extra height.
	wave.Type = WaveType::Laser;
	wave.Draw_NonMagnetic(CoordStruct{1000, 1000, 0}, CoordStruct{2000, 1000, 0});
	int const length = FPU::Ftol(Math::sqrt(1099.0 * 1099.0));
	Check("laser: the ends past both", Same(wave.LimboCoords, CoordStruct{950, 1000, 0})
		&& Same(wave.Pos0, CoordStruct{2049, 1000, 0}));
	Check("laser: the corners", Same(wave.WaveEndSide1Coord, CoordStruct{950 + length - 27, 966, 0})
		&& Same(wave.WaveEndSide2Coord, CoordStruct{950 + length - 27, 1034, 0})
		&& Same(wave.WaveStartSide1Coord, CoordStruct{977, 966, 0})
		&& Same(wave.WaveStartSide2Coord, CoordStruct{977, 1034, 0}));

	// The big laser along -Y: dx 0, the arc cosine of 0 (a quarter turn),
	// negative as the start lies further down the map (larger Y): a corner
	// (along, across) turns to (across, -along), so the far corners lie
	// up the map from the start, side 1 (across -44) to -X.
	wave.Type = WaveType::BigLaser;
	wave.Draw_NonMagnetic(CoordStruct{3000, 3000, 0}, CoordStruct{3000, 2000, 0});
	Check("big laser: the ends", Same(wave.LimboCoords, CoordStruct{3000, 3049, 0})
		&& Same(wave.Pos0, CoordStruct{3000, 1950, 0}));
	double const far = FPU::Ftol(Math::sqrt(1099.0 * 1099.0)) - 34.0;
	Check("big laser: turned the right way", Near(wave.WaveEndSide1Coord, 3000 - 44, 3049 - far, 0)
		&& Near(wave.WaveEndSide2Coord, 3000 + 44, 3049 - far, 0) && Near(wave.WaveStartSide1Coord, 3000 - 44, 3049 - 34, 0)
		&& Near(wave.WaveStartSide2Coord, 3000 + 44, 3049 - 34, 0));
	Check("big laser: on the screen", OnScreen(wave));

	if constexpr (Fixes::Enabled) {
		// No owner: the facing stays (the executable reads it unchecked).
		FacingClass const before = wave.Facing;
		wave.Owner = nullptr;
		owner.SecondaryFacing.SetCurrent(Dir(0x4000));
		wave.Draw_NonMagnetic(CoordStruct{1000, 1000, 0}, CoordStruct{2000, 1000, 0});
		Check("no owner: the facing kept (fix)", std::memcmp(&wave.Facing, &before, sizeof(FacingClass)) == 0);
	}
}

void TestMagnetic()
{
	world->Reset();
	FakeUnit owner;
	owner.SecondaryFacing.SetCurrent(Dir(0x2222));
	TestWave wave;
	wave.Owner = &owner;
	wave.Type = WaveType::Magnetron;

	// Along +X with a rise: the end (2000, 1000, 250 + 50). The far
	// corners stand the ground length (1,000) along; the rise is over the
	// full length, the table root of 1,090,000 (1,043.99) truncated: 1,043
	// (300,000 / 1,043 = 287.6). The magnetron's corners are 50 across, on
	// the ends.
	located.clear();
	wave.Draw_Magnetic(CoordStruct{1000, 1000, 0}, CoordStruct{2000, 1000, 250});
	int const length = FPU::Ftol(Math::sqrt(1090000.0));
	Check("magnetron: the full length is 1,043", length == 1043);
	Check("magnetron: the ends", Same(wave.LimboCoords, CoordStruct{1000, 1000, 0}) && Same(wave.Pos0, CoordStruct{2000, 1000, 300})
		&& located.size() == 1 && Same(located[0], CoordStruct{1000, 1000, 0}));
	Check("magnetron: the corners", Same(wave.WaveEndSide1Coord, CoordStruct{2000, 950, 287})
		&& Same(wave.WaveEndSide2Coord, CoordStruct{2000, 1050, 287})
		&& Same(wave.WaveStartSide1Coord, CoordStruct{1000, 950, 0})
		&& Same(wave.WaveStartSide2Coord, CoordStruct{1000, 1050, 0}));
	Check("magnetron: on the screen", OnScreen(wave));
	Check("magnetron: four points", wave.PointData_Counter == 4 && wave.PointData_Pointer == wave.MagPoints
		&& Same(wave.MagPoints[0], wave.WaveEndSide1) && Same(wave.MagPoints[1], wave.WaveEndSide2)
		&& Same(wave.MagPoints[2], wave.WaveStartSide2) && Same(wave.MagPoints[3], wave.WaveStartSide1));
	Check("magnetron: the owner's facing", std::memcmp(&wave.Facing, &owner.SecondaryFacing, sizeof(FacingClass)) == 0);

	// Another kind through this drawer keeps its own table (sonic: 30 /
	// 100) and the 50 extra height.
	wave.Type = WaveType::Sonic;
	wave.Draw_Magnetic(CoordStruct{1000, 1000, 0}, CoordStruct{2000, 1000, 0});
	Check("sonic through it: the corners", Same(wave.WaveEndSide1Coord, CoordStruct{1970, 900, 48})
		&& Same(wave.WaveStartSide2Coord, CoordStruct{1030, 1100, 1}) && Same(wave.Pos0, CoordStruct{2000, 1000, 50}));
}

// LIBRARY Delta6 (Phobos 0.6): the firer over its target. gamemd's turn
// is the arc cosine of 0 / 0 and the sonic's rise is over a length of 0;
// with Delta 6 the shape is not turned and has no rise: the kind's corners
// around the start, at its height.
void TestUpright()
{
	world->Reset();
	FakeUnit owner;
	TestWave wave;
	wave.Owner = &owner;
	wave.Type = WaveType::Sonic;
	CoordStruct const firer{1000, 1000, 300};
	CoordStruct const target{1000, 1000, 0};
	wave.Draw_NonMagnetic(firer, target);
	Check("upright sonic: before Delta 6 the corners are not the table's",
		!Same(wave.WaveEndSide1Coord, CoordStruct{970, 900, 300}));
	Library::Select(Library::Id::Delta6);
	wave.Draw_NonMagnetic(firer, target);
	Check("delta6 upright sonic: the ends", Same(wave.LimboCoords, firer) && Same(wave.Pos0, CoordStruct{1000, 1000, 50}));
	Check("delta6 upright sonic: the corners around the start, at its height",
		Same(wave.WaveEndSide1Coord, CoordStruct{970, 900, 300}) && Same(wave.WaveEndSide2Coord, CoordStruct{970, 1100, 300})
		&& Same(wave.WaveStartSide1Coord, CoordStruct{1030, 900, 300})
		&& Same(wave.WaveStartSide2Coord, CoordStruct{1030, 1100, 300}));
	Check("delta6 upright sonic: on the screen", OnScreen(wave));
	// A magnetron under its target: the rise is over the full length (300),
	// only the turn is 0 / 0.
	wave.Type = WaveType::Magnetron;
	wave.Draw_Magnetic(target, CoordStruct{1000, 1000, 250});
	Check("delta6 upright magnetron: the corners on the start",
		Same(wave.WaveEndSide1Coord, CoordStruct{1000, 950, 0}) && Same(wave.WaveEndSide2Coord, CoordStruct{1000, 1050, 0})
		&& Same(wave.WaveStartSide1Coord, CoordStruct{1000, 950, 0})
		&& Same(wave.WaveStartSide2Coord, CoordStruct{1000, 1050, 0}));
	// Not over it: as before.
	wave.Type = WaveType::Sonic;
	wave.Draw_NonMagnetic(CoordStruct{1000, 1000, 0}, CoordStruct{2000, 1000, 0});
	Check("delta6 sonic along +X: gamemd's corners", Same(wave.WaveEndSide1Coord, CoordStruct{1970, 900, 48})
		&& Same(wave.WaveStartSide2Coord, CoordStruct{1030, 1100, 1}));
	Library::Clear();
}

// What a wave with a target is made of in the update tests.
struct Shooter : FakeUnit
{
	CoordStruct * GetFLH(CoordStruct * result, int weapon, CoordStruct base) const override
	{
		++FLHAsked;
		LastWeapon = weapon;
		LastBase = base;
		*result = Flh;
		return result;
	}
	CoordStruct Flh{0, 0, 0};
	mutable int FLHAsked = 0;
	mutable int LastWeapon = -1;
	mutable CoordStruct LastBase{-1, -1, -1};
};

void Reset(TestWave & wave)
{
	wave.IsTraveling = true;
	wave.ShouldEnd = false;
	wave.MatrixScale1 = 0.0;
	wave.MatrixScale2 = 0.0;
	wave.WaveEC = 100;
	wave.WaveCount = 0;
	wave.FacingIndex = 0;
	wave.Cells.Clear();
	steps.clear();
}

void TestUpdate()
{
	world->Reset();
	Shooter owner;
	Place(owner, Centre(2, 2));
	owner.Flh = CoordStruct{600, 600, 100};
	FakeUnit vehicle;
	Place(vehicle, Centre(6, 2));
	owner.Target = &vehicle;
	TestWave wave;
	wave.Owner = &owner;
	wave.Target = &vehicle;
	CoordStruct centre{0, 0, 0};
	vehicle.GetCoords(&centre);

	// A sonic wave on its way: drawn from the FLH to the target's centre
	// (weapon 0, no offset), the head 0.05 on, the three leading points
	// there, the cells walked.
	Reset(wave);
	wave.Type = WaveType::Sonic;
	wave.Update_Wave();
	Check("sonic: still going", wave.IsTraveling && !wave.ShouldEnd && steps.empty());
	Check("sonic: from the FLH", owner.FLHAsked == 1 && owner.LastWeapon == 0 && Same(owner.LastBase, CoordStruct{0, 0, 0})
		&& Same(wave.LimboCoords, owner.Flh) && Same(wave.Pos0, CoordStruct{centre.X, centre.Y, centre.Z + 50}));
	Check("sonic: the head a step on", wave.MatrixScale1 == 0.05000000074505806 && wave.MatrixScale2 == 0.0);
	{
		// 0.05 of the way: to * 0.05 + from * 0.95 (both chopped).
		double const s = 0.05000000074505806;
		auto along = [s](Point2D const & from, Point2D const & to) {
			return Point2D{FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(to.X, s), FPU::Chop_Multiply(from.X, 1.0 - s))),
				FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(to.Y, s), FPU::Chop_Multiply(from.Y, 1.0 - s)))};
		};
		Check("sonic: the leading points", Same(wave.SonicPoints[0], along(wave.WaveStartSide1, wave.WaveEndSide1))
			&& Same(wave.SonicPoints[1], along(wave.WaveStartMiddle, wave.WaveEndMiddle))
			&& Same(wave.SonicPoints[2], along(wave.WaveStartSide2, wave.WaveEndSide2))
			&& Same(wave.SonicPoints[3], wave.WaveStartSide2));
	}
	// The FLH (600, 600) toward (1664, 640): one step (0.05 of the way)
	// up to the head and half a step, (653, 602), still the FLH's cell
	// (2, 2): nothing joins.
	Check("sonic: no cell yet", wave.Cells.Count == 0);

	// Out of range: six diagonals (6 * 362.04 = 2,172.2) from the owner's
	// Location to the centre, the table root truncated: 2,174 away reads
	// 2,173 (lost); 2,173 away reads 2,172 (still going).
	Reset(wave);
	owner.Location = CoordStruct{centre.X - 2174, centre.Y, centre.Z};
	wave.Update_Wave();
	Check("2,174 away: stopped", !wave.IsTraveling && wave.ShouldEnd);
	Reset(wave);
	owner.Location = CoordStruct{centre.X - 2173, centre.Y, centre.Z};
	wave.Update_Wave();
	Check("2,173 away: going", wave.IsTraveling && !wave.ShouldEnd);
	Place(owner, Centre(2, 2));

	// The owner aiming elsewhere, no owner, no target: stopped. Stopped
	// with no lead, the tail reaches the head at once: gone, no cells.
	Reset(wave);
	owner.Target = nullptr;
	int const asked = owner.FLHAsked;
	wave.Cells.AddItem(&world->At(9, 9));
	wave.Update_Wave();
	Check("aiming elsewhere: stopped and gone", !wave.IsTraveling && wave.ShouldEnd && steps == "x"
		&& wave.MatrixScale2 == 0.05000000074505806 && owner.FLHAsked == asked && wave.Cells.Count == 1);
	owner.Target = &vehicle;
	Reset(wave);
	wave.Owner = nullptr;
	wave.Update_Wave();
	Check("no owner: stopped", !wave.IsTraveling && steps == "x");
	wave.Owner = &owner;
	Reset(wave);
	wave.Target = nullptr;
	wave.Update_Wave();
	Check("no target: stopped", !wave.IsTraveling && steps == "x");
	wave.Target = &vehicle;

	// A sonic wave's head 0.1 or less ahead of its tail goes on; more ends
	// it. Ending, the tail moves a step when it is no more than half a
	// step beyond the head, and the trailing points follow it.
	Reset(wave);
	wave.MatrixScale1 = 0.5;
	wave.MatrixScale2 = 0.3;
	wave.Update_Wave();
	Check("sonic, 0.2 behind: ends", wave.ShouldEnd && wave.IsTraveling && steps.empty()
		&& wave.MatrixScale1 == FPU::Chop_Add(0.05000000074505806, 0.5)
		&& wave.MatrixScale2 == FPU::Chop_Add(0.05000000074505806, 0.3));
	Reset(wave);
	wave.MatrixScale1 = 0.3125;
	wave.MatrixScale2 = 0.25;
	wave.Update_Wave();
	Check("sonic, 0.0625 behind: goes on", !wave.ShouldEnd && wave.MatrixScale2 == 0.25);
	Reset(wave);
	wave.Type = WaveType::Laser;
	wave.MatrixScale1 = 0.9;
	wave.MatrixScale2 = 0.0;
	wave.Update_Wave();
	Check("a laser far behind: goes on", !wave.ShouldEnd);

	// The head: above 0.98 it is 1; at 1 it stays.
	Reset(wave);
	wave.MatrixScale1 = 0.94;
	wave.Update_Wave();
	Check("head: 0.99 is 1", wave.MatrixScale1 == 1.0);
	wave.Update_Wave();
	Check("head: 1 stays", wave.MatrixScale1 == 1.0);

	// The tail: stopped with the head at 1 and the tail at 0.6: 0.65 and
	// the three trailing points; the tail half a step or more past the
	// head waits; a tail reaching the head ends the wave.
	Reset(wave);
	owner.Target = nullptr;
	wave.Type = WaveType::Sonic;
	wave.MatrixScale1 = 1.0;
	wave.MatrixScale2 = 0.6;
	for (Point2D & point : wave.SonicPoints) {
		point = Point2D{-7, -7};
	}
	wave.Update_Wave();
	{
		double const s = FPU::Chop_Add(0.05000000074505806, 0.6);
		auto along = [s](Point2D const & from, Point2D const & to) {
			double const rest = FPU::Chop_Subtract(1.0, s);
			return Point2D{FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(to.X, s), FPU::Chop_Multiply(from.X, rest))),
				FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(to.Y, s), FPU::Chop_Multiply(from.Y, rest)))};
		};
		Check("tail: a step on", wave.MatrixScale2 == s && steps.empty());
		Check("tail: the trailing points", Same(wave.SonicPoints[3], along(wave.WaveStartSide2, wave.WaveEndSide2))
			&& Same(wave.SonicPoints[4], along(wave.WaveStartMiddle, wave.WaveEndMiddle))
			&& Same(wave.SonicPoints[5], along(wave.WaveStartSide1, wave.WaveEndSide1))
			&& Same(wave.SonicPoints[0], Point2D{-7, -7}));
	}
	wave.MatrixScale1 = 0.5;
	wave.MatrixScale2 = 0.53;
	wave.Update_Wave();
	Check("tail: more than half a step past waits", wave.MatrixScale2 == 0.53 && steps.empty());
	wave.MatrixScale2 = 0.45;
	wave.Update_Wave();
	Check("tail: at the head, gone", steps == "x");
	owner.Target = &vehicle;

	// The magnetron: frame 19 goes back to 64 and counts a round; it is
	// never out of range. On a vehicle it runs from the vehicle to the
	// FLH; its head moves its two leading points.
	Reset(wave);
	wave.Type = WaveType::Magnetron;
	wave.WaveEC = 19;
	owner.Location = CoordStruct{centre.X - 5000, centre.Y, 0};
	wave.Update_Wave();
	Check("magnetron: frame 19", wave.WaveEC == 64 && wave.WaveCount == 1 && wave.IsTraveling);
	Check("magnetron on a vehicle: from it", Same(wave.LimboCoords, centre)
		&& Same(wave.Pos0, CoordStruct{owner.Flh.X, owner.Flh.Y, owner.Flh.Z + 50}) && wave.PointData_Pointer == wave.MagPoints
		&& wave.MatrixScale1 == 0.05000000074505806);
	Place(owner, Centre(2, 2));
	FakeObject tree(AbstractType::Terrain);
	Place(tree, Centre(6, 3));
	CoordStruct treeCentre{0, 0, 0};
	tree.GetCoords(&treeCentre);
	owner.Target = &tree;
	wave.Target = &tree;
	Reset(wave);
	wave.Type = WaveType::Magnetron;
	wave.Update_Wave();
	Check("magnetron on anything else: from the FLH", Same(wave.LimboCoords, owner.Flh)
		&& Same(wave.Pos0, CoordStruct{treeCentre.X, treeCentre.Y, treeCentre.Z + 50}));
	// Ending, its two trailing points follow the tail.
	Reset(wave);
	wave.Type = WaveType::Magnetron;
	owner.Target = nullptr;
	wave.MatrixScale1 = 1.0;
	wave.MatrixScale2 = 0.2;
	wave.Update_Wave();
	{
		double const s = FPU::Chop_Add(0.05000000074505806, 0.2);
		double const rest = FPU::Chop_Subtract(1.0, s);
		auto along = [s, rest](Point2D const & from, Point2D const & to) {
			return Point2D{FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(to.X, s), FPU::Chop_Multiply(from.X, rest))),
				FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(to.Y, s), FPU::Chop_Multiply(from.Y, rest)))};
		};
		Check("magnetron: the trailing points", Same(wave.MagPoints[2], along(wave.WaveStartSide2, wave.WaveEndSide2))
			&& Same(wave.MagPoints[3], along(wave.WaveStartSide1, wave.WaveEndSide1)));
	}
	wave.Cells.Clear();
}

void TestFindCells()
{
	world->Reset();
	TestWave wave;
	Reset(wave);

	// Traveling: from (640, 640) to (1640, 640) up to the head at 1 (and
	// half a step): 640 + 1,000 s enters cells 3 (s 0.15), 4, 5 and 6; the
	// first cell (2) is not added.
	wave.LimboCoords = CoordStruct{640, 640, 0};
	wave.Pos0 = CoordStruct{1640, 640, 0};
	wave.MatrixScale1 = 1.0;
	wave.Cells.AddItem(&world->At(9, 9));
	wave.FindCells();
	Check("traveling: cells 3 to 6", wave.Cells.Count == 4 && wave.Cells.Items[0] == &world->At(3, 2)
		&& wave.Cells.Items[1] == &world->At(4, 2) && wave.Cells.Items[2] == &world->At(5, 2)
		&& wave.Cells.Items[3] == &world->At(6, 2));
	// Up to 0.3 (and half a step): 0.05 ... 0.3: 670 ... 940: cell 3 only.
	wave.MatrixScale1 = 0.3;
	wave.FindCells();
	Check("traveling, head 0.3: cell 3", wave.Cells.Count == 1 && wave.Cells.Items[0] == &world->At(3, 2));
	// Down the map: (760, 690) ... (760, 840) enters (2, 3).
	wave.LimboCoords = CoordStruct{760, 640, 0};
	wave.Pos0 = CoordStruct{760, 1640, 0};
	wave.MatrixScale1 = 0.2;
	wave.FindCells();
	Check("traveling down: cells (2, 3)", wave.Cells.Count == 1 && wave.Cells.Items[0] == &world->At(2, 3));

	// Stopped, FacingIndex 2: from the tail (0.5) to the head (1): side 1
	// from (1000, 512) to (2000, 512) and the middle from (1000, 1024) to
	// (2000, 1024); each starts from its end's cell (7, 2) and (7, 4) and
	// adds the cells it enters, side 1 first on each step.
	wave.IsTraveling = false;
	wave.FacingIndex = 2;
	wave.MatrixScale1 = 1.0;
	wave.MatrixScale2 = 0.5;
	wave.WaveStartSide1Coord = CoordStruct{1000, 512, 0};
	wave.WaveEndSide1Coord = CoordStruct{2000, 512, 0};
	wave.WaveStartSide2Coord = CoordStruct{1000, 1536, 0};
	wave.WaveEndSide2Coord = CoordStruct{2000, 1536, 0};
	wave.LimboCoords = CoordStruct{1000, 1024, 0};
	wave.Pos0 = CoordStruct{2000, 1024, 0};
	wave.FindCells();
	// s 0.5: 1500 (cell 5) on both; 0.55: 1550 (6); 0.8: 1800 (7, the
	// ends' own cell, added again as it differs from the last met, 6).
	Check("stopped, side 1: entries in order", wave.Cells.Count == 6 && wave.Cells.Items[0] == &world->At(5, 2)
		&& wave.Cells.Items[1] == &world->At(5, 4) && wave.Cells.Items[2] == &world->At(6, 2)
		&& wave.Cells.Items[3] == &world->At(6, 4) && wave.Cells.Items[4] == &world->At(7, 2)
		&& wave.Cells.Items[5] == &world->At(7, 4));

	// Side 1 on the middle line: its cells join first; the middle's
	// entries are the same cells and are not added again (AddCell).
	CoordStruct const side1Start = wave.WaveStartSide1Coord;
	CoordStruct const side1End = wave.WaveEndSide1Coord;
	wave.WaveStartSide1Coord = wave.LimboCoords;
	wave.WaveEndSide1Coord = wave.Pos0;
	wave.FindCells();
	Check("stopped, side 1 on the middle: no repeats", wave.Cells.Count == 3 && wave.Cells.Items[0] == &world->At(5, 4)
		&& wave.Cells.Items[1] == &world->At(6, 4) && wave.Cells.Items[2] == &world->At(7, 4));
	wave.WaveStartSide1Coord = side1Start;
	wave.WaveEndSide1Coord = side1End;

	// FacingIndex 4: side 2 instead, through operator!= too.
	wave.FacingIndex = 4;
	wave.FindCells();
	Check("stopped, side 2: entries in order", wave.Cells.Count == 6 && wave.Cells.Items[0] == &world->At(5, 4)
		&& wave.Cells.Items[1] == &world->At(5, 6) && wave.Cells.Items[2] == &world->At(6, 4)
		&& wave.Cells.Items[3] == &world->At(6, 6) && wave.Cells.Items[4] == &world->At(7, 4)
		&& wave.Cells.Items[5] == &world->At(7, 6));

	// A tail beyond the head and half a step: nothing walked.
	wave.MatrixScale2 = 1.03;
	wave.FindCells();
	Check("tail past the head: no cells", wave.Cells.Count == 0);
}

} // namespace

int main()
{
	world = new World;
	TestNonMagnetic();
	TestMagnetic();
	TestUpright();
	TestUpdate();
	TestFindCells();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
