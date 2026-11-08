#pragma once

#include "mission/missioncontrolclass.h"
#include "object/objectclass.h"
#include "runtime/timer.h"

// An object that carries out missions: ObjectClass plus the current,
// suspended and queued mission and their timing (YRpp MissionClass.h), 0xD4
// bytes in the executable. The mission virtuals (QueueMission, NextMission,
// Mission_Sleep, ...) are not declared yet (MERGE: MissionClass vtable);
// the constructor (0x5B2DA0) waits for ObjectClass's (0x5F3900).
class MissionClass : public ObjectClass
{
public:
	// Whether objects on that mission may be recruited into teams: the
	// mission's Recruitable flag; the no-mission value (-1) always may.
	static bool IsRecruitableMission(Mission mission);

	// (?) The control entry of the current mission: Ghidra's FUN_005B3A00,
	// named by behavior. The index is not checked (None reads before the
	// array).
	MissionControlClass * GetMissionControl() const;

	Mission CurrentMission = Mission::None;    // +0xAC
	Mission SuspendedMission = Mission::None;  // +0xB0
	Mission QueuedMission = Mission::None;     // +0xB4
	bool unknown_bool_B8 = false;              // +0xB8  YRpp's name
	int MissionStatus = 0;                     // +0xBC
	int CurrentMissionStartTime = 0;           // +0xC0  frame
	int MissionAccumulateTime = 0;             // +0xC4
	CDTimerClass UpdateTimer;                  // +0xC8
};
