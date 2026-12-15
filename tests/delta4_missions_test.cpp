// Library Delta 4 (Phobos 0.4): a campaign map's missionmd.ini section
// Ranking.ParTime*= and Ranking.*Par*= over its own [Ranking]
// (Mission_Entry keeps them, ScenarioClass::Read_Basic puts them in after
// [Ranking]), missionmd.ini [Defaults] DefaultLS*= for a section
// without the loading screen's keys, and RA2MD.INI
// SaveGameOnScenarioStart=. Read_Scenario's call of
// Mission_Entry, after its Read_Mission_Entry, is checked by the code
// review.

#include "w10a_world.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();
	ScenarioClass & scenario = *ScenarioClass::Instance;
	SessionClass::Instance.GameMode = 0;
	HouseTypeClass country;
	HouseClass house;
	house.Type = &country;
	HouseClass * items[1] = {&house};
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::ArrayItems = items;
	HouseClass::ArrayCount = 1;
	int const savedFormat = ScenarioClass::NewINIFormat;
	std::strcpy(scenario.FileName, "D4MIS01.MAP");

	CCINIClass map;
	map.WriteString("Ranking", "ParTimeEasy", "00:10:00");
	map.WriteString("Ranking", "ParTimeHard", "00:20:00");
	map.WriteString("Ranking", "UnderParTitle", "MAP:Under");
	map.WriteString("Ranking", "OverParMessage", "MAP:OverMsg");
	CCINIClass mission;
	mission.WriteString("D4MIS01.MAP", "Ranking.ParTimeEasy", "01:02:03");
	mission.WriteString("D4MIS01.MAP", "Ranking.ParTimeMedium", "00:05:00");
	mission.WriteString("D4MIS01.MAP", "Ranking.OverParTitle", "MIS:OverTitle");
	mission.WriteString("D4MIS01.MAP", "Ranking.OverParMessage", "MIS:OverMsg");
	mission.WriteString("D4MIS01.MAP", "LS640BriefLocX", "11");
	mission.WriteString("D4MIS01.MAP", "LS800BkgdName", "OWN.SHP");
	mission.WriteString("Defaults", "DefaultLS640BriefLocX", "70");
	mission.WriteString("Defaults", "DefaultLS640BriefLocY", "71");
	mission.WriteString("Defaults", "DefaultLS800BriefLocY", "73");
	mission.WriteString("Defaults", "DefaultLS640BkgdName", "D640.SHP");
	mission.WriteString("Defaults", "DefaultLS800BkgdName", "D800.SHP");
	mission.WriteString("Defaults", "DefaultLS800BkgdPal", "DLS.PAL");

	// What Read_Mission_Entry leaves: the section's own keys read.
	auto const entry = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		scenario.LS640BriefLocX = 11;
		scenario.LS640BriefLocY = 0;
		scenario.LS800BriefLocX = 0;
		scenario.LS800BriefLocY = 0;
		scenario.LS640BkgdName[0] = '\0';
		std::strcpy(scenario.LS800BkgdName, "OWN.SHP");
		scenario.LS800BkgdPal[0] = '\0';
		scenario.ParTimeMedium = 1234;
		Library::Delta4::Mission_Entry(&scenario, &mission);
		scenario.Read_Basic(map);
	};

	entry(Library::Id::Delta3);
	Check("delta3: the map's [Ranking]", scenario.ParTimeEasy == 600 * 60 && scenario.ParTimeMedium == 1234
		&& scenario.ParTimeDifficult == 1200 * 60 && std::strcmp(scenario.OverParTitle, "GUI:NoOverParTitle") == 0
		&& std::strcmp(scenario.OverParMessage, "MAP:OverMsg") == 0);
	Check("delta3: no defaults", scenario.LS640BriefLocY == 0 && scenario.LS640BkgdName[0] == '\0'
		&& scenario.LS800BkgdPal[0] == '\0');

	entry(Library::Id::Delta4);
	Check("par times: missionmd's over the map's", scenario.ParTimeEasy == 3723 * 60 && scenario.ParTimeMedium == 300 * 60);
	Check("par times: the map's where missionmd gives none", scenario.ParTimeDifficult == 1200 * 60);
	Check("labels: missionmd's over the map's", std::strcmp(scenario.OverParTitle, "MIS:OverTitle") == 0
		&& std::strcmp(scenario.OverParMessage, "MIS:OverMsg") == 0);
	Check("labels: the map's where missionmd gives none", std::strcmp(scenario.UnderParTitle, "MAP:Under") == 0
		&& std::strcmp(scenario.UnderParMessage, "GUI:NoUnderParMessage") == 0);
	Check("loading screen: the section's own kept", scenario.LS640BriefLocX == 11
		&& std::strcmp(scenario.LS800BkgdName, "OWN.SHP") == 0);
	Check("loading screen: [Defaults] where the section gives none", scenario.LS640BriefLocY == 71
		&& scenario.LS800BriefLocY == 73 && std::strcmp(scenario.LS640BkgdName, "D640.SHP") == 0
		&& std::strcmp(scenario.LS800BkgdPal, "DLS.PAL") == 0);
	CheckIs("loading screen: no default given, kept", scenario.LS800BriefLocX, 0);

	// Used once: the next map's [Ranking] alone.
	scenario.ParTimeMedium = 1234;
	scenario.Read_Basic(map);
	Check("kept keys used once", scenario.ParTimeEasy == 600 * 60 && scenario.ParTimeMedium == 1234
		&& std::strcmp(scenario.OverParTitle, "GUI:NoOverParTitle") == 0);

	// RA2MD.INI SaveGameOnScenarioStart= (the main loop's first campaign
	// frame asks it; its call is checked by the code review).
	Check("start save: made by default", Library::Delta4::Start_Save());
	CCINIClass::INI_RA2MD.WriteString("Phobos", "SaveGameOnScenarioStart", "no");
	Check("start save: SaveGameOnScenarioStart=no skips it", !Library::Delta4::Start_Save());
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	Check("start save: delta3 makes it", Library::Delta4::Start_Save());
	CCINIClass::INI_RA2MD.WriteString("Phobos", "SaveGameOnScenarioStart", "yes");

	Library::Clear();
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	HouseClass::CurrentPlayer = savedPlayer;
	ScenarioClass::NewINIFormat = savedFormat;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
