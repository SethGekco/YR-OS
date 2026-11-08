#include "mission/missionclass.h"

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
