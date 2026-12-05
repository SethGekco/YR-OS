#include "mission/missionclass.h"

#include "game/globals.h"
#include "runtime/crc.h"
#include "trigger/triggerimage.h"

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

// gamemd 0x5B3A20 MissionClass::UpdateTimeLeft() const (?)
int MissionClass::UpdateTimeLeft() const
{
	return UpdateTimer.GetTimeLeft(); // +0xC8 StartTime, +0xD0 TimeLeft; 0xA8ED84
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

// gamemd 0x5B3A60 MissionClass::~MissionClass() (deleting)
MissionClass::~MissionClass()
{
	// The vtables are set back to MissionClass's, then ObjectClass's
	// destructor (0x5F3B80) runs; the memory is freed with flag 1.
}

// gamemd 0x5B3970 MissionClass::ComputeCRC(CRCEngine &) const
void MissionClass::ComputeCRC(CRCEngine & crc) const
{
	ObjectClass::ComputeCRC(crc); // 0x5F6250
	crc(static_cast<int>(CurrentMission));   // +0xAC
	crc(static_cast<int>(SuspendedMission)); // +0xB0
	crc(static_cast<int>(QueuedMission));    // +0xB4
	crc(MissionStatus);                      // +0xBC
	// CDTimerClass::GetTimeLeft inlined (+0xC8 StartTime, +0xD0 TimeLeft).
	int left = UpdateTimer.TimeLeft;
	if (UpdateTimer.StartTime != -1) {
		int const elapsed = Unsorted::CurrentFrame - UpdateTimer.StartTime;
		left = elapsed < left ? left - elapsed : 0;
	}
	crc(left);
	crc(CurrentMissionStartTime); // +0xC0
}

// gamemd 0x5B3060 MissionClass::Update()
void MissionClass::Update()
{
	ObjectClass::Update(); // 0x5F3E70
	if (!IsAlive) { // +0x90
		return;
	}
	// CDTimerClass::GetTimeLeft inlined: on to the handler once the
	// frames have run out.
	if (UpdateTimer.StartTime != -1) { // +0xC8
		int const elapsed = Unsorted::CurrentFrame - UpdateTimer.StartTime;
		if (elapsed < UpdateTimer.TimeLeft) {
			return;
		}
	} else if (UpdateTimer.TimeLeft != 0) {
		return;
	}
	if (Health <= 0) { // +0x6C
		return;
	}
	int delay = 0;
	switch (CurrentMission) { // +0xAC; the jump table at 0x5B34E8
	case Mission::Sleep: delay = Mission_Sleep(); break;
	case Mission::Attack: delay = Mission_Attack(); break;
	case Mission::Move: delay = Mission_Move(); break;
	case Mission::Retreat: delay = Mission_Retreat(); break;
	case Mission::Guard:
	case Mission::Sticky: delay = Mission_Guard(); break;
	case Mission::Enter: delay = Mission_Enter(); break;
	case Mission::Capture:
	case Mission::Sabotage: delay = Mission_Capture(); break;
	case Mission::Eaten: delay = Mission_Eaten(); break;
	case Mission::Harvest: delay = Mission_Harvest(); break;
	case Mission::Area_Guard: delay = Mission_AreaGuard(); break;
	case Mission::Return: delay = Mission_Return(); break;
	case Mission::Stop: delay = Mission_Stop(); break;
	case Mission::Ambush: delay = Mission_Ambush(); break;
	case Mission::Hunt: delay = Mission_Hunt(); break;
	case Mission::Unload: delay = Mission_Unload(); break;
	case Mission::Construction: delay = Mission_Construction(); break;
	case Mission::Selling: delay = Mission_Selling(); break;
	case Mission::Repair: delay = Mission_Repair(); break;
	case Mission::Rescue: delay = Mission_Rescue(); break;
	case Mission::Missile: delay = Mission_Missile(); break;
	case Mission::Harmless: delay = Mission_Harmless(); break;
	case Mission::Open: delay = Mission_Open(); break;
	case Mission::Patrol: delay = Mission_Patrol(); break;
	case Mission::ParadropApproach: delay = Mission_ParaDropApproach(); break;
	case Mission::ParadropOverfly: delay = Mission_ParaDropOverfly(); break;
	case Mission::Wait: delay = Mission_Wait(); break;
	case Mission::SpyplaneApproach: delay = Mission_SpyPlaneApproach(); break;
	case Mission::SpyplaneOverfly: delay = Mission_SpyPlaneOverfly(); break;
	default: // QMove, AttackMove, None and anything above 31
		delay = Mission_Sleep();
		break;
	}
	// The timer is assigned from a temporary whose clock word is an
	// uninitialized stack word in the original; here the word is left as
	// it is.
	UpdateTimer.StartTime = Unsorted::CurrentFrame;
	UpdateTimer.TimeLeft = delay;
}

void MissionClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	ObjectClass::Pack_Image(image);
	if (Size() < 0xD4) {
		return;
	}
	Put32(image, 0xAC, static_cast<unsigned>(static_cast<int>(CurrentMission)));
	Put32(image, 0xB0, static_cast<unsigned>(static_cast<int>(SuspendedMission)));
	Put32(image, 0xB4, static_cast<unsigned>(static_cast<int>(QueuedMission)));
	image[0xB8] = unknown_bool_B8 ? 1 : 0;
	Put32(image, 0xBC, static_cast<unsigned>(MissionStatus));
	Put32(image, 0xC0, static_cast<unsigned>(CurrentMissionStartTime));
	Put32(image, 0xC4, static_cast<unsigned>(MissionAccumulateTime));
	Put32(image, 0xC8, static_cast<unsigned>(UpdateTimer.StartTime));
	Put32(image, 0xCC, static_cast<unsigned>(UpdateTimer.Clock));
	Put32(image, 0xD0, static_cast<unsigned>(UpdateTimer.TimeLeft));
}

void MissionClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	ObjectClass::Unpack_Image(image);
	if (Size() < 0xD4) {
		return;
	}
	CurrentMission = static_cast<Mission>(static_cast<int>(Get32(image, 0xAC)));
	SuspendedMission = static_cast<Mission>(static_cast<int>(Get32(image, 0xB0)));
	QueuedMission = static_cast<Mission>(static_cast<int>(Get32(image, 0xB4)));
	unknown_bool_B8 = image[0xB8] != 0;
	MissionStatus = static_cast<int>(Get32(image, 0xBC));
	CurrentMissionStartTime = static_cast<int>(Get32(image, 0xC0));
	MissionAccumulateTime = static_cast<int>(Get32(image, 0xC4));
	UpdateTimer.StartTime = static_cast<int>(Get32(image, 0xC8));
	UpdateTimer.Clock = static_cast<int>(Get32(image, 0xCC));
	UpdateTimer.TimeLeft = static_cast<int>(Get32(image, 0xD0));
}
