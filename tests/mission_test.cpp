// VERIFIES 0x5B3700 (MissionControlClass::MissionControlClass)
// VERIFIES 0x5B3740 (MissionControlClass::GetName)
// VERIFIES 0x5B3910 (MissionControlClass::FindIndex)
// VERIFIES 0x5B3760 (MissionControlClass::LoadFromINI)
// VERIFIES 0x5B36E0 (MissionClass::IsRecruitableMission)
// VERIFIES 0x5B3A00 (MissionClass::GetMissionControl)
// Expected values worked out by hand from the pseudocode; the INI is built
// in memory with INIClass::WriteString.
#include "mission/missionclass.h"
#include "fakes.h"
#include "mission/missioncontrolclass.h"
#include "game/globals.h"

#include "ini/cciniclass.h"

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

class Thing : public FakeMission
{
public:
	AbstractType WhatAmI() const override { return AbstractType::Unit; }
	HouseClass * GetOwningHouse() const override { return nullptr; }
	ObjectTypeClass * GetType() const override { return nullptr; }
};

} // namespace

int main()
{
	MissionControlClass fresh;
	Check("defaults", fresh.ArrayIndex == -1 && !fresh.NoThreat && !fresh.Zombie && fresh.Recruitable
		&& !fresh.Paralyzed && fresh.Retaliate && fresh.Scatter && fresh.Rate == 0.016 && fresh.AARate == 0.016);
	Check("name while unassigned", std::strcmp(fresh.GetName(), "<none>") == 0);
	fresh.ArrayIndex = 5;
	Check("name Guard", std::strcmp(fresh.GetName(), "Guard") == 0);
	fresh.ArrayIndex = 31;
	Check("name last", std::strcmp(fresh.GetName(), "Spyplane Overfly") == 0);

	Check("find Sleep", MissionControlClass::FindIndex("Sleep") == 0);
	Check("find ignores case", MissionControlClass::FindIndex("area guard") == 11);
	Check("find last", MissionControlClass::FindIndex("Spyplane Overfly") == 31);
	Check("find missing", MissionControlClass::FindIndex("Loiter") == -1);
	Check("find null", MissionControlClass::FindIndex(nullptr) == -1);

	// LoadFromINI: flags default to the current values, AARate copies Rate
	// when it reads as zero.
	CCINIClass ini;
	ini.WriteString("Guard", "NoThreat", "yes");
	ini.WriteString("Guard", "Recruitable", "no");
	ini.WriteString("Guard", "Rate", "0.5");
	ini.WriteString("Hunt", "AARate", "0.25");
	ini.WriteString("Hunt", "Zombie", "true");
	MissionControlClass guard;
	guard.ArrayIndex = 5;
	Check("load Guard", guard.LoadFromINI(&ini));
	Check("Guard flags", guard.NoThreat && !guard.Recruitable && !guard.Zombie && !guard.Paralyzed && guard.Retaliate && guard.Scatter);
	Check("Guard rate", guard.Rate == 0.5 && guard.AARate == 0.5);
	MissionControlClass hunt;
	hunt.ArrayIndex = 15;
	Check("load Hunt", hunt.LoadFromINI(&ini));
	Check("Hunt rates", hunt.Rate == 0.016 && hunt.AARate == 0.25 && hunt.Zombie);
	MissionControlClass sleep;
	sleep.ArrayIndex = 0;
	Check("load without a section", !sleep.LoadFromINI(&ini) && sleep.Rate == 0.016);
	Check("load resets the section cache", ini.CurrentSectionName == nullptr || ini.CurrentSection != nullptr);

	// IsRecruitableMission reads the static table.
	Check("none is recruitable", MissionClass::IsRecruitableMission(Mission::None));
	MissionControlClass::Array[3].Recruitable = false;
	Check("QMove not recruitable", !MissionClass::IsRecruitableMission(Mission::QMove));
	Check("Move recruitable", MissionClass::IsRecruitableMission(Mission::Move));
	MissionControlClass::Array[3].Recruitable = true;

	Thing thing;
	// The constructor (0x5B2DA0, wave 4c) starts the update timer at the
	// current frame.
	Check("mission defaults", thing.CurrentMission == Mission::None && thing.SuspendedMission == Mission::None
		&& thing.QueuedMission == Mission::None && thing.UpdateTimer.StartTime == Unsorted::CurrentFrame);
	thing.CurrentMission = Mission::Guard;
	Check("mission control of Guard", thing.GetMissionControl() == &MissionControlClass::Array[5]);
	thing.CurrentMission = Mission::Sleep;
	Check("mission control of Sleep", thing.GetMissionControl() == MissionControlClass::Array);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
