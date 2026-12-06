// The scenario reader's body (ScenarioClass::ReadScenarioINI 0x686B20;
// wave 27, w27b24), called directly in a skirmish (GameMode 5) on the
// loader world of tests/w20m_loader.h, which reaches it as far as
// Game::Prepare_Side_Mixfiles: there is no SIDEC*.MIX here, so the side's
// files are not ready and the reader leaves with false. Expected values by
// hand from the disassembly of what it does before that:
// - ScenarioInit (0xA8E7AC) counted up, and down again on the way out;
// - outside a campaign one pass, with Clear_Scenario first (the tactical
//   view deleted: a new one, 0xE18 bytes, is made after the pass and given
//   DSurface::ViewBounds);
// - Difficulty1 (+0x60C) the session's AIDifficulty, Difficulty2 2 less
//   it; bit 0x1000 (fog of war) of the scenario's and EventClass's
//   SpecialFlags the low bit of Config.FogOfWar, the other bits kept;
// - InitTime (+0x359C) [Basic] InitTime, 10000 without it;
// - [Waypoints] read (ReadWaypoints); [Map] Size (default 1, 1, 50, 50)
//   for the empty map (CreateEmptyMap), [Map] LocalSize for the visible
//   rectangle (the map's own as the default; neither default is tried);
// - [Map] Theater (0 by default) into Theater (+0x1258);
// - the first 50 keys of the rules' [VariableNames] (each key's atoi the
//   index) read into the global variables' names (0x28 characters);
// - the map INI read by the rules (RulesClass::Read_File); NetQueue's
//   SyncKey 0;
// - PlayerSideIndex (+0x34B8) the SideIndex of the first lobby node's
//   country (-3 counts as 0).
// Not reached here (UNPINNED in the report): the campaign's two passes
// with the mission INI (MISSIONMD.INI and <map>.INI files), the side's
// mix files and everything after them (Read_Basic, the alliances and
// Read_Remaining: the map's sections, houses, triggers and objects).
// VERIFIES 0x686B20
#include "w20m_loader.h"
#include "w25f_mapbuffers.h"

#include "event/eventclass.h"
#include "event/netqueue.h"
#include "game/globals.h"
#include "rules/rulesclass.h"

#include <csignal>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <unistd.h>

namespace {

using W20m::Check;
using W20m::CheckIs;

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

void Watchdog(int)
{
	std::printf("FAIL watchdog: the test hung\n");
	std::_Exit(1);
}

struct Result
{
	bool Answer = true;
	int InitDelta = 0;
};

Result Read(CCINIClass & ini)
{
	W20m::PrepareCountries();
	ScenarioClass::Instance->unknown_3598 = 1; // the session's progress, not the screen's
	int const init = Unsorted::ScenarioInit;
	Result result;
	result.Answer = ScenarioClass::ReadScenarioINI(ini, false);
	result.InitDelta = Unsorted::ScenarioInit - init;
	return result;
}

void TestSkirmish(W20m::Loader & loader)
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 5;
	session.Config.AIDifficulty = 2;
	session.Config.FogOfWar = true;
	loader.Player.Country = 0;
	ScenarioClass::Instance->IsRandom = false;
	EventClass::SpecialFlags = 0x21;
	NetQueue::SyncKey = 99;
	loader.RulesIni.WriteString("VariableNames", "0", "Alpha");
	loader.RulesIni.WriteString("VariableNames", "7", "Seventh variable");
	loader.RulesIni.WriteString("VariableNames", "12", "");
	DSurface::ViewBounds = RectangleStruct{0, 0, 480, 400};

	CCINIClass ini;
	ini.WriteString("Basic", "InitTime", "4321");
	ini.WriteString("Map", "Size", "0,0,40,30");
	ini.WriteString("Map", "LocalSize", "2,4,36,20");
	ini.WriteString("Map", "Theater", "TEMPERATE");
	ini.WriteString("Waypoints", "20", "12010"); // y 12, x 10
	TacticalClass * const oldView = TacticalClass::Instance;
	// The heap may hand the freed view's block straight back (Windows'
	// does): a mark in the old view tells a newly built one apart.
	if (oldView != nullptr) {
		oldView->LastAIFrame = 0x5A5A;
	}
	std::strcpy(ScenarioClass::Instance->GlobalVariables[7].Name, "old");

	Result const result = Read(ini);
	ScenarioClass const & scenario = *ScenarioClass::Instance;
	Check("skirmish: false (the side's mix files are missing)", !result.Answer);
	CheckIs("skirmish: ScenarioInit counted back", result.InitDelta, 0);
	Check("skirmish: a new tactical view", TacticalClass::Instance != nullptr
		&& (TacticalClass::Instance != oldView || TacticalClass::Instance->LastAIFrame == -1));
	CheckIs("skirmish: Difficulty1 the AI's", scenario.Difficulty1, 2);
	CheckIs("skirmish: Difficulty2 2 less", scenario.Difficulty2, 0);
	Check("skirmish: fog of war set in both flags", (scenario.SpecialFlags & 0x1000) != 0
		&& EventClass::SpecialFlags == 0x1021);
	CheckIs("skirmish: InitTime", scenario.InitTime, 4321);
	Check("skirmish: waypoint 20 read", scenario.Waypoints[20].X == 10 && scenario.Waypoints[20].Y == 12);
	Check("skirmish: the map's size", Same(MapClass::Instance.MapRect, RectangleStruct{0, 0, 40, 30}));
	Check("skirmish: the visible rectangle", Same(MapClass::Instance.VisibleRect, RectangleStruct{2, 4, 36, 20}));
	CheckIs("skirmish: temperate", scenario.Theater, 0);
	Check("skirmish: variable names", std::strcmp(scenario.GlobalVariables[0].Name, "Alpha") == 0
		&& std::strcmp(scenario.GlobalVariables[7].Name, "Seventh variable") == 0
		&& scenario.GlobalVariables[12].Name[0] == '\0');
	CheckIs("skirmish: SyncKey 0", NetQueue::SyncKey, 0);
	CheckIs("skirmish: the player's side, the first node's country's",
		scenario.PlayerSideIndex, HouseTypeClass::ArrayItems[0]->SideIndex);

	// No fog, no InitTime: 10000; difficulty 0 gives 2; the other bits of
	// the flags kept, bit 0x1000 cleared. (The default size, 1, 1, 50, 50,
	// is not tried: the start cells' search (StartingCells) finds no ground
	// in that map's view here and draws on for ever.)
	session.Config.AIDifficulty = 0;
	session.Config.FogOfWar = false;
	EventClass::SpecialFlags = 0x1021;
	loader.Player.Country = -3; // counts as country 0
	CCINIClass bare;
	bare.WriteString("Map", "Size", "0,0,44,34");
	bare.WriteString("Map", "LocalSize", "2,5,40,22");
	Result const second = Read(bare);
	ScenarioClass const & again = *ScenarioClass::Instance;
	Check("bare: false", !second.Answer && second.InitDelta == 0);
	Check("bare: difficulties 0 and 2", again.Difficulty1 == 0 && again.Difficulty2 == 2);
	Check("bare: fog cleared, the rest kept", (again.SpecialFlags & 0x1000) == 0 && EventClass::SpecialFlags == 0x21);
	CheckIs("bare: InitTime 10000", again.InitTime, 10000);
	Check("bare: Size", Same(MapClass::Instance.MapRect, RectangleStruct{0, 0, 44, 34}));
	Check("bare: LocalSize", Same(MapClass::Instance.VisibleRect, RectangleStruct{2, 5, 40, 22}));
	CheckIs("bare: country -3 as 0", again.PlayerSideIndex, HouseTypeClass::ArrayItems[0]->SideIndex);
	loader.Player.Country = 0;
}

} // namespace

int main()
{
	// The archives' CD check (CD::ForceAvailable) asks for no disc, as
	// Bootstrap has it for the game's own archives.
	Game::RequiredCD = -2;
	std::signal(SIGALRM, &Watchdog);
	alarm(300);
	std::filesystem::path const home = std::filesystem::current_path();
	std::filesystem::path const own = home / "w27b24_readscenarioini.dir";
	std::filesystem::create_directories(own);
	std::filesystem::current_path(own);
	W20m::WriteGeneratorRules();
	static W20m::Loader loader;

	TestSkirmish(loader);

	std::filesystem::current_path(home);
	std::error_code ignored;
	std::filesystem::remove_all(own, ignored);
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w27b24_readscenarioini: all passed\n");
	return 0;
}
