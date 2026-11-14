// MissionClass's own Update, ComputeCRC and destructor (wave 14b, middle).
// VERIFIES 0x5B3060
// VERIFIES 0x5B3970
// VERIFIES 0x5B3A60
// Expected values worked out by hand from the pseudocode and the jump table
// at 0x5B34E8 (QMove, AttackMove, None and anything above 31 run
// Mission_Sleep, Sticky runs Mission_Guard, Sabotage Mission_Capture); the
// CRC is fed by hand in the order the disassembly feeds it.
#include "fakes.h"

#include "game/globals.h"
#include "runtime/crc.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// Each handler records its slot and returns 1000 + slot as the delay.
struct Recorder : FakeMission
{
	int Ran = -1;
	int Count = 0;
	int Run(int slot)
	{
		Ran = slot;
		++Count;
		return 1000 + slot;
	}
	int Mission_Sleep() override { return Run(129); }
	int Mission_Harmless() override { return Run(130); }
	int Mission_Ambush() override { return Run(131); }
	int Mission_Attack() override { return Run(132); }
	int Mission_Capture() override { return Run(133); }
	int Mission_Eaten() override { return Run(134); }
	int Mission_Guard() override { return Run(135); }
	int Mission_AreaGuard() override { return Run(136); }
	int Mission_Harvest() override { return Run(137); }
	int Mission_Hunt() override { return Run(138); }
	int Mission_Move() override { return Run(139); }
	int Mission_Retreat() override { return Run(140); }
	int Mission_Return() override { return Run(141); }
	int Mission_Stop() override { return Run(142); }
	int Mission_Unload() override { return Run(143); }
	int Mission_Enter() override { return Run(144); }
	int Mission_Construction() override { return Run(145); }
	int Mission_Selling() override { return Run(146); }
	int Mission_Repair() override { return Run(147); }
	int Mission_Missile() override { return Run(148); }
	int Mission_Open() override { return Run(149); }
	int Mission_Rescue() override { return Run(150); }
	int Mission_Patrol() override { return Run(151); }
	int Mission_ParaDropApproach() override { return Run(152); }
	int Mission_ParaDropOverfly() override { return Run(153); }
	int Mission_Wait() override { return Run(154); }
	int Mission_SpyPlaneApproach() override { return Run(155); }
	int Mission_SpyPlaneOverfly() override { return Run(156); }
};

// The slot each mission value reaches, from the jump table (by hand).
int ExpectedSlot(int mission)
{
	switch (mission) {
	case 0: return 129;  // Sleep
	case 1: return 132;  // Attack
	case 2: return 139;  // Move
	case 3: return 129;  // QMove: Sleep
	case 4: return 140;  // Retreat
	case 5: return 135;  // Guard
	case 6: return 135;  // Sticky: Guard
	case 7: return 144;  // Enter
	case 8: return 133;  // Capture
	case 9: return 134;  // Eaten
	case 10: return 137; // Harvest
	case 11: return 136; // Area_Guard
	case 12: return 141; // Return
	case 13: return 142; // Stop
	case 14: return 131; // Ambush
	case 15: return 138; // Hunt
	case 16: return 143; // Unload
	case 17: return 133; // Sabotage: Capture
	case 18: return 145; // Construction
	case 19: return 146; // Selling
	case 20: return 147; // Repair
	case 21: return 150; // Rescue
	case 22: return 148; // Missile
	case 23: return 130; // Harmless
	case 24: return 149; // Open
	case 25: return 151; // Patrol
	case 26: return 152; // ParadropApproach
	case 27: return 153; // ParadropOverfly
	case 28: return 154; // Wait
	case 29: return 129; // AttackMove: Sleep
	case 30: return 155; // SpyplaneApproach
	case 31: return 156; // SpyplaneOverfly
	default: return 129; // None and anything above 31
	}
}

void TestDispatch()
{
	Unsorted::CurrentFrame = 500;
	for (int mission = -1; mission <= 40; ++mission) {
		Recorder r;
		r.InLimbo = true; // no sounds
		r.CurrentMission = static_cast<Mission>(mission);
		r.UpdateTimer.StartTime = 400;
		r.UpdateTimer.TimeLeft = 100; // runs out exactly now
		r.Update();
		char what[96];
		std::snprintf(what, sizeof what, "mission %d runs slot %d", mission, ExpectedSlot(mission));
		Check(what, r.Count == 1 && r.Ran == ExpectedSlot(mission));
		std::snprintf(what, sizeof what, "mission %d restarts the timer with the delay", mission);
		Check(what, r.UpdateTimer.StartTime == 500 && r.UpdateTimer.TimeLeft == 1000 + ExpectedSlot(mission));
	}
}

void TestGates()
{
	Unsorted::CurrentFrame = 500;
	{
		Recorder r;
		r.CurrentMission = Mission::Attack;
		r.UpdateTimer.StartTime = 450;
		r.UpdateTimer.TimeLeft = 51; // one frame left
		r.Update();
		Check("timer running: no handler, timer kept",
			r.Count == 0 && r.UpdateTimer.StartTime == 450 && r.UpdateTimer.TimeLeft == 51);
	}
	{
		Recorder r;
		r.CurrentMission = Mission::Attack;
		r.UpdateTimer.StartTime = -1;
		r.UpdateTimer.TimeLeft = 7; // stopped with frames left
		r.Update();
		Check("stopped timer with frames left: no handler", r.Count == 0 && r.UpdateTimer.TimeLeft == 7);
	}
	{
		Recorder r;
		r.CurrentMission = Mission::Attack;
		r.UpdateTimer.StartTime = -1;
		r.UpdateTimer.TimeLeft = 0; // stopped and run out
		r.Update();
		Check("stopped timer at zero: handler runs", r.Count == 1 && r.Ran == 132
			&& r.UpdateTimer.StartTime == 500 && r.UpdateTimer.TimeLeft == 1132);
	}
	{
		Recorder r;
		r.CurrentMission = Mission::Attack;
		r.UpdateTimer.StartTime = 0;
		r.UpdateTimer.TimeLeft = 0;
		r.Health = 0;
		r.Update();
		Check("no health: no handler", r.Count == 0 && r.UpdateTimer.StartTime == 0);
	}
	{
		Recorder r;
		r.CurrentMission = Mission::Attack;
		r.UpdateTimer.StartTime = 0;
		r.UpdateTimer.TimeLeft = 0;
		r.IsAlive = false;
		r.Update();
		Check("dead: no handler", r.Count == 0 && r.UpdateTimer.StartTime == 0);
	}
}

void TestCRC()
{
	Unsorted::CurrentFrame = 300;
	FakeMission m;
	m.CurrentMission = Mission::Hunt;
	m.SuspendedMission = Mission::Guard;
	m.QueuedMission = Mission::None;
	m.MissionStatus = 3;
	m.CurrentMissionStartTime = 77;
	m.UpdateTimer.StartTime = 280;
	m.UpdateTimer.TimeLeft = 50; // 30 frames left

	CRCEngine expected;
	m.ObjectClass::ComputeCRC(expected);
	expected(15);
	expected(5);
	expected(-1);
	expected(3);
	expected(30);
	expected(77);
	CRCEngine got;
	m.MissionClass::ComputeCRC(got);
	Check("CRC: object part, the three missions, status, frames left, start", got() == expected());

	// Run out: 0 frames left is fed.
	m.UpdateTimer.StartTime = 200;
	CRCEngine expected0;
	m.ObjectClass::ComputeCRC(expected0);
	expected0(15);
	expected0(5);
	expected0(-1);
	expected0(3);
	expected0(0);
	expected0(77);
	CRCEngine got0;
	m.MissionClass::ComputeCRC(got0);
	Check("CRC: a run-out timer feeds 0", got0() == expected0());

	// Stopped: TimeLeft as it is.
	m.UpdateTimer.StartTime = -1;
	m.UpdateTimer.TimeLeft = 9;
	CRCEngine expectedStopped;
	m.ObjectClass::ComputeCRC(expectedStopped);
	expectedStopped(15);
	expectedStopped(5);
	expectedStopped(-1);
	expectedStopped(3);
	expectedStopped(9);
	expectedStopped(77);
	CRCEngine gotStopped;
	m.MissionClass::ComputeCRC(gotStopped);
	Check("CRC: a stopped timer feeds TimeLeft", gotStopped() == expectedStopped());
}

void TestDestructor()
{
	// The destructor adds nothing to ObjectClass's: deleting through a
	// MissionClass pointer runs cleanly.
	MissionClass * m = new FakeMission;
	delete m;
	Check("deleting destructor", true);
}

} // namespace

int main()
{
	TestDispatch();
	TestGates();
	TestCRC();
	TestDestructor();
	if (failures == 0) {
		std::printf("w14m_mission_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
