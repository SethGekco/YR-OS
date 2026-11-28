#include "mission/missioncontrolclass.h"

#include "ini/cciniclass.h"
#include "text/stricmp.h"

// gamemd 0x4E7CF0 MissionControlClass::Array initializer (?)
// The constructor (0x5B3700) on each of the 32; no exit routine.
MissionControlClass MissionControlClass::Array[MissionControlClass::Count]; // 0xA8E3A8

// The table at 0x816CAC, in Mission order.
char const * const MissionControlClass::Names[MissionControlClass::Count] = {
	"Sleep",
	"Attack",
	"Move",
	"QMove",
	"Retreat",
	"Guard",
	"Sticky",
	"Enter",
	"Capture",
	"Eaten",
	"Harvest",
	"Area Guard",
	"Return",
	"Stop",
	"Ambush",
	"Hunt",
	"Unload",
	"Sabotage",
	"Construction",
	"Selling",
	"Repair",
	"Rescue",
	"Missile",
	"Harmless",
	"Open",
	"Patrol",
	"Paradrop Approach",
	"Paradrop Overfly",
	"Wait",
	"Attack Move",
	"Spyplane Approach",
	"Spyplane Overfly",
};

// gamemd 0x5B3700 MissionControlClass::MissionControlClass()
MissionControlClass::MissionControlClass()
	: ArrayIndex(-1)
	, NoThreat(false)
	, Zombie(false)
	, Recruitable(true)
	, Paralyzed(false)
	, Retaliate(true)
	, Scatter(true)
	, Rate(0.016)    // 0x3F90624DD2F1A9FC
	, AARate(0.016)
{
}

// gamemd 0x5B3740 MissionControlClass::GetName()
char const * MissionControlClass::GetName() const
{
	if (ArrayIndex == -1) {
		return "<none>";
	}
	// The index is not checked against the table.
	return Names[ArrayIndex];
}

// gamemd 0x5B3910 MissionControlClass::FindIndex(const char*)
int MissionControlClass::FindIndex(char const * name)
{
	if (name == nullptr) {
		return -1;
	}
	// The loop runs the pointer to the end of the table (0x816D2C).
	for (int index = 0; index < Count; ++index) {
		if (Game_stricmp(Names[index], name) == 0) {
			return index;
		}
	}
	return -1;
}

// gamemd 0x5B3760 MissionControlClass::LoadFromINI(CCINIClass*)
bool MissionControlClass::LoadFromINI(CCINIClass * ini)
{
	ini->Reset();
	// The name is recomputed before every read in the original (GetName
	// inlined each time); it cannot change in between.
	char const * section = GetName();
	if (ini->GetSection(section) == nullptr) {
		return false;
	}
	NoThreat = ini->ReadBool(section, "NoThreat", NoThreat);
	Zombie = ini->ReadBool(section, "Zombie", Zombie);
	Recruitable = ini->ReadBool(section, "Recruitable", Recruitable);
	Paralyzed = ini->ReadBool(section, "Paralyzed", Paralyzed);
	Retaliate = ini->ReadBool(section, "Retaliate", Retaliate);
	Scatter = ini->ReadBool(section, "Scatter", Scatter);
	Rate = ini->ReadDouble(section, "Rate", Rate);
	AARate = ini->ReadDouble(section, "AARate", 0.0);
	// The x87 compare: equal (not less, not unordered) copies Rate.
	if (AARate == 0.0) {
		AARate = Rate;
	}
	return true;
}

// gamemd 0x5B3950 MissionControlClass::GetNameOf(Mission) (?)
char const * MissionControlClass::GetNameOf(Mission mission)
{
	// The name table at 0x816CAC indexed without a bounds check; -1 gives
	// the "<none>" string at 0x817474.
	if (mission == Mission::None) {
		return "<none>";
	}
	return Names[static_cast<int>(mission)];
}
