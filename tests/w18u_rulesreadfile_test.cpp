// RulesClass::Read_File (wave 18b, upper range): the whole rules file
// read into the rules: the inlined [ColorAdd] and type lists (a country,
// a warhead, a terrain type made), the three difficulties, and the answer
// (the advanced command bar's: the single-player section in a campaign or
// a skirmish, the multiplayer one in a LAN game). The readers it calls
// are converted and pinned by their own tests; these few effects show
// that each is reached with the file. Expected values by hand from the
// pseudocode and the disassembly.
// VERIFIES 0x668BF0
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "session/sessionclass.h"
#include "terraintype/terraintypeclass.h"
#include "types/warheadtypeclass.h"
#include "ui/shapebuttonclass.h"
#include "w12a_typerules.h"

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

void TestReadFile()
{
	RulesClass & rules = *RulesClass::Instance;
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Campaign);

	CCINIClass ini;
	ini.WriteString("ColorAdd", "First", "10,20,30");
	ini.WriteString("ColorAdd", "Second", "40,50,60");
	ini.WriteString("Countries", "0", "W18UCOUNTRY");
	ini.WriteString("Warheads", "0", "W18UWARHEAD");
	ini.WriteString("TerrainTypes", "0", "W18UTREE");
	ini.WriteString("Easy", "FirePower", "2.0");
	ini.WriteString("Normal", "Cost", "1.5");
	ini.WriteString("Difficult", "Armor", "0.5");
	ini.WriteString("AdvancedCommandBar", "Unused", "1");
	rules.ColorAdd[1] = ColorStruct{};
	rules.ColorAdd[2] = ColorStruct{7, 7, 7};
	for (int & slot : ShapeButtonClass::ButtonSlots) {
		slot = 3;
	}

	Check("campaign: the single-player command bar's answer", rules.Read_File(&ini));
	Check("command bar: its slots emptied", ShapeButtonClass::ButtonSlots[0] == -1);
	Check("color add: in key order", rules.ColorAdd[0].R == 10 && rules.ColorAdd[0].G == 20 && rules.ColorAdd[0].B == 30
		&& rules.ColorAdd[1].R == 40 && rules.ColorAdd[1].B == 60);
	Check("color add: the entries after the keys kept", rules.ColorAdd[2].R == 7 && rules.ColorAdd[2].B == 7);
	Check("countries: made", HouseTypeClass::FindIndexOfName("W18UCOUNTRY") >= 0);
	if (GameNewWorks<WarheadTypeClass>) {
		Check("warheads: made", WarheadTypeClass::Find("W18UWARHEAD") != nullptr);
	}
	if (GameNewWorks<TerrainTypeClass>) {
		Check("terrain types: made", TerrainTypeClass::FindOrAllocate("W18UTREE") != nullptr
			&& TerrainTypeClass::Array.Count > 0);
	}
	Check("difficulties: easy", rules.Difficulties[0].FirepowerBias == 2.0 && rules.Difficulties[0].ArmorBias == 1.0);
	Check("difficulties: normal", rules.Difficulties[1].CostBias == 1.5);
	Check("difficulties: difficult", rules.Difficulties[2].ArmorBias == 0.5 && rules.Difficulties[2].FirepowerBias == 1.0);

	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Skirmish);
	Check("skirmish: the single-player command bar too", rules.Read_File(&ini));
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::LAN);
	Check("LAN: the multiplayer command bar (missing here)", !rules.Read_File(&ini));
	ini.WriteString("MultiplayerAdvancedCommandBar", "Unused", "1");
	Check("LAN: ... and present", rules.Read_File(&ini));
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Campaign);
}

} // namespace

int main()
{
	RulesToTheEnd(); // the types made here die announcing themselves to the rules
	TestReadFile();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
