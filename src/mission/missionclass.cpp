#include "mission/missionclass.h"

#include "game/globals.h"

// gamemd 0x5B36E0 MissionClass::IsRecruitableMission(Mission)
bool MissionClass::IsRecruitableMission(Mission mission)
{
	if (mission == Mission::None) {
		return true;
	}
	// Reads the Recruitable byte of the entry (0xA8E3AE + mission * 0x20);
	// the index is not checked.
	return MissionControlClass::Array[static_cast<int>(mission)].Recruitable;
}

// gamemd 0x5B3A00 MissionClass::GetMissionControl() const (?)
MissionControlClass * MissionClass::GetMissionControl() const
{
	// &Array[CurrentMission], with no check: a mission of -1 gives the
	// address before the table, as in the original.
	return MissionControlClass::Array + static_cast<int>(CurrentMission);
}

// MissionClass::GetCurrentMission() const at 0x5B3040: no pseudocode
// (vtable-only); from the disassembly: CurrentMission, or QueuedMission
// when CurrentMission is -1.
Mission MissionClass::GetCurrentMission() const
{
	if (CurrentMission != Mission::None) {
		return CurrentMission;
	}
	return QueuedMission;
}

// gamemd 0x5B35E0 MissionClass::QueueMission(Mission, bool)
// (Ghidra's FUN_005b35e0; the name is the slot's in YRpp's MissionClass.h)
void MissionClass::QueueMission(Mission mission, bool start)
{
	Mission const current = CurrentMission;
	// An object waiting may not be told to guard, and a selling one takes
	// no new mission at all.
	if ((current == Mission::Wait && mission == Mission::Guard) || current == Mission::Selling) {
		return;
	}
	// Queued unless it is the current mission with nothing else queued.
	if (mission != Mission::None
		&& (current != mission || (QueuedMission != mission && QueuedMission != Mission::None))) {
		QueuedMission = mission;
		unknown_bool_B8 = false;
	}
	if (start) {
		if (ReadyToNextMission()) { // through the vtable (slot 128)
			NextMission();          // slot 123
		}
	}
}

// gamemd 0x5B3570 MissionClass::NextMission()
// (Ghidra's FUN_005b3570; the name is the slot's in YRpp's MissionClass.h)
bool MissionClass::NextMission()
{
	if (QueuedMission == Mission::None) {
		return false;
	}
	CurrentMission = QueuedMission;
	QueuedMission = Mission::None;
	MissionStatus = 0;
	// The timer restarts: StartTime = now, TimeLeft = 0. The original also
	// stores an uninitialized stack word into the timer's clock reference
	// (+0xCC), which nothing reads; it is left alone here.
	UpdateTimer.StartTime = Unsorted::CurrentFrame;
	UpdateTimer.TimeLeft = 0;
	CurrentMissionStartTime = Unsorted::CurrentFrame;
	MissionAccumulateTime = 0;
	unknown_bool_B8 = false;
	return true;
}

// gamemd 0x5B2FD0 MissionClass::ForceMission(Mission)
// (Ghidra's FUN_005b2fd0; the name is the slot's in YRpp's MissionClass.h)
void MissionClass::ForceMission(Mission mission)
{
	// The same exception as QueueMission: a waiting object is not forced
	// to guard.
	if (CurrentMission == Mission::Wait && mission == Mission::Guard) {
		return;
	}
	CurrentMission = mission;
	QueuedMission = Mission::None;
	unknown_bool_B8 = false;
	MissionStatus = 0;
	CurrentMissionStartTime = Unsorted::CurrentFrame;
	MissionAccumulateTime = 0;
	// As in NextMission, the clock word (+0xCC) receives an uninitialized
	// value in the original and is left alone here.
	UpdateTimer.StartTime = Unsorted::CurrentFrame;
	UpdateTimer.TimeLeft = 0;
}
