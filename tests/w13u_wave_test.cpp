// WaveClass's two constructors (wave 13b, upper range): the fields, the
// cell list, Array, the tables, the short-wave refusal and the steps of a
// real wave: the shape laid out (Draw_NonMagnetic, Draw_Magnetic), the
// direction, the laser's start and the first update (Update_Wave). The
// owner does not aim at the target, so the update stops the wave: a sonic
// or magnetron wave with no head is gone at once (UnInit, slot 62: inside
// the constructor that is the constructor's own class's, ObjectClass's
// body, as in the original, not the test class's override; the wave is
// dead and waits for deletion); a laser's head is already at 1, its tail
// moves a step and
// FindCells walks it (CellStruct's operator!=, 0x5AC370, is a pending seam
// answered here). The game is not running, so Unlimbo (converted and
// pinned before) refuses and the wave stays in limbo. Expected values by
// hand from the disassembly; the shapes themselves are pinned by
// w13u_waveshape_test.
// VERIFIES 0x75EBE0
// VERIFIES 0x75E950
#include "w10a_world.h"

#include "game/globals.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "tactical/screendirection.h"
#include "trigger/destroyedobjects.h"
#include "wave/waveclass.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace W10a;

namespace {

struct TestWave : WaveClass
{
	using WaveClass::WaveClass;
	void Update() override {}
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
	DamageState ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *) override
	{
		return DamageState::Unaffected;
	}
};

bool Same(Point2D const & a, Point2D const & b)
{
	return a.X == b.X && a.Y == b.Y;
}

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

void TestDefault()
{
	int const before = WaveClass::Array.Count;
	WaveClass::TablesMade = false;
	{
		TestWave wave;
		Check("default: listed", WaveClass::Array.Count == before + 1 && WaveClass::Array.Items[before] == &wave);
		Check("default: the tables made", WaveClass::TablesMade && WaveClass::RadiusTable[12] == 110 + 8 * 12
			&& WaveClass::DistanceTable[4][3] == 5);
		Check("default: the fields", wave.Target == nullptr && wave.IsTraveling && !wave.ShouldEnd && wave.WaveEC == 100
			&& wave.MatrixScale1 == 0.0 && wave.MatrixScale2 == 0.0 && wave.PointData_Counter == 0
			&& wave.PointData_Pointer == nullptr && wave.PointData2_X == 0 && wave.PointData2_Y == 0
			&& wave.PointData2_Pointer == 0 && wave.LaserEC == 0 && wave.Owner == nullptr);
		Check("default: five cells reserved", wave.Cells.Capacity == 5 && wave.Cells.Count == 0 && wave.Cells.IsAllocated
			&& wave.Cells.CapacityIncrement == 10 && wave.Cells.Items != nullptr);
	}
	Check("default: gone from the array", WaveClass::Array.Count == before);
}

void TestWithEnds()
{
	static World * const world = new World; // never destroyed: the map points into it
	(void)world;
	Pending::Handler differ(0x5AC370, [](CellStruct const * self, CellStruct const * other) {
		return self->X != other->X || self->Y != other->Y;
	});
	bool const savedActive = Game::IsActive;
	Game::IsActive = false;
	ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	scenario.UniqueID = 41;
	FakeTechno owner;
	FakeObject target(AbstractType::Terrain);
	int const before = WaveClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;

	// Too short: 239 leptons apart (sqrt(239 * 239) < 240): UnInit
	// (ObjectClass's, called directly), no id, not listed, nothing drawn.
	{
		CoordStruct const from{1000, 1000, 50};
		CoordStruct const to{1000 + 239, 1000, 900};
		TestWave wave(from, to, &owner, WaveType::Sonic, &target);
		Check("short: not listed", WaveClass::Array.Count == before);
		Check("short: no id", wave.UniqueID == -1 && scenario.UniqueID == 41);
		Check("short: dead, waiting for deletion", !wave.IsAlive && DestroyedObjects.Count == destroyed + 1
			&& DestroyedObjects.Items[destroyed] == &wave);
		Check("short: the fields still set", wave.Owner == &owner && wave.Target == &target && wave.Type == WaveType::Sonic
			&& wave.WaveEC == 100 && wave.Cells.Capacity == 5 && wave.PointData_Pointer == nullptr);
		DestroyedObjects.Count = destroyed;
	}

	// The height is not counted: 3 * 3 + 4 * 4 = 25, times 48 squared:
	// 144 x 192 is 240 exactly, not shorter. Drawn by Draw_NonMagnetic
	// (from the start to the end raised 50); the direction from
	// WaveStartMiddle to WaveEndSide2; the update stops it and, with no
	// head, it is gone (the tail a step on).
	{
		CoordStruct const from{0, 0, 0};
		CoordStruct const to{144, 192, 5000};
		TestWave wave(from, to, &owner, WaveType::Sonic, &target);
		Check("240: a wave", WaveClass::Array.Count == before + 1 && WaveClass::Array.Items[before] == &wave);
		Check("240: an id", wave.UniqueID == 42 && scenario.UniqueID == 42);
		Check("240: drawn", wave.PointData_Counter == 6 && wave.PointData_Pointer == wave.SonicPoints
			&& Same(wave.LimboCoords, from) && Same(wave.Pos0, CoordStruct{144, 192, 5050})
			&& Same(wave.SonicPoints[0], wave.WaveEndSide1) && wave.PointData2_Pointer == 0);
		Check("240: the direction", wave.FacingIndex == ScreenDirection8(&wave.WaveStartMiddle, &wave.WaveEndSide2));
		Check("240: updated: stopped and gone", !wave.IsTraveling && wave.ShouldEnd && wave.MatrixScale1 == 0.0
			&& wave.MatrixScale2 == 0.05000000074505806 && wave.LaserEC == 0 && !wave.IsAlive
			&& DestroyedObjects.Count == destroyed + 1 && DestroyedObjects.Items[destroyed] == &wave);
		DestroyedObjects.Count = destroyed;
		Check("240: the game is not running, in limbo", wave.InLimbo);
	}
	Check("240: gone from the array", WaveClass::Array.Count == before);

	// A magnetron is drawn by the other drawer.
	{
		CoordStruct const from{0, 0, 0};
		CoordStruct const to{0, -300, 0};
		TestWave wave(from, to, nullptr, WaveType::Magnetron, nullptr);
		Check("magnetron: drawn magnetically", wave.PointData_Counter == 4 && wave.PointData_Pointer == wave.MagPoints
			&& wave.Type == WaveType::Magnetron && wave.LaserEC == 0);
		Check("magnetron: no target, gone", !wave.IsAlive && DestroyedObjects.Count == destroyed + 1);
		DestroyedObjects.Count = destroyed;
	}

	// A laser: scale 1, 160 frames and its three leading points before
	// the update; the update stops it, moves its tail a step (the
	// trailing points) and walks its cells.
	for (WaveType kind : {WaveType::BigLaser, WaveType::Laser}) {
		CoordStruct const from{500, 500, 0};
		CoordStruct const to{100, 100, 0};
		TestWave wave(from, to, &owner, kind, &target);
		Check("laser: started", wave.LaserEC == 160 && wave.MatrixScale1 == 1.0);
		Check("laser: updated, the tail a step on", wave.IsAlive && !wave.IsTraveling && wave.ShouldEnd
			&& wave.MatrixScale2 == 0.05000000074505806 && wave.Cells.Count > 0);
		Check("laser: the leading points", Same(wave.SonicPoints[0], wave.WaveEndSide1)
			&& Same(wave.SonicPoints[1], wave.WaveEndMiddle) && Same(wave.SonicPoints[2], wave.WaveEndSide2));
	}

	ScenarioClass::Instance = savedScenario;
	Game::IsActive = savedActive;
}

} // namespace

int main()
{
	TestDefault();
	TestWithEnds();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
