// UnitClass::UpdateTube (wave 16b, upper range): a vehicle through a
// tunnel tube on the wave 10a ground (16 x 16 flat clear cells). Expected
// values by hand from the disassembly of 0x7359F0. The moves run east,
// whose direction (0x3FFF) gives the angle 0, sin 0 and cos 1.0 exactly
// (as in w12n_tunnel_test), so every coordinate is integer arithmetic:
// the lengths are the square roots truncated, the climb share
// way / 256 * climb truncated. The diagonal step's length (256 * sqrt(2))
// is checked through the height only.
// VERIFIES 0x7359F0
#include "w12n_common.h"

#include "cell/cellclass.h"
#include "runtime/fixes.h"
#include "tube/tubeclass.h"
#include "types/technotypeclass.h"

#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

// The vehicle under test: where it is put, its marks, scatters, position
// updates and speed settings are recorded, none of them reaching further.
struct Mole : FakeUnit
{
	void SetLocation(CoordStruct const & coords) override
	{
		Placed.push_back(coords);
		Location = coords;
	}
	bool Mark(MarkType mark) override
	{
		MarksSeen.push_back(mark);
		return true;
	}
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		ScatterArgs = coords.X == 0 && coords.Y == 0 && coords.Z == 0 && ignoreMission && ignoreDestination;
	}
	void UpdatePosition(int how) override { Positions.push_back(how); }
	void SetSpeedPercentage(double percentage) override { Speeds.push_back(percentage); }

	std::vector<CoordStruct> Placed;
	std::vector<MarkType> MarksSeen;
	int Scatters = 0;
	bool ScatterArgs = false;
	std::vector<int> Positions;
	std::vector<double> Speeds;
};

// Something standing in the way: counts its scatters.
template <typename Base>
struct Bystander : Base
{
	using Base::Base;
	void Scatter(CoordStruct const &, bool, bool) override { ++Scatters; }
	int Scatters = 0;
};

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

} // namespace

int main()
{
	world = new World; // never freed, as the other tests on this world
	int const savedLevel = Unsorted::LevelHeight;
	Unsorted::LevelHeight = 104;

	// A tube from (5, 5) to (8, 5): three steps east, the exit three
	// levels up (312), a climb of 104 a step.
	CellStruct const mouth{5, 5};
	TubeClass * const tube = new TubeClass(&mouth, 2);
	int const index = world->At(5, 5).TubeIndex;
	tube->ExitCell = CellStruct{8, 5};
	tube->Faces[0] = tube->Faces[1] = tube->Faces[2] = 2;
	tube->FaceCount = 3;
	world->At(8, 5).Level = 3;

	UnitTypeClass type;
	type.Speed = 100; // 150 a frame
	Mole mole;
	mole.Type = &type;
	auto enter = [&]() {
		Place(mole, Centre(5, 5));
		mole.TubeIndex = static_cast<signed char>(index);
		mole.TubeFaceIndex = 0;
		mole.CurrentTunnelCoords = Centre(6, 5, 104); // as the drive locomotor leaves it
		mole.Placed.clear();
		mole.MarksSeen.clear();
		mole.Scatters = 0;
		mole.Positions.clear();
		mole.Speeds.clear();
		mole.Destination = nullptr;
		mole.unknown_bool_68B = false;
	};

	// Frame 1: 276 from the point (256 across, 104 down): 150 east, 60 up.
	enter();
	mole.UpdateTube();
	Check("frame 1: one move, 150 east and 60 up", mole.Placed.size() == 1 && Same(mole.Placed[0], CoordStruct{1558, 1408, 60}));
	Check("frame 1: still on the first step", mole.TubeFaceIndex == 0 && Same(mole.CurrentTunnelCoords, Centre(6, 5, 104)));
	// Frame 2: 114 away: put on the point, the point a cell on (and 104
	// up), then the 36 left: 36 / 256 * 104 = 14.625 up.
	mole.UpdateTube();
	Check("frame 2: on the point, then on", mole.Placed.size() == 3 && Same(mole.Placed[1], Centre(6, 5, 104))
		&& Same(mole.Placed[2], CoordStruct{1700, 1408, 118}));
	Check("frame 2: the second step, the point a cell on", mole.TubeFaceIndex == 1
		&& Same(mole.CurrentTunnelCoords, Centre(7, 5, 208)));
	// Frames 3 to 5.
	mole.UpdateTube();
	Check("frame 3: 237 away, 150 on", mole.Placed.size() == 4 && Same(mole.Placed[3], CoordStruct{1850, 1408, 178}));
	mole.UpdateTube();
	Check("frame 4: 76 away, the third step, 74 on", mole.Placed.size() == 6 && Same(mole.Placed[4], Centre(7, 5, 208))
		&& Same(mole.Placed[5], CoordStruct{1994, 1408, 238}) && mole.TubeFaceIndex == 2
		&& Same(mole.CurrentTunnelCoords, Centre(8, 5, 312)));
	mole.UpdateTube();
	Check("frame 5: 196 away, 150 on", mole.Placed.size() == 7 && Same(mole.Placed[6], CoordStruct{2144, 1408, 298}));
	Check("frames 1-5: nothing else", mole.MarksSeen.empty() && mole.Scatters == 0 && mole.Positions.empty() && mole.Speeds.empty());

	// Frame 6: 34 away, the last step: put on the point, nobody in the
	// exit cell: out at its centre at the point's height.
	mole.Destination = &world->At(8, 5);
	mole.UpdateTube();
	Check("out: on the point, then the exit's centre", mole.Placed.size() == 9 && Same(mole.Placed[7], Centre(8, 5, 312))
		&& Same(mole.Placed[8], Centre(8, 5, 312)));
	Check("out: out of the tube, marked down", mole.TubeIndex == -1 && mole.TubeFaceIndex == 3 && mole.MarksSeen.size() == 1
		&& mole.MarksSeen[0] == MarkType::Down);
	Check("out: its destination was the cell: scatters", mole.Scatters == 1 && mole.ScatterArgs);
	Check("out: 68B, come into the cell, full speed", mole.unknown_bool_68B && mole.Positions.size() == 1
		&& mole.Positions[0] == 2 && mole.Speeds.size() == 1 && mole.Speeds[0] == 1.0);

	// Out where another tube starts (exit face 6, west): it faces east,
	// 0x4000; the facing's upper word is the exit cell's Y.
	CellStruct const outlet{8, 5};
	TubeClass * const back = new TubeClass(&outlet, 6);
	enter();
	mole.TubeFaceIndex = 2;
	mole.Location = CoordStruct{2144, 1408, 298};
	mole.CurrentTunnelCoords = Centre(8, 5, 312);
	mole.PrimaryFacing.DesiredFacing = Dir(0);
	mole.UpdateTube();
	Check("out at a tube: facing away from it", mole.TubeIndex == -1 && mole.PrimaryFacing.DesiredFacing.Raw == 0x4000
		&& mole.PrimaryFacing.DesiredFacing.Padding == 5);
	Check("out at a tube: no destination there, no scatter", mole.Scatters == 0);
	delete back;
	world->At(8, 5).TubeIndex = -1;

	// Somebody in the exit cell: the unit waits at speed 0; every foot
	// there whose locomotor is not moving scatters, anything else is not
	// asked. A foot without a locomotor is a COM error in the executable
	// (FIX UnitTubeNoLocomotor, which scatters it): it stands there only
	// under Fixes.
	Bystander<FakeUnit> idle;
	Motor idleMotor;
	idle.Locomotor = &idleMotor;
	Bystander<FakeUnit> busy;
	Motor busyMotor;
	busyMotor.Moving = true;
	busy.Locomotor = &busyMotor;
	Bystander<FakeUnit> bare;
	bare.Locomotor = nullptr;
	Bystander<FakeObject> rock(AbstractType::Terrain);
	idle.NextObject = &busy;
	if constexpr (Fixes::Enabled) {
		busy.NextObject = &bare;
	} else {
		busy.NextObject = &rock;
	}
	bare.NextObject = &rock;
	rock.NextObject = nullptr;
	world->At(8, 5).FirstObject = &idle;
	enter();
	mole.TubeFaceIndex = 3;
	mole.Location = Centre(8, 5, 312);
	mole.CurrentTunnelCoords = Centre(8, 5, 312);
	mole.UpdateTube();
	Check("blocked: still in the tube, not moved", mole.TubeIndex == index && mole.Placed.empty() && mole.MarksSeen.empty());
	Check("blocked: speed 0", mole.Speeds.size() == 1 && mole.Speeds[0] == 0.0 && mole.Positions.empty());
	Check("blocked: the idle and the bare scatter", idle.Scatters == 1 && busy.Scatters == 0
		&& bare.Scatters == (Fixes::Enabled ? 1 : 0) && rock.Scatters == 0);
	world->At(8, 5).FirstObject = nullptr;

	// A diagonal step (face 3, odd): a step of 256 * sqrt(2). Put on the
	// first point with 150 left of 150 (here = the point): 150 / 362.04 *
	// 104 = 43.09, 104 + 43 = 147 (the move goes south-east; only the
	// height is checked).
	tube->Faces[1] = 3;
	enter();
	mole.Location = Centre(6, 5, 104);
	mole.UpdateTube();
	Check("diagonal: on the point, the point a cell south-east", mole.Placed.size() == 2 && Same(mole.Placed[0], Centre(6, 5, 104))
		&& Same(mole.CurrentTunnelCoords, Centre(7, 6, 208)));
	CheckIs("diagonal: the height over the longer step", mole.Placed[1].Z, 147);
	tube->Faces[1] = 2;

	// Quirk: the step after the 100th is the step count (here 100: south,
	// 4); the point moves a cell south.
	tube->Faces[99] = 2;
	tube->FaceCount = 100;
	enter();
	mole.TubeFaceIndex = 99;
	mole.Location = Centre(6, 5, 104);
	mole.UpdateTube();
	CheckIs("past the table: the step count read as a step", mole.TubeFaceIndex, 100);
	Check("past the table: the point a cell south", mole.CurrentTunnelCoords.X == Centre(6, 6).X
		&& mole.CurrentTunnelCoords.Y == Centre(6, 6).Y && mole.TubeIndex == index);
	// One more is outside the tube: the executable reads past it (FIX
	// UnitTubeFaceIndex, which ends there; out, nobody there): only under
	// Fixes.
	if constexpr (Fixes::Enabled) {
		mole.Location = mole.CurrentTunnelCoords;
		mole.UpdateTube();
		Check("outside the tube: the end", mole.TubeIndex == -1 && mole.TubeFaceIndex == 101);
	}
	tube->Faces[99] = -1;

	// A tube without steps: the executable divides by zero (FIX
	// UnitTubeNoSteps, which climbs nothing: frame 1's move at height 0);
	// a TubeIndex past the tubes is read unchecked (FIX
	// UnitTubeIndexBound, which does nothing): only under Fixes.
	if constexpr (Fixes::Enabled) {
		tube->FaceCount = 0;
		enter();
		mole.CurrentTunnelCoords = Centre(6, 5, 0);
		mole.UpdateTube();
		Check("no steps: no climb", mole.Placed.size() == 1 && Same(mole.Placed[0], CoordStruct{1558, 1408, 0}));
		tube->FaceCount = 3;

		enter();
		mole.TubeIndex = static_cast<signed char>(TubeClass::Array.Count);
		mole.UpdateTube();
		Check("no such tube: nothing", mole.Placed.empty() && mole.Speeds.empty() && mole.MarksSeen.empty());
	}

	delete tube;
	world->At(5, 5).TubeIndex = -1;
	world->At(8, 5).Level = 0;
	Unsorted::LevelHeight = savedLevel;
	if (failures == 0) {
		std::printf("w16u_unittube_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
