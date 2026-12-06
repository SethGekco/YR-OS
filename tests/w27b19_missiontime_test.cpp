// MissionClass::UpdateTimeLeft (wave 27, w27b19): UpdateTimer's frames
// left. Expected values by hand from the disassembly: StartTime (+0xC8)
// -1 answers TimeLeft (+0xD0) as it is; else the frames gone
// (Unsorted::CurrentFrame, 0xA8ED84, less StartTime) compared signed with
// TimeLeft: fewer answer TimeLeft less them, as many or more answer 0.
#include "fakes.h"

#include "game/globals.h"

#include <cstdio>

namespace {

int failures = 0;

void CheckIs(char const * what, int got, int expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %d, expected %d\n", what, got, expected);
		++failures;
	}
}

// VERIFIES 0x5B3A20
void TestUpdateTimeLeft()
{
	FakeMission m;
	MissionClass const & mission = m;
	struct Case
	{
		char const * What;
		int Start;
		int Left;
		int Frame;
		int Expected;
	};
	Case const cases[] = {
		{"never started: TimeLeft", -1, 77, 500, 77},
		{"never started: a negative TimeLeft as it is", -1, -5, 500, -5},
		{"20 of 50 gone: 30", 100, 50, 120, 30},
		{"all 50 gone: 0", 100, 50, 150, 0},
		{"more gone: 0", 100, 50, 400, 0},
		{"a frame before the start: signed, 60", 100, 50, 90, 60},
		{"nothing gone: TimeLeft", 100, 50, 100, 50},
		{"a negative TimeLeft once started: 0", 100, -3, 100, 0},
	};
	for (Case const & c : cases) {
		m.UpdateTimer.StartTime = c.Start;
		m.UpdateTimer.TimeLeft = c.Left;
		Unsorted::CurrentFrame = c.Frame;
		CheckIs(c.What, mission.UpdateTimeLeft(), c.Expected);
		CheckIs("the timer kept", m.UpdateTimer.StartTime, c.Start);
	}
}

} // namespace

int main()
{
	TestUpdateTimeLeft();
	if (failures == 0) {
		std::printf("w27b19_missiontime: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
