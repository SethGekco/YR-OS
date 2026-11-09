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

// gamemd 0x5B3040 MissionClass::GetCurrentMission() const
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

// gamemd 0x5B2DA0 MissionClass::MissionClass()
MissionClass::MissionClass()
	: ObjectClass()
{
	CurrentMission = Mission::None;
	SuspendedMission = Mission::None;
	QueuedMission = Mission::None;
	unknown_bool_B8 = false;
	MissionStatus = 0;
	CurrentMissionStartTime = 0;
	MissionAccumulateTime = 0;
	// The timer: TimeLeft (+0xD0) cleared, StartTime (+0xC8) set to the
	// current frame; the clock word (+0xCC) is not written.
	UpdateTimer.TimeLeft = 0;
	UpdateTimer.StartTime = Unsorted::CurrentFrame;
}

// gamemd 0x5B3650 MissionClass::Override_Mission(Mission, AbstractClass *, AbstractClass *)
void MissionClass::Override_Mission(Mission mission, AbstractClass *, AbstractClass *)
{
	Mission const current = CurrentMission;
	// The same exceptions as QueueMission: a waiting object is not told to
	// guard, a selling object takes nothing.
	if ((current == Mission::Wait && mission == Mission::Guard) || current == Mission::Selling) {
		return;
	}
	if (QueuedMission != Mission::None) {
		// The queued mission, not the current one, is what the override
		// returns to; the current one is lost.
		CurrentMission = mission;
		SuspendedMission = QueuedMission;
		unknown_bool_B8 = false;
		return;
	}
	SuspendedMission = current;
	CurrentMission = mission;
	unknown_bool_B8 = false;
}

// gamemd 0x5B36B0 MissionClass::Mission_Revert()
bool MissionClass::Mission_Revert()
{
	Mission const suspended = SuspendedMission;
	if (suspended == Mission::None) {
		return false;
	}
	CurrentMission = suspended;
	SuspendedMission = Mission::None;
	unknown_bool_B8 = false;
	return true;
}

// The 28 handlers of MissionClass's own vtable (0x7EDCC0, slots 129 to
// 156) are each `mov eax, 450; ret`: look again in 450 frames.
// gamemd 0x5B2E10 MissionClass::Mission_Sleep()
int MissionClass::Mission_Sleep() { return 450; }
// gamemd 0x5B2E20 MissionClass::Mission_Harmless()
int MissionClass::Mission_Harmless() { return 450; }
// gamemd 0x5B2E30 MissionClass::Mission_Ambush()
int MissionClass::Mission_Ambush() { return 450; }
// gamemd 0x5B2E40 MissionClass::Mission_Attack()
int MissionClass::Mission_Attack() { return 450; }
// gamemd 0x5B2E50 MissionClass::Mission_Capture()
int MissionClass::Mission_Capture() { return 450; }
// gamemd 0x5B2E60 MissionClass::Mission_Eaten()
int MissionClass::Mission_Eaten() { return 450; }
// gamemd 0x5B2E70 MissionClass::Mission_Guard()
int MissionClass::Mission_Guard() { return 450; }
// gamemd 0x5B2E80 MissionClass::Mission_AreaGuard()
int MissionClass::Mission_AreaGuard() { return 450; }
// gamemd 0x5B2E90 MissionClass::Mission_Harvest()
int MissionClass::Mission_Harvest() { return 450; }
// gamemd 0x5B2EA0 MissionClass::Mission_Hunt()
int MissionClass::Mission_Hunt() { return 450; }
// gamemd 0x5B2EB0 MissionClass::Mission_Move()
int MissionClass::Mission_Move() { return 450; }
// gamemd 0x5B2EC0 MissionClass::Mission_Retreat()
int MissionClass::Mission_Retreat() { return 450; }
// gamemd 0x5B2ED0 MissionClass::Mission_Return()
int MissionClass::Mission_Return() { return 450; }
// gamemd 0x5B2EE0 MissionClass::Mission_Stop()
int MissionClass::Mission_Stop() { return 450; }
// gamemd 0x5B2EF0 MissionClass::Mission_Unload()
int MissionClass::Mission_Unload() { return 450; }
// gamemd 0x5B2F00 MissionClass::Mission_Enter()
int MissionClass::Mission_Enter() { return 450; }
// gamemd 0x5B2F10 MissionClass::Mission_Construction()
int MissionClass::Mission_Construction() { return 450; }
// gamemd 0x5B2F20 MissionClass::Mission_Selling()
int MissionClass::Mission_Selling() { return 450; }
// gamemd 0x5B2F30 MissionClass::Mission_Repair()
int MissionClass::Mission_Repair() { return 450; }
// gamemd 0x5B2F40 MissionClass::Mission_Missile()
int MissionClass::Mission_Missile() { return 450; }
// gamemd 0x5B2F50 MissionClass::Mission_Open()
int MissionClass::Mission_Open() { return 450; }
// gamemd 0x5B2F60 MissionClass::Mission_Rescue()
int MissionClass::Mission_Rescue() { return 450; }
// gamemd 0x5B2F70 MissionClass::Mission_Patrol()
int MissionClass::Mission_Patrol() { return 450; }
// gamemd 0x5B2F80 MissionClass::Mission_ParaDropApproach()
int MissionClass::Mission_ParaDropApproach() { return 450; }
// gamemd 0x5B2F90 MissionClass::Mission_ParaDropOverfly()
int MissionClass::Mission_ParaDropOverfly() { return 450; }
// gamemd 0x5B2FA0 MissionClass::Mission_Wait()
int MissionClass::Mission_Wait() { return 450; }
// gamemd 0x5B2FB0 MissionClass::Mission_SpyPlaneApproach()
int MissionClass::Mission_SpyPlaneApproach() { return 450; }
// gamemd 0x5B2FC0 MissionClass::Mission_SpyPlaneOverfly()
int MissionClass::Mission_SpyPlaneOverfly() { return 450; }
