#pragma once

#include "mission/missioncontrolclass.h"
#include "object/objectclass.h"
#include "runtime/timer.h"

// An object that carries out missions: ObjectClass plus the current,
// suspended and queued mission and their timing (YRpp MissionClass.h), 0xD4
// bytes in the executable. The vtable (0x7EDCC0, 157 slots) adds 35 to
// ObjectClass's 122, all declared here: the mission queue (slots 122 to
// 128) and the 28 Mission_* handlers (slots 129 to 156), each of which
// answers the number of frames to wait before the mission is looked at
// again; every MissionClass handler answers 450 (the derived classes
// override the ones they carry out).
class MissionClass : public ObjectClass
{
public:
	// No mission current, suspended or queued; the update timer started at
	// the current frame with nothing left.
	MissionClass();

	// The deleting destructor's body: ObjectClass's destructor.
	~MissionClass() override;

	// The save image (AbstractClass::Pack_Image): ObjectClass's part, then
	// the mission fields +0xAC .. +0xD3 at their offsets (the bool as one
	// byte, UpdateTimer as its three words). Unpack_Image takes them back.
	// Nothing past ObjectClass's part for a class whose Size() is under
	// 0xD4.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 13's override: ObjectClass's part, then CurrentMission,
	// SuspendedMission, QueuedMission, MissionStatus, the frames left on
	// UpdateTimer and CurrentMissionStartTime.
	void ComputeCRC(CRCEngine & crc) const override;

	// ObjectClass::Update, then, for an object alive (IsAlive) and with
	// health left, once UpdateTimer has run out: the handler of
	// CurrentMission (slots 129 to 156) is run and UpdateTimer restarted
	// with the delay it answers. QMove, AttackMove and any value outside
	// 0 .. 31 (None included) run Mission_Sleep, Sticky runs Mission_Guard
	// and Sabotage Mission_Capture.
	void Update() override;

	// Slot 97 (+0x184). MissionClass's entry answers CurrentMission, or
	// QueuedMission while there is no current one.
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

	// Slot 125 (+0x1F4): interrupts the current mission with `mission`,
	// remembering the current one (or the queued one, when there is one)
	// as the suspended mission to go back to. Nothing for a selling object
	// or for a waiting one told to guard. The executable takes three
	// arguments (YRpp: target and destination too); only the mission is
	// read.
	virtual void Override_Mission(Mission mission, AbstractClass * target, AbstractClass * destination);

	// Slot 126 (+0x1F8): goes back to the suspended mission; false when
	// there is none.
	virtual bool Mission_Revert();

	// Slot 127 (+0x1FC): SuspendedMission != None.
	// gamemd 0x5B3A10 MissionClass::MissionIsOverriden() const
	virtual bool MissionIsOverriden() const { return SuspendedMission != Mission::None; }

	// Slot 128 (+0x200): mov al, 1. BuildingClass answers
	// IsReadyToCommence.
	// gamemd 0x4E0140 MissionClass::ReadyToNextMission() const
	virtual bool ReadyToNextMission() const { return true; }

	// Slots 129 to 156 (+0x204 .. +0x270), in vtable order: the handlers
	// of the missions, each answering the delay (frames) until the next
	// look; 450 for every one here.
	virtual int Mission_Sleep();
	virtual int Mission_Harmless();
	virtual int Mission_Ambush();
	virtual int Mission_Attack();
	virtual int Mission_Capture();
	virtual int Mission_Eaten();
	virtual int Mission_Guard();
	virtual int Mission_AreaGuard();
	virtual int Mission_Harvest();
	virtual int Mission_Hunt();
	virtual int Mission_Move();
	virtual int Mission_Retreat();
	virtual int Mission_Return();
	virtual int Mission_Stop();
	virtual int Mission_Unload();
	virtual int Mission_Enter();
	virtual int Mission_Construction();
	virtual int Mission_Selling();
	virtual int Mission_Repair();
	virtual int Mission_Missile();
	virtual int Mission_Open();
	virtual int Mission_Rescue();
	virtual int Mission_Patrol();
	virtual int Mission_ParaDropApproach();
	virtual int Mission_ParaDropOverfly();
	virtual int Mission_Wait();
	virtual int Mission_SpyPlaneApproach();
	virtual int Mission_SpyPlaneOverfly();

	// Whether objects on that mission may be recruited into teams: the
	// mission's Recruitable flag; the no-mission value (-1) always may.
	static bool IsRecruitableMission(Mission mission);

	// (?) The control entry of the current mission: Ghidra's FUN_005B3A00,
	// named by behavior. The index is not checked (None reads before the
	// array).
	MissionControlClass * GetMissionControl() const;
	// (?) UpdateTimer's frames left (CDTimerClass::GetTimeLeft in line,
	// 0x5B3A20; no caller in the executable). Named by behavior.
	int UpdateTimeLeft() const;

	Mission CurrentMission = Mission::None;    // +0xAC
	Mission SuspendedMission = Mission::None;  // +0xB0
	Mission QueuedMission = Mission::None;     // +0xB4
	bool unknown_bool_B8 = false;              // +0xB8  YRpp's name
	int MissionStatus = 0;                     // +0xBC
	int CurrentMissionStartTime = 0;           // +0xC0  frame
	int MissionAccumulateTime = 0;             // +0xC4
	CDTimerClass UpdateTimer;                  // +0xC8
};
