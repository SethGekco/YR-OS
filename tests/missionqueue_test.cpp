// VERIFIES 0x5B35E0 (MissionClass::QueueMission), VERIFIES 0x5B3570
// (NextMission) and VERIFIES 0x5B2FD0 (ForceMission), plus the vtable-only
// GetCurrentMission (0x5B3040) and MissionIsOverriden (0x5B3A10). Expected
// states worked out by hand from the pseudocode.
#include "fakes.h"

#include "game/globals.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	Unsorted::CurrentFrame = 100;
	FakeMission m;
	Check("fresh: no mission, nothing queued", m.GetCurrentMission() == Mission::None && !m.MissionIsOverriden());

	m.unknown_bool_B8 = true;
	m.QueueMission(Mission::Attack, false);
	Check("queued, not started", m.CurrentMission == Mission::None && m.QueuedMission == Mission::Attack && !m.unknown_bool_B8);
	Check("GetCurrentMission falls back to the queued one", m.GetCurrentMission() == Mission::Attack);

	m.UpdateTimer.StartTime = -1;
	m.UpdateTimer.TimeLeft = 77;
	m.MissionStatus = 9;
	m.MissionAccumulateTime = 3;
	Check("NextMission switches", m.NextMission() && m.CurrentMission == Mission::Attack && m.QueuedMission == Mission::None);
	Check("NextMission restarts the clock", m.MissionStatus == 0 && m.CurrentMissionStartTime == 100 && m.MissionAccumulateTime == 0
		&& m.UpdateTimer.StartTime == 100 && m.UpdateTimer.TimeLeft == 0);
	Check("NextMission with nothing queued", !m.NextMission() && m.CurrentMission == Mission::Attack);

	m.QueueMission(Mission::Attack, false);
	Check("the current mission is not queued again", m.QueuedMission == Mission::None);
	m.QueueMission(Mission::Move, false);
	Check("another one is", m.QueuedMission == Mission::Move);
	m.QueueMission(Mission::Attack, false);
	Check("the current mission replaces a different queued one", m.QueuedMission == Mission::Attack);
	m.QueueMission(Mission::None, false);
	Check("None queues nothing", m.QueuedMission == Mission::Attack);

	// Start: only when ready.
	m.QueuedMission = Mission::None;
	m.Ready = false;
	Unsorted::CurrentFrame = 200;
	m.QueueMission(Mission::Move, true);
	Check("not ready: queued only", m.CurrentMission == Mission::Attack && m.QueuedMission == Mission::Move);
	m.Ready = true;
	m.QueueMission(Mission::Harvest, true);
	Check("ready: switched at once", m.CurrentMission == Mission::Harvest && m.QueuedMission == Mission::None
		&& m.CurrentMissionStartTime == 200);

	// The exceptions.
	m.CurrentMission = Mission::Wait;
	m.QueueMission(Mission::Guard, true);
	Check("a waiting object is not told to guard", m.CurrentMission == Mission::Wait && m.QueuedMission == Mission::None);
	m.QueueMission(Mission::Move, false);
	Check("but takes other missions", m.QueuedMission == Mission::Move);
	m.CurrentMission = Mission::Selling;
	m.QueuedMission = Mission::None;
	m.QueueMission(Mission::Move, true);
	Check("a selling object takes nothing", m.CurrentMission == Mission::Selling && m.QueuedMission == Mission::None);

	// ForceMission.
	Unsorted::CurrentFrame = 300;
	m.QueuedMission = Mission::Move;
	m.unknown_bool_B8 = true;
	m.MissionStatus = 4;
	m.ForceMission(Mission::Harvest);
	Check("forced", m.CurrentMission == Mission::Harvest && m.QueuedMission == Mission::None && !m.unknown_bool_B8
		&& m.MissionStatus == 0 && m.CurrentMissionStartTime == 300 && m.MissionAccumulateTime == 0
		&& m.UpdateTimer.StartTime == 300 && m.UpdateTimer.TimeLeft == 0);
	m.CurrentMission = Mission::Wait;
	m.ForceMission(Mission::Guard);
	Check("a waiting object is not forced to guard", m.CurrentMission == Mission::Wait);
	m.ForceMission(Mission::Sleep);
	Check("but to anything else", m.CurrentMission == Mission::Sleep);

	// MissionIsOverriden.
	m.SuspendedMission = Mission::Guard;
	Check("overridden while a mission is suspended", m.MissionIsOverriden());
	Check("ReadyToNextMission of MissionClass is always true", m.MissionClass::ReadyToNextMission());

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
