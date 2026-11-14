// VERIFIES 0x447B20
// VERIFIES 0x44E440
// BuildingClass slots (wave 14b, lower range, second part): where a docker
// meets the building (42) and a gate's mission (Mission_Open, 149).
//
// Expected values by hand from the disassembly, on the wave 10a world. The
// gate's other slots (the mission queue, going idle, the picture's
// rectangle) are scripted and record their calls; the door is the
// converted TransitionTimer (UnloadTimer), set by hand to each of its four
// states. The delay a mission answers is the mission control's Rate in
// frames plus 0 to 2 from the scenario's random numbers: a copy of the
// scenario's Randomizer gives the expected draw. The gate sounds are not
// observed (the sounds are off here).
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"

#include <cmath>
#include <cstdio>

using namespace W12n;

namespace {

World * world = nullptr;
HouseClass * me = nullptr;

unsigned char const BuildingFlags = static_cast<unsigned char>(AbstractFlag::Techno)
	| static_cast<unsigned char>(AbstractFlag::Object);

struct Site : FakeBuilding
{
	void QueueMission(Mission mission, bool start) override
	{
		++Queued;
		LastQueued = mission;
		LastQueuedStart = start;
	}
	bool EnterIdleMode(bool initial, bool unused) override
	{
		++Idled;
		LastIdleInitial = initial;
		LastIdleUnused = unused;
		return true;
	}
	RectangleStruct * GetRenderDimensions(RectangleStruct * result) override
	{
		++Dimensions;
		*result = Picture;
		return result;
	}
	int Queued = 0;
	Mission LastQueued = Mission::None;
	bool LastQueuedStart = true;
	int Idled = 0;
	bool LastIdleInitial = true;
	bool LastIdleUnused = false;
	int Dimensions = 0;
	RectangleStruct Picture{100, 50, 40, 30};
};

BuildingTypeClass * NewType()
{
	BuildingTypeClass * const type = new BuildingTypeClass; // never deleted
	type->Strength = 100;
	return type;
}

// A building of the player's on cell (x, y), height z.
Site * Structure(int x, int y, int z = 0)
{
	Site * const building = new Site; // never deleted
	building->Type = NewType();
	building->Owner = me;
	building->AbstractFlags = BuildingFlags;
	Place(*building, Centre(x, y, z));
	return building;
}

bool Is(CoordStruct const & a, int x, int y, int z)
{
	return a.X == x && a.Y == y && a.Z == z;
}

CoordStruct Dock(BuildingClass & building, TechnoClass * docker)
{
	CoordStruct result{-1, -1, -1};
	CoordStruct * const answer = building.BuildingClass::GetDockCoords(&result, docker);
	return answer == &result ? result : CoordStruct{-9, -9, -9};
}

void TestDockCoords()
{
	world->Reset();
	Site & building = *Structure(5, 5, 30);
	BuildingTypeClass & type = *building.Type;
	int const cx = 5 * 256 + 128;
	int const cy = 5 * 256 + 128;
	Site & docker = *Structure(9, 9);

	// No dock flags: the object's answer, its centre.
	Check("plain: the centre", Is(Dock(building, &docker), cx, cy, 30));

	// A Weeder: the cell two east and one south of its map cell, centred,
	// at its height.
	type.Weeder = true;
	type.Refinery = true;
	Check("weeder: cell (7, 6), its height", Is(Dock(building, &docker), 7 * 256 + 128, 6 * 256 + 128, 30));
	type.Weeder = false;

	// A Refinery: half a cell east of the centre.
	type.Helipad = true;
	Check("refinery: 128 east", Is(Dock(building, &docker), cx + 128, cy, 30));
	type.Refinery = false;
	type.Helipad = false;

	// A Bunker: the corner on the docker's side, by the direction from the
	// docker to the centre, rounded to 256 steps.
	type.Bunker = true;
	docker.Location = CoordStruct{cx, cy - 1000, 0}; // north of it
	Check("bunker: docker north: (+128, -128)", Is(Dock(building, &docker), cx + 128, cy - 128, 30));
	docker.Location = CoordStruct{cx + 700, cy - 700, 0}; // north-east
	Check("bunker: docker north-east: (+128, -128)", Is(Dock(building, &docker), cx + 128, cy - 128, 30));
	docker.Location = CoordStruct{cx + 1000, cy, 0}; // east
	Check("bunker: docker east: (+128, +128)", Is(Dock(building, &docker), cx + 128, cy + 128, 30));
	docker.Location = CoordStruct{cx, cy + 1000, 0}; // south
	Check("bunker: docker south: (-128, +128)", Is(Dock(building, &docker), cx - 128, cy + 128, 30));
	docker.Location = CoordStruct{cx - 1000, cy, 0}; // west
	Check("bunker: docker west: (-128, -128)", Is(Dock(building, &docker), cx - 128, cy - 128, 30));
	// The rounding: the step is ((raw >> 7) + 1) >> 1, raw the 16-bit
	// direction (atan2, 0x4CAE30, its table approximation, separately
	// verified, less a quarter turn, times -32768 / pi, truncated). Just
	// north of due east, a raw from 0x3F80 up rounds to step 64 (the east
	// corner) where raw >> 8 would give 63; below 0x3F80 it stays 63.
	int roundsUp = -1;
	int staysDown = -1;
	for (int north = 1; north < 200; ++north) {
		double const radians = Math::atan2(static_cast<double>(north), 1000.0);
		unsigned const raw = static_cast<unsigned short>(FPU::Ftol(FPU::Chop_Multiply(
			FPU::Chop_Subtract(radians, 0x1.921fb54442d18p+0), -0x1.45f07af68ecefp+13)));
		if (raw >= 0x3F80 && raw < 0x4000 && roundsUp < 0) {
			roundsUp = north;
		}
		if (raw < 0x3F80 && raw >= 0x3F00 && staysDown < 0) {
			staysDown = north;
		}
	}
	Check("bunker: offsets found on both sides of 0x3F80", roundsUp > 0 && staysDown > 0);
	docker.Location = CoordStruct{cx + 1000, cy - roundsUp, 0};
	Check("bunker: raw 0x3F80 and up rounds to step 64", Is(Dock(building, &docker), cx + 128, cy + 128, 30));
	docker.Location = CoordStruct{cx + 1000, cy - staysDown, 0};
	Check("bunker: raw below 0x3F80 stays at step 63", Is(Dock(building, &docker), cx + 128, cy - 128, 30));
	// No docker: on to the dock checks; no Helipad or UnitRepair: the
	// centre.
	Check("bunker without a docker: the centre", Is(Dock(building, nullptr), cx, cy, 30));
	type.Bunker = false;

	// A Helipad: by its docks.
	CoordStruct offsets[3] = {{10, 20, 30}, {-40, 50, 60}, {70, -80, 90}};
	type.DockingOffsets.Items = offsets;
	type.DockingOffsets.Capacity = 3;
	type.Helipad = true;
	type.NumberOfDocks = 0;
	Check("helipad, no docks: the centre", Is(Dock(building, &docker), cx, cy, 30));
	type.NumberOfDocks = 1;
	Check("helipad, one dock: the first offset, any docker", Is(Dock(building, nullptr), cx + 10, cy + 20, 60));
	type.Helipad = false;
	type.UnitRepair = true;
	type.NumberOfDocks = 2;
	building.SetLinkCount(3);
	Check("repair, two docks, not linked: the centre", Is(Dock(building, &docker), cx, cy, 30));
	building.RadioLinks.Items[1] = &docker;
	Check("repair, linked in slot 1: the second offset", Is(Dock(building, &docker), cx - 40, cy + 50, 90));
	building.RadioLinks.Items[1] = nullptr;
	building.RadioLinks.Items[2] = &docker;
	Check("repair, linked in slot 2 of two docks: the centre", Is(Dock(building, &docker), cx, cy, 30));
	building.RadioLinks.Items[2] = nullptr;
	type.UnitRepair = false;
	type.DockingOffsets.Items = nullptr;
	type.DockingOffsets.Capacity = 0;
}

// The gate's next delay: Rate 0.5 (450 frames) plus the draw.
int ExpectedDelay()
{
	Randomizer twin = ScenarioClass::Instance->Random;
	return 450 + twin.RandomRanged(0, 2);
}

// The countdown restarted at `frame`: GateCloseDelay 0.25 = 225 frames.
bool GateRestarted(BuildingClass const & gate, int frame)
{
	return gate.GateTimer.StartTime == frame && gate.GateTimer.TimeLeft == 225 && gate.GateTimerRate == 225;
}

void SetDoor(TransitionTimer & door, bool state1, bool state2)
{
	door.State1 = state1;
	door.State2 = state2;
}

void TestMissionOpen()
{
	world->Reset();
	Unsorted::CurrentFrame = 1000;
	MissionControlClass & control = MissionControlClass::Array[static_cast<int>(Mission::Open)];
	double const savedRate = control.Rate;
	control.Rate = 0.5;
	Site & gate = *Structure(4, 4);
	BuildingTypeClass & type = *gate.Type;
	gate.CurrentMission = Mission::Open;
	type.GateCloseDelay = 0.25;
	type.DeployTime = 0.5;
	type.GateStages = 4;
	TransitionTimer & door = gate.UnloadTimer;
	// One cell of foundation, holding the gate alone.
	static CellStruct footprint[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
	type.FoundationData = footprint;
	world->At(4, 4).FirstObject = &gate;
	gate.NextObject = nullptr;

	// Not a gate: told to guard, 1 frame.
	CheckIs("no gate: 1", gate.BuildingClass::Mission_Open(), 1);
	Check("no gate: Guard queued, not started", gate.Queued == 1 && gate.LastQueued == Mission::Guard
		&& !gate.LastQueuedStart);
	type.Gate = true;

	// Status 0, door shut (00): opening started (toward 11) over DeployTime,
	// the picture marked dirty; status 1, countdown restarted; 0 frames.
	Drawing::DirtyAreas.Count = 0;
	SetDoor(door, false, false);
	gate.MissionStatus = 0;
	CheckIs("shut: 0", gate.BuildingClass::Mission_Open(), 0);
	Check("shut: opening (11) over 450 frames from now", door.AreStates11() && door.Rate2 == 450
		&& door.ActionTimer.StartTime == 1000 && door.ActionTimer.TimeLeft == 450);
	Check("shut: status 1, countdown restarted", gate.MissionStatus == 1 && GateRestarted(gate, 1000));
	Check("shut: its picture's rectangle redrawn", gate.Dimensions == 1 && Drawing::DirtyAreas.Count == 1
		&& Drawing::DirtyAreas.Items[0].Rect.X == 100 && Drawing::DirtyAreas.Items[0].Rect.Y == 50
		&& Drawing::DirtyAreas.Items[0].Rect.Width == 40 && Drawing::DirtyAreas.Items[0].Rect.Height == 30);
	Drawing::DirtyAreas.Count = 0;

	// Status 0, closing (10): the closing turns round (Update), no new
	// start; status 1.
	SetDoor(door, true, false);
	door.Rate2 = 100;
	door.ActionTimer.StartTime = 960;
	door.ActionTimer.TimeLeft = 100;
	gate.MissionStatus = 0;
	Unsorted::CurrentFrame = 1010;
	CheckIs("closing: 0", gate.BuildingClass::Mission_Open(), 0);
	Check("closing: turned round, 50 frames done become 50 left", door.AreStates11() && door.ActionTimer.TimeLeft == 50
		&& door.ActionTimer.StartTime == 960 && door.Rate2 == 100);
	Check("closing: status 1, nothing redrawn", gate.MissionStatus == 1 && GateRestarted(gate, 1010)
		&& gate.Dimensions == 1);

	// Status 0, opening (11): left alone; status 1.
	gate.MissionStatus = 0;
	CheckIs("opening: 0", gate.BuildingClass::Mission_Open(), 0);
	Check("opening: unchanged, status 1", door.AreStates11() && door.ActionTimer.TimeLeft == 50
		&& gate.MissionStatus == 1 && gate.Dimensions == 1);

	// Status 0, open (01): status 2, countdown restarted, the mission's
	// delay.
	SetDoor(door, false, true);
	gate.MissionStatus = 0;
	Unsorted::CurrentFrame = 1020;
	int expected = ExpectedDelay();
	CheckIs("open: the delay", gate.BuildingClass::Mission_Open(), expected);
	Check("open: status 2, countdown restarted", gate.MissionStatus == 2 && GateRestarted(gate, 1020));

	// Status 1, open (01): status 2, then the stage of a finished
	// transition (1.0 * 4).
	gate.MissionStatus = 1;
	gate.GateStage = 0;
	gate.NeedsRedraw = false;
	CheckIs("status 1, open: 0", gate.BuildingClass::Mission_Open(), 0);
	Check("status 1, open: status 2, stage 4, redrawn", gate.MissionStatus == 2 && gate.GateStage == 4
		&& gate.NeedsRedraw);
	// The same stage again: no redraw.
	gate.MissionStatus = 1;
	gate.NeedsRedraw = false;
	gate.BuildingClass::Mission_Open();
	Check("status 1, same stage: not redrawn", gate.GateStage == 4 && !gate.NeedsRedraw);

	// Status 1, opening a quarter done: stage 1, status stays 1.
	SetDoor(door, true, true);
	door.Rate2 = 200;
	door.ActionTimer.StartTime = 1000;
	door.ActionTimer.TimeLeft = 200;
	Unsorted::CurrentFrame = 1050;
	gate.MissionStatus = 1;
	gate.NeedsRedraw = false;
	CheckIs("status 1, opening: 0", gate.BuildingClass::Mission_Open(), 0);
	Check("status 1, opening: stage 1 (0.25 * 4), status 1", gate.GateStage == 1 && gate.NeedsRedraw
		&& gate.MissionStatus == 1);
	// 0.74 done: 2.96, truncated to 2.
	Unsorted::CurrentFrame = 1148;
	gate.BuildingClass::Mission_Open();
	CheckIs("status 1, 0.74 done: stage 2", gate.GateStage, 2);

	// Status 4, closing (10) 0.9 done: stage 3.
	SetDoor(door, true, false);
	Unsorted::CurrentFrame = 1180;
	gate.MissionStatus = 4;
	CheckIs("status 4, closing: 0", gate.BuildingClass::Mission_Open(), 0);
	Check("status 4, closing: stage 3, status 4, not idle", gate.GateStage == 3 && gate.MissionStatus == 4
		&& gate.Idled == 0);

	// Status 4, shut (00): idle (false, true), status 5, redrawn; the
	// stage is left as it was.
	SetDoor(door, false, false);
	gate.NeedsRedraw = false;
	CheckIs("status 4, shut: 0", gate.BuildingClass::Mission_Open(), 0);
	Check("status 4, shut: idle (false, true), status 5, redrawn", gate.Idled == 1 && !gate.LastIdleInitial
		&& gate.LastIdleUnused && gate.MissionStatus == 5 && gate.NeedsRedraw && gate.GateStage == 3);

	// Status 5 (and on): only the delay.
	SetDoor(door, false, true);
	expected = ExpectedDelay();
	CheckIs("status 5: the delay", gate.BuildingClass::Mission_Open(), expected);
	CheckIs("status 5: unchanged", gate.MissionStatus, 5);

	// Status 2: someone else on the foundation: the countdown restarts.
	Site & visitor = *Structure(4, 4);
	world->At(4, 4).FirstObject = &visitor;
	visitor.NextObject = &gate;
	gate.MissionStatus = 2;
	gate.GateTimer.StartTime = 0;
	Unsorted::CurrentFrame = 1300;
	expected = ExpectedDelay();
	CheckIs("status 2, blocked: the delay", gate.BuildingClass::Mission_Open(), expected);
	Check("status 2, blocked: status 2, countdown restarted", gate.MissionStatus == 2 && GateRestarted(gate, 1300));
	world->At(4, 4).FirstObject = &gate;
	gate.NextObject = nullptr;

	// Status 2, countdown running (224 of 225 frames gone): status 2.
	Unsorted::CurrentFrame = 1524;
	expected = ExpectedDelay();
	CheckIs("status 2, counting: the delay", gate.BuildingClass::Mission_Open(), expected);
	CheckIs("status 2, counting: status 2", gate.MissionStatus, 2);
	// Run out: status 3.
	Unsorted::CurrentFrame = 1525;
	gate.BuildingClass::Mission_Open();
	CheckIs("status 2, run out: status 3", gate.MissionStatus, 3);
	// A rate of 0: status 3 at once.
	gate.MissionStatus = 2;
	gate.GateTimerRate = 0;
	Unsorted::CurrentFrame = 1301;
	gate.GateTimer.StartTime = 1300;
	gate.BuildingClass::Mission_Open();
	CheckIs("status 2, rate 0: status 3", gate.MissionStatus, 3);
	// A stopped countdown (StartTime -1) with frames left: still waiting.
	gate.MissionStatus = 2;
	gate.GateTimerRate = 225;
	gate.GateTimer.StartTime = -1;
	gate.GateTimer.TimeLeft = 225;
	gate.BuildingClass::Mission_Open();
	CheckIs("status 2, stopped countdown: status 2", gate.MissionStatus, 2);

	// Status 3, open (01): closing started (toward 10) over DeployTime;
	// status 4; 0 frames.
	SetDoor(door, false, true);
	gate.MissionStatus = 3;
	Unsorted::CurrentFrame = 1600;
	CheckIs("status 3: 0", gate.BuildingClass::Mission_Open(), 0);
	Check("status 3: closing (10) over 450 frames, status 4", door.AreStates10() && door.Rate2 == 450
		&& door.ActionTimer.StartTime == 1600 && gate.MissionStatus == 4);

	world->At(4, 4).FirstObject = nullptr;
	control.Rate = savedRate;
	Drawing::DirtyAreas.Count = 0;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	world = &theWorld;
	me = new HouseClass; // never deleted
	me->ArrayIndex = 0;
	TestDockCoords();
	TestMissionOpen();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
