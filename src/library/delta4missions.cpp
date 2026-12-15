// Library Delta 4 (Phobos 0.4): campaign missions' par times and default
// loading screens from missionmd.ini (docs/LIBRARIES.md "Delta 4");
// delta4.h.
//
// The map's missionmd.ini section: Ranking.ParTimeEasy=,
// Ranking.ParTimeMedium=, Ranking.ParTimeHard= (hh:mm:ss) and
// Ranking.UnderParTitle=, Ranking.UnderParMessage=, Ranking.OverParTitle=,
// Ranking.OverParMessage= (CSF labels), each over the map's own [Ranking]
// key. gamemd reads the entry (Mission_Entry, after Read_Mission_Entry)
// before [Ranking] (ScenarioClass::Read_Basic), so they are kept until
// Mission_Ranking puts them in after it.
//
// missionmd.ini [Defaults] DefaultLS640BriefLocX=, DefaultLS640BriefLocY=,
// DefaultLS800BriefLocX=, DefaultLS800BriefLocY=, DefaultLS640BkgdName=,
// DefaultLS800BkgdName= and DefaultLS800BkgdPal= (both shapes' palette, as
// LS800BkgdPal= is): a map whose section gives no such key takes the
// default.
//
// RA2MD.INI [Phobos] SaveGameOnScenarioStart= (yes): Start_Save (the main
// loop's first campaign frame) answers whether gamemd's save is made.

#include "library/delta4.h"

#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "scenario/scenarioclass.h"

#include <cstring>
#include <string>

namespace Library {
namespace Delta4 {

namespace {

char const * const TimeKeys[3] = {"Ranking.ParTimeEasy", "Ranking.ParTimeMedium", "Ranking.ParTimeHard"};
char const * const TextKeys[4] = {"Ranking.UnderParTitle", "Ranking.UnderParMessage", "Ranking.OverParTitle",
	"Ranking.OverParMessage"};

struct Ranking
{
	bool Kept = false;
	bool HasTime[3] = {};
	int Times[3] = {};
	bool HasText[4] = {};
	std::string Texts[4];
};

Ranking ranking;

template <std::size_t Size>
void Put(char (&field)[Size], std::string const & text)
{
	std::strncpy(field, text.c_str(), Size - 1);
	field[Size - 1] = '\0';
}

void Default_Number(INIClass & mission, char const * section, char const * key, char const * fallback, int & field)
{
	if (!mission.Exists(section, key) && mission.Exists("Defaults", fallback)) {
		field = mission.ReadInteger("Defaults", fallback, field);
	}
}

template <std::size_t Size>
void Default_Name(INIClass & mission, char const * section, char const * key, char const * fallback, char (&field)[Size])
{
	if (!mission.Exists(section, key) && mission.Exists("Defaults", fallback)) {
		mission.ReadString("Defaults", fallback, "", field, Size);
	}
}

} // namespace

void Mission_Entry(ScenarioClass * scenario, INIClass * mission)
{
	ranking = Ranking{};
	if (!In_Series() || scenario == nullptr || mission == nullptr) {
		return;
	}
	char const * const section = scenario->FileName;
	Read_Briefing_Mission(mission, section); // delta4briefing.cpp
	for (int i = 0; i < 3; ++i) {
		if (mission->Exists(section, TimeKeys[i])) {
			ranking.HasTime[i] = true;
			ranking.Times[i] = mission->ReadTime(section, TimeKeys[i], 0);
			ranking.Kept = true;
		}
	}
	for (int i = 0; i < 4; ++i) {
		if (mission->Exists(section, TextKeys[i])) {
			char text[0x20] = {};
			mission->ReadString(section, TextKeys[i], "", text, sizeof(text));
			ranking.HasText[i] = true;
			ranking.Texts[i] = text;
			ranking.Kept = true;
		}
	}
	Default_Number(*mission, section, "LS640BriefLocX", "DefaultLS640BriefLocX", scenario->LS640BriefLocX);
	Default_Number(*mission, section, "LS640BriefLocY", "DefaultLS640BriefLocY", scenario->LS640BriefLocY);
	Default_Number(*mission, section, "LS800BriefLocX", "DefaultLS800BriefLocX", scenario->LS800BriefLocX);
	Default_Number(*mission, section, "LS800BriefLocY", "DefaultLS800BriefLocY", scenario->LS800BriefLocY);
	Default_Name(*mission, section, "LS640BkgdName", "DefaultLS640BkgdName", scenario->LS640BkgdName);
	Default_Name(*mission, section, "LS800BkgdName", "DefaultLS800BkgdName", scenario->LS800BkgdName);
	Default_Name(*mission, section, "LS800BkgdPal", "DefaultLS800BkgdPal", scenario->LS800BkgdPal);
}

void Mission_Ranking(ScenarioClass * scenario)
{
	if (!In_Series() || scenario == nullptr || !ranking.Kept) {
		return;
	}
	int * const times[3] = {&scenario->ParTimeEasy, &scenario->ParTimeMedium, &scenario->ParTimeDifficult};
	for (int i = 0; i < 3; ++i) {
		if (ranking.HasTime[i]) {
			*times[i] = ranking.Times[i];
		}
	}
	if (ranking.HasText[0]) {
		Put(scenario->UnderParTitle, ranking.Texts[0]);
	}
	if (ranking.HasText[1]) {
		Put(scenario->UnderParMessage, ranking.Texts[1]);
	}
	if (ranking.HasText[2]) {
		Put(scenario->OverParTitle, ranking.Texts[2]);
	}
	if (ranking.HasText[3]) {
		Put(scenario->OverParMessage, ranking.Texts[3]);
	}
	ranking = Ranking{};
}

bool Start_Save()
{
	return !In_Series() || CCINIClass::INI_RA2MD.ReadBool("Phobos", "SaveGameOnScenarioStart", true);
}

void Reset_Missions()
{
	ranking = Ranking{};
}

} // namespace Delta4
} // namespace Library
