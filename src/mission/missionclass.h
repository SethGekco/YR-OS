#pragma once

#include "mission/missioncontrolclass.h"
#include "object/objectclass.h"
#include "runtime/timer.h"

// An object that carries out missions: ObjectClass plus the current,
// suspended and queued mission and their timing (YRpp MissionClass.h), 0xD4
// bytes in the executable. The vtable (0x7EDCC0, 157 slots) adds 35 to
// ObjectClass's 122; the ones declared are those converted code calls (the
// Mission_* handlers are not yet, MERGE: MissionClass vtable). The
// constructor (0x5B2DA0) waits for ObjectClass's (0x5F3900).
class MissionClass : public ObjectClass
{
public:
	// Slot 97 (+0x184). MissionClass's entry (0x5B3040, vtable-only) answers
	// CurrentMission, or QueuedMission while there is no current one.
	Mission GetCurrentMission() const override;

	// Slot 122 (+0x1E8): queues `mission` (unless it is the one already
	// running or queued) and, with `start`, switches to it when the object
	// is ready. YRpp declares a bool result; the executable leaves the
	// register as the last call left it.
	virtual void QueueMission(Mission mission, bool start);

	// Slot 123 (+0x1EC): makes the queued mission current and restarts the
	// mission clock. False when nothing was queued.
	virtual bool NextMission();

	// Slot 124 (+0x1F0): makes `mission` current at once, dropping the
	// queued one and restarting the clock.
	virtual void ForceMission(Mission mission);

	// Slot 127 (+0x1FC). 0x5B3A10 is vtable-only: SuspendedMission != None.
	virtual bool MissionIsOverriden() const { return SuspendedMission != Mission::None; }

	// Slot 128 (+0x200). MissionClass's entry (0x4E0140) is `mov al, 1`;
	// BuildingClass answers IsReadyToCommence.
	virtual bool ReadyToNextMission() const { return true; }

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
