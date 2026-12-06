// VERIFIES 0x5B2DA0 (MissionClass::MissionClass), VERIFIES 0x5B3650
// (Override_Mission), VERIFIES 0x5B36B0 (Mission_Revert), VERIFIES 0x5B3040
// (GetCurrentMission), VERIFIES 0x5B3A10 (MissionIsOverriden),
// VERIFIES 0x5B3950 (MissionControlClass::GetNameOf)
// and the 28 mission handlers of MissionClass's own vtable:
// VERIFIES 0x5B2E10, VERIFIES 0x5B2E20,
// VERIFIES 0x5B2E30, VERIFIES 0x5B2E40, VERIFIES 0x5B2E50,
// VERIFIES 0x5B2E60
// VERIFIES 0x5B2E70, VERIFIES 0x5B2E80, VERIFIES 0x5B2E90,
// VERIFIES 0x5B2EA0, VERIFIES 0x5B2EB0, VERIFIES 0x5B2EC0,
// VERIFIES 0x5B2ED0
// VERIFIES 0x5B2EE0, VERIFIES 0x5B2EF0, VERIFIES 0x5B2F00,
// VERIFIES 0x5B2F10, VERIFIES 0x5B2F20, VERIFIES 0x5B2F30,
// VERIFIES 0x5B2F40
// VERIFIES 0x5B2F50, VERIFIES 0x5B2F60, VERIFIES 0x5B2F70,
// VERIFIES 0x5B2F80, VERIFIES 0x5B2F90, VERIFIES 0x5B2FA0,
// VERIFIES 0x5B2FB0
// VERIFIES 0x5B2FC0. Expected values worked out by hand from the
// pseudocode (the handlers are each `mov eax, 450; ret`).
#include "fakes.h"

#include "game/globals.h"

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

} // namespace

int main()
{
	Unsorted::CurrentFrame = 1234;
	FakeMission m;
	Check("ctor: no mission current, suspended or queued",
		m.CurrentMission == Mission::None && m.SuspendedMission == Mission::None && m.QueuedMission == Mission::None);
	Check("ctor: status and times cleared",
		!m.unknown_bool_B8 && m.MissionStatus == 0 && m.CurrentMissionStartTime == 0 && m.MissionAccumulateTime == 0);
	Check("ctor: the update timer starts now with nothing left",
		m.UpdateTimer.StartTime == 1234 && m.UpdateTimer.TimeLeft == 0);
	Check("ctor: the ObjectClass part is built (full health, in limbo, alive)",
		m.Health == 255 && m.InLimbo && m.IsAlive);
	Check("fresh: GetCurrentMission is none, not overridden",
		m.GetCurrentMission() == Mission::None && !m.MissionIsOverriden());

	// Override_Mission with nothing queued: the current mission is kept to
	// go back to.
	m.CurrentMission = Mission::Guard;
	m.unknown_bool_B8 = true;
	m.Override_Mission(Mission::Attack, nullptr, nullptr);
	Check("override suspends the current mission",
		m.CurrentMission == Mission::Attack && m.SuspendedMission == Mission::Guard && !m.unknown_bool_B8);
	Check("overridden now", m.MissionIsOverriden());
	Check("revert goes back", m.Mission_Revert() && m.CurrentMission == Mission::Guard && m.SuspendedMission == Mission::None);
	Check("nothing to revert to", !m.Mission_Revert() && m.CurrentMission == Mission::Guard);

	// With a queued mission the queued one is what is suspended; the
	// current one is lost.
	m.QueuedMission = Mission::Harvest;
	m.Override_Mission(Mission::Move, nullptr, nullptr);
	Check("override with a queue suspends the queued mission",
		m.CurrentMission == Mission::Move && m.SuspendedMission == Mission::Harvest && m.QueuedMission == Mission::Harvest);

	// The exceptions.
	m.CurrentMission = Mission::Wait;
	m.SuspendedMission = Mission::None;
	m.QueuedMission = Mission::None;
	m.Override_Mission(Mission::Guard, nullptr, nullptr);
	Check("a waiting object is not overridden to guard", m.CurrentMission == Mission::Wait && m.SuspendedMission == Mission::None);
	m.Override_Mission(Mission::Attack, nullptr, nullptr);
	Check("but to anything else", m.CurrentMission == Mission::Attack && m.SuspendedMission == Mission::Wait);
	m.CurrentMission = Mission::Selling;
	m.SuspendedMission = Mission::None;
	m.Override_Mission(Mission::Attack, nullptr, nullptr);
	Check("a selling object is not overridden", m.CurrentMission == Mission::Selling && m.SuspendedMission == Mission::None);

	// The 28 handlers through the MissionClass vtable.
	MissionClass & base = m;
	int (MissionClass::* const handlers[])() = {
		&MissionClass::Mission_Sleep, &MissionClass::Mission_Harmless, &MissionClass::Mission_Ambush,
		&MissionClass::Mission_Attack, &MissionClass::Mission_Capture, &MissionClass::Mission_Eaten,
		&MissionClass::Mission_Guard, &MissionClass::Mission_AreaGuard, &MissionClass::Mission_Harvest,
		&MissionClass::Mission_Hunt, &MissionClass::Mission_Move, &MissionClass::Mission_Retreat,
		&MissionClass::Mission_Return, &MissionClass::Mission_Stop, &MissionClass::Mission_Unload,
		&MissionClass::Mission_Enter, &MissionClass::Mission_Construction, &MissionClass::Mission_Selling,
		&MissionClass::Mission_Repair, &MissionClass::Mission_Missile, &MissionClass::Mission_Open,
		&MissionClass::Mission_Rescue, &MissionClass::Mission_Patrol, &MissionClass::Mission_ParaDropApproach,
		&MissionClass::Mission_ParaDropOverfly, &MissionClass::Mission_Wait, &MissionClass::Mission_SpyPlaneApproach,
		&MissionClass::Mission_SpyPlaneOverfly,
	};
	int count = 0;
	bool all450 = true;
	for (auto handler : handlers) {
		++count;
		if ((base.*handler)() != 450) {
			all450 = false;
		}
	}
	Check("28 handlers", count == 28);
	Check("every handler waits 450 frames", all450);

	// GetNameOf.
	Check("GetNameOf(Attack)", std::strcmp(MissionControlClass::GetNameOf(Mission::Attack), "Attack") == 0);
	Check("GetNameOf(Sleep)", std::strcmp(MissionControlClass::GetNameOf(Mission::Sleep), "Sleep") == 0);
	Check("GetNameOf(SpyplaneOverfly)", std::strcmp(MissionControlClass::GetNameOf(Mission::SpyplaneOverfly), "Spyplane Overfly") == 0);
	Check("GetNameOf(None)", std::strcmp(MissionControlClass::GetNameOf(Mission::None), "<none>") == 0);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
