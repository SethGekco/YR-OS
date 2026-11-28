// VERIFIES 0x6C8E80
// (Wave 24a: the campaign score screen, ScoreClass::Presentation, seen by
// its dialog template 0x103; the credits, Show_Who_Was_Responsible
// 0x4C3E30, by DSurface::Temp becoming the alternate surface: no
// CREDITSMD.TXT here. Both are pinned by their own tests.)
// VERIFIES 0x685670
// VERIFIES 0x685DC0
//
// Wave 23a (foundation, fork P2): Do_Win and Do_Lose. Expected values by
// hand from the disassembly of 0x685670 and 0x685DC0: the mouse calls in
// order (slot 16 on DSurface::Hidden, ReleaseMouse, HideCursor; ShowCursor
// on each way out, around the map selection), the elapsed timer stopped,
// the paused volume set to 0x4000, the score words zeroed before the
// multiplayer score screen, ScoreColumn held at 3, unknown_2344 counted
// only when no recording plays back, slot 41 given 1 by Do_Win and 0 by
// Do_Lose, the Internet away flag up during the score screen and down
// after, the campaign's early ends (no protected data, OneTimeOnly,
// EndOfGame), SkipMapSelect taking AltNextScenario when global variable 1
// is set, and the carried-over state captured and TechLevel counted up
// once the next mission is chosen. The protected data is spoiled after
// the mission choice (at the input flush that follows it) so that the run
// ends before the next scenario would start. Since wave 23b the mission
// choice (MapSelect::Next_Mission 0x5ADE20, Map_Selection 0x5ADD10) and
// the multiplayer score screen (MPScore::Presentation 0x5C9720) run for
// real: the choice from MAPSELMD.INI in the test's own directory, the
// score screen seen by its dialog's template asked for (0x108; none, so
// it ends at once) and its art let go.
//
// Not pinned: the scenario start and what follows it (a real scenario
// load), the co-operative network restart, Do_Lose's campaign way (the
// dialog frame draws on real surfaces), the video mode change (both sizes
// are kept from differing) and the announcer wait (no sound runs).
#include "fakes.h"
#include "w15a_peek.h"

#include "audio/volumestruct.h"
#include "copyprotection/copyprotection.h"
#include "display/displayclass.h"
#include "ego/egoclass.h"
#include "evade/evadeclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "graphics/surface.h"
#include "shell/msfont.h"
#include "side/sideclass.h"
#include "platform/windowops.h"
#include "ui/ownerdraw.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "mpgamemode/mpscore.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "runtime/systemtimer.h"
#include "scenario/scenarioclass.h"
#include "scenario/scenarioend.h"
#include "session/sessionclass.h"
#include "session/wolaway.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdio>
#include <cstring>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The mouse's calls as letters: F slot 16, R ReleaseMouse, H HideCursor,
// S ShowCursor (SetCursor from the map is not logged).
struct Mouse : WWMouseClass
{
	std::string log;
	Surface * surface = nullptr;
	bool alternate = true;

	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void HideCursor() override { log += 'H'; }
	void ShowCursor() override { log += 'S'; }
	void ReleaseMouse() override { log += 'R'; }
	void func_40(Surface * s, bool alt) override
	{
		log += 'F';
		surface = s;
		alternate = alt;
	}
};

// The game mode's slots as letters: 8 slot 2, A slot 42, C slot 43, 4
// slot 41 (its argument kept).
struct Mode : MPGameModeClass
{
	bool cooperative = false;
	bool goOn = false;
	std::string log;
	unsigned leaving = 99;

	bool vt_entry_08() override
	{
		log += '8';
		return cooperative;
	}
	void vt_entry_A4(unsigned value) override
	{
		log += '4';
		leaving = value;
	}
	bool vt_entry_A8() override
	{
		log += 'A';
		return goOn;
	}
	void vt_entry_AC() override { log += 'C'; }
};

// The map selection's choices: stage 1 (W23P1.MAP, a movie) chooses
// stage 2 or 3.
char const MapSelIni[] = "[W23PSide]\r\n"
	"1=Stage1\r\n"
	"2=Stage2\r\n"
	"3=Stage3\r\n"
	"\r\n"
	"[Stage1]\r\n"
	"Scenario=W23P1.MAP\r\n"
	"MapVQ=MAP1.VQA\r\n"
	"0=Stage2\r\n"
	"1=Stage3\r\n"
	"\r\n"
	"[Stage2]\r\n"
	"Scenario=w23pnext\r\n"
	"\r\n"
	"[Stage3]\r\n"
	"Scenario=w23palt\r\n";

// The score screen's dialog template asked for (0x108): counted, the
// state seen then kept; none found, so the dialog ends at once.
std::function<void()> ScoreDialog;

// The campaign score screen's (ScoreClass::Presentation 0x6C8E80, wave
// 24a: its dialog 0x103): counted.
int CampaignScoreDialogs = 0;

void * Find_Template(void *, char const * name, char const *)
{
	std::uintptr_t const id = reinterpret_cast<std::uintptr_t>(name) & 0xFFFF;
	if (id == 0x108 && ScoreDialog) {
		ScoreDialog();
	}
	if (id == 0x103) {
		++CampaignScoreDialogs;
	}
	return nullptr;
}

int No_Client(void *, LTRBStruct *)
{
	return 0; // no client area: the hidden surface is not copied
}

char Good[] = "UIDATA,3DDATA,MAPS";
char Bad[] = "W23P";

} // namespace

int main()
{
	// The types' destructors announce themselves to the rules.
	static RulesClass rules;
	RulesClass::Instance = &rules;
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	Mouse mouse;
	WWMouseClass::Instance = &mouse;
	int window = 0;
	Game::hWnd = &window;
	// Each DoSomething pumps twice (see w11a_endgame_test.cpp). With
	// `spoil` set, the protected data is spoiled from the third pump on
	// (the input flush after the mission choice).
	int told = 0;
	bool spoil = false;
	W15aPeek::Queue input([&told, &spoil](Platform::Message *, void *, unsigned, unsigned, unsigned remove) {
		if (spoil && told >= 2) {
			CopyProtection::ProtectedData = Bad;
		}
		told += remove == 0 ? 1 : 100;
		return 0;
	});
	mkdir("w23a_p_scenarioend_test.d", 0755);
	if (chdir("w23a_p_scenarioend_test.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	if (std::FILE * const file = std::fopen("MAPSELMD.INI", "wb")) {
		std::fputs(MapSelIni, file);
		std::fclose(file);
	}
	// The player's side for the map selection.
	new SideClass("W23PSide");
	HouseTypeClass * const playerType = new HouseTypeClass("W23PHouse");
	playerType->SideIndex = SideClass::Array.Count - 1;
	scenario.HumanPlayerHouseTypeIndex = playerType->ArrayIndex;
	int const savedFonts = MSFont::InstanceCount;
	MSFont::InstanceCount = 1;
	// The score screen's surface and frame (laid out, no shapes: only the
	// margins draw).
	BSurface hidden(800, 600);
	Surface * const savedHidden = DSurface::Hidden;
	DSurface::Hidden = &hidden;
	RectangleStruct frameRects[6] = {};
	OwnerDraw::MainScreenRect = &frameRects[0];
	OwnerDraw::SideTopRect = &frameRects[1];
	OwnerDraw::ButtonBackgroundRect = &frameRects[2];
	OwnerDraw::SmallButtonAnimRect = &frameRects[3];
	OwnerDraw::SideBottomRect = &frameRects[4];
	OwnerDraw::LowerScreenRect = &frameRects[5];
	OwnerDraw::FrameLoaded = true;
	Platform::FindResourceHandler = &Find_Template;
	Platform::ClientRectHandler = &No_Client;
	static InputManagerClass manager;
	InputManagerClass::Instance = &manager;
	AudioLevelsTag levels;
	AudioLevelsTag * const savedLevels = SessionClass::PausedLevels;
	SessionClass::PausedLevels = &levels;
	HouseTypeClass country;
	country.IncomeMult = 1.0f;
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	house->Balance = 777; // no ore: the money is the balance
	HouseClass::CurrentPlayer = house.get();
	WinsockInterfaceClass::Instance = nullptr;
	// One size the same: no video mode change (both must differ).
	DSurface::WindowBounds.Width = 800;
	DSurface::WindowBounds.Height = 600;
	GameOptionsClass::Instance.ShellWidth = 640;
	GameOptionsClass::Instance.ShellHeight = 600;
	SessionClass & session = SessionClass::Instance;

	// The seams, counted; the mission choice and the multiplayer score
	// screen seen by their effects.
	int mpScored = 0;
	bool awayAtScore = false;
	bool scoreZeroed = false;
	// The network's leaving (NetQueue::Wait_To_Exit_Game, real since wave
	// 23b) seen by its effect: OutList's packet (Send_Packets), then, no
	// connections, its last step at once: four FrameSyncs, five counted
	// in all (FrameSyncCount). No special dialog step:
	// SpecialDialog is held at 1 (the map is not set up).
	auto const syncs = [] { return Game::Network::FrameSyncCount; };
	// The credits (Show_Who_Was_Responsible 0x4C3E30, converted in wave
	// 24a) seen by their first effect: DSurface::Temp set to the alternate
	// surface (here a surface of its own). There is no CREDITSMD.TXT in
	// the test's directory, so nothing more is done (no line made, the
	// mouse not touched).
	BSurface alternate(8, 8);
	Surface * const savedAlternate = DSurface::Alternate;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Alternate = &alternate;
	auto const credited = [&] { return DSurface::Temp == &alternate && EgoClass::Array.Count == 0; };
	// The campaign score screen is converted (wave 24a): counted by its
	// dialog's template (0x103).
	ScoreDialog = [&]() {
		++mpScored;
		awayAtScore = WOL::IsAway;
		scoreZeroed = MPScore::unknown_ABF958[3] == 0 && MPScore::unknown_ABF9F4 == 0 && MPScore::unknown_ABF9F8 == 0;
	};
	// The mission choice's effect: the scenario's file and stage (both
	// set before each run).
	auto const chosen = [&] { return std::strcmp(scenario.FileName, "W23P1.MAP") != 0 || scenario.Stage != 0; };

	auto const fresh = [&](int mode) {
		session.GameMode = mode;
		session.MPGameMode = nullptr;
		Unsorted::RecordingFlag = 0;
		Game::IsActive = true;
		Game::ScenarioStarted = true;
		Unsorted::TacticalActive = true;
		mouse.log.clear();
		mouse.surface = nullptr;
		mouse.alternate = true;
		told = 0;
		Game::Network::FrameSyncCount = 0;
		Game::SpecialDialog = 1;
		mpScored = 0;
		DSurface::Temp = &hidden;
		CampaignScoreDialogs = 0;
		spoil = false;
		scenario.SetFileName("W23P1.MAP");
		scenario.Stage = 0;
		// The end-score art counts as loaded: nothing is read; the score
		// screen lets it go.
		OwnerDraw::EndScoreArtLoaded = true;
		// So does the campaign's score art (its unload, after the dialog,
		// frees nothing: no shapes).
		OwnerDraw::ScoreArtLoaded = true;
		scenario.WinMovie = -1;
		scenario.LoseMovie = -1;
		scenario.PostScoreMovie = -1;
		scenario.PreMapSelectMovie = -1;
		scenario.SkipScore = false;
		scenario.OneTimeOnly = false;
		scenario.EndOfGame = false;
		scenario.SkipMapSelect = false;
		scenario.CampaignIndex = -1;
		scenario.TechLevel = 4;
		scenario.ElapsedTimer.StartTime = -1;
		scenario.ElapsedTimer.TimeLeft = 0;
		CopyProtection::ProtectedData = Good;
		levels.Volume.Target = 0;
		levels.Volume.Current = 0;
	};

	// The campaign, no protected data: the beginning, the input flushed
	// once, the score screen, then the end with the mouse shown.
	fresh(0);
	CopyProtection::ProtectedData = Bad;
	unsigned const before = static_cast<unsigned>(SystemTimer::GetTime());
	scenario.ElapsedTimer.StartTime = static_cast<int>(before);
	scenario.ElapsedTimer.TimeLeft = 5;
	Do_Win();
	unsigned const after = static_cast<unsigned>(SystemTimer::GetTime());
	Check("win: the flags down", !Game::IsActive && !Game::ScenarioStarted && !Unsorted::TacticalActive);
	Check("win: the mouse: slot 16, release, hide, then shown", mouse.log == "FRHS");
	Check("win: slot 16 on the hidden surface, not alternate", mouse.surface == DSurface::Hidden && !mouse.alternate);
	Check("win: the map's cursor 0", DisplayClass::Instance.GetLastMouseCursor() == 0);
	Check("win: the elapsed timer stopped, its ticks added", scenario.ElapsedTimer.StartTime == -1
		&& scenario.ElapsedTimer.TimeLeft >= 5
		&& scenario.ElapsedTimer.TimeLeft <= 5 + static_cast<int>(after - before));
	Check("win: the paused volume full again", levels.Volume.Target == (0x4000 << 16));
	Check("win: input flushed once, the score shown", told == 2 && CampaignScoreDialogs == 1);
	Check("win: no network, no choice, no credits", syncs() == 0 && !chosen() && DSurface::Temp == &hidden);
	Check("win: TechLevel kept", scenario.TechLevel == 4);

	// A stopped timer keeps its ticks.
	fresh(0);
	CopyProtection::ProtectedData = Bad;
	scenario.ElapsedTimer.TimeLeft = 9;
	Do_Win();
	Check("win: a stopped timer kept", scenario.ElapsedTimer.StartTime == -1 && scenario.ElapsedTimer.TimeLeft == 9);

	// OneTimeOnly with SkipScore: no score screen, the same end.
	fresh(0);
	scenario.OneTimeOnly = true;
	scenario.SkipScore = true;
	Do_Win();
	Check("win: one time only", !Game::IsActive && mouse.log == "FRHS" && CampaignScoreDialogs == 0 && told == 2 && !chosen());

	// EndOfGame without a campaign: the credits, the same end.
	fresh(0);
	scenario.EndOfGame = true;
	Do_Win();
	Check("win: the end of the game: the credits", credited() && !Game::IsActive && mouse.log == "FRHS"
		&& !chosen() && scenario.TechLevel == 4);

	// SkipMapSelect, global variable 1 set: AltNextScenario; then the input
	// flushed again, the mouse shown, the state captured, TechLevel up; the
	// protected data spoiled meanwhile: IsActive false, the mouse shown.
	// The choice (Next_Mission) from stage 1's choices: the INI's name and
	// the stage's index.
	fresh(0);
	spoil = true;
	scenario.SkipMapSelect = true;
	scenario.GlobalVariables[1].Value = 1;
	scenario.GlobalVariables[2].Value = 0;
	std::strcpy(scenario.NextScenario, "W23PNEXT");
	std::strcpy(scenario.AltNextScenario, "W23PALT");
	EvadeClass::Instance.CarryOverGlobals[1] = 0;
	EvadeClass::Instance.CarryOverMoney = 0;
	Do_Win();
	Check("win: the next mission: the alternative", std::strcmp(scenario.FileName, "w23palt") == 0 && scenario.Stage == 2);
	Check("win: the next mission: the input twice, the mouse shown twice", told == 4 && mouse.log == "FRHSS");
	Check("win: the next mission: captured, TechLevel up", EvadeClass::Instance.CarryOverGlobals[1] == 1
		&& EvadeClass::Instance.CarryOverMoney == 777 && scenario.TechLevel == 5 && !Game::IsActive);
	// Global variable 1 clear: NextScenario.
	fresh(0);
	spoil = true;
	scenario.SkipMapSelect = true;
	scenario.GlobalVariables[1].Value = 0;
	Do_Win();
	Check("win: the next mission: the plain one", std::strcmp(scenario.FileName, "w23pnext") == 0 && scenario.Stage == 1);

	// The map selection: the mouse shown for it and hidden after; stage 1
	// has a movie, so its first choice (stage 2) is taken.
	fresh(0);
	spoil = true;
	ScenarioClass::WasGameSaved = true;
	Do_Win();
	Check("win: the map selection", std::strcmp(scenario.FileName, "w23pnext") == 0 && scenario.Stage == 1
		&& !ScenarioClass::WasGameSaved);
	Check("win: the map selection: the mouse", mouse.log == "FRHSHSS" && told == 4 && scenario.TechLevel == 5);

	// A campaign recording played back: no input, no score, no choice;
	// still captured and TechLevel up.
	fresh(0);
	Unsorted::RecordingFlag = 2;
	CopyProtection::ProtectedData = Bad;
	Do_Win();
	Check("win: a recording", told == 0 && CampaignScoreDialogs == 0 && !chosen() && mouse.log == "FRHSS"
		&& scenario.TechLevel == 5 && !Game::IsActive);

	// A LAN game, no game mode: the network left, the score words zeroed
	// before the score screen, unknown_2344 counted, ScoreColumn held at 3.
	Mode mode;
	auto const network = [&](int gameMode, int column) {
		fresh(gameMode);
		Game::NetworkText[0] = 'x';
		MPScore::unknown_ABF958[3] = 7;
		MPScore::unknown_ABF9F4 = 8;
		MPScore::unknown_ABF9F8 = 9;
		session.ScoreColumn = column;
		session.unknown_2344 = 10;
		// Up before a LAN game (only cleared there), down before an
		// Internet game (raised for its score screen).
		WOL::IsAway = gameMode != 4;
		awayAtScore = !WOL::IsAway;
		scoreZeroed = false;
		mode.log.clear();
		mode.leaving = 99;
		mode.cooperative = false;
		mode.goOn = false;
	};
	network(3, 3);
	Do_Win();
	Check("win: LAN: the network left", syncs() == 5);
	Check("win: LAN: the score screen, zeroed first", mpScored == 1 && scoreZeroed && Game::NetworkText[0] == 0);
	Check("win: LAN: the score art let go", !OwnerDraw::EndScoreArtLoaded);
	Check("win: LAN: counted, the column held", session.unknown_2344 == 11 && session.ScoreColumn == 3);
	// The wait's input check and its callback pump the messages once each
	// (InputManagerClass::Check, the LAN's global channel).
	Check("win: LAN: the end", !Game::IsActive && !WOL::IsAway && mouse.log == "FRH" && told == 2 && CampaignScoreDialogs == 0);
	Check("win: LAN: the away flag untouched until the end", awayAtScore);

	// With a game mode that does not go on: slot 2, 42, then 41 with 1.
	network(3, 1);
	session.MPGameMode = &mode;
	Do_Win();
	Check("win: the game mode's slots", mode.log == "8A4" && mode.leaving == 1);
	Check("win: the column moved", session.ScoreColumn == 2 && session.unknown_2344 == 11);
	// Do_Lose: slot 41 with 0.
	network(3, 1);
	session.MPGameMode = &mode;
	Do_Lose();
	Check("lose: the game mode's slots", mode.log == "8A4" && mode.leaving == 0 && syncs() == 5 && mpScored == 1);
	Check("lose: counted, the end", session.unknown_2344 == 11 && session.ScoreColumn == 2 && !Game::IsActive
		&& !WOL::IsAway && mouse.log == "FRH");

	// A recording played back: none of the score; slot 41 at once.
	network(3, 3);
	session.MPGameMode = &mode;
	Unsorted::RecordingFlag = 2;
	Do_Win();
	Check("win: LAN recording", syncs() == 0 && mpScored == 0 && session.unknown_2344 == 10 && mode.log == "4"
		&& mode.leaving == 1 && Game::NetworkText[0] == 0 && !Game::IsActive);
	network(3, 3);
	session.MPGameMode = &mode;
	Unsorted::RecordingFlag = 2;
	Do_Lose();
	Check("lose: LAN recording", syncs() == 0 && mpScored == 0 && session.unknown_2344 == 10 && mode.log == "4"
		&& mode.leaving == 0);

	// An Internet game: away during the score screen, not after.
	network(4, 0);
	Do_Win();
	Check("win: Internet: away for the score", awayAtScore && mpScored == 1 && !WOL::IsAway && syncs() == 5);
	network(4, 0);
	Do_Lose();
	Check("lose: Internet: away for the score", awayAtScore && mpScored == 1 && !WOL::IsAway);

	// A game mode that goes on: slot 43, then the campaign's way (here its
	// first end: no protected data).
	network(3, 0);
	session.MPGameMode = &mode;
	mode.goOn = true;
	CopyProtection::ProtectedData = Bad;
	Do_Win();
	Check("win: going on: slots 2, 42, 43", mode.log == "8AC" && mode.leaving == 99);
	Check("win: going on: the campaign's way (the wait's two pumps first)", told == 4 && CampaignScoreDialogs == 1 && mouse.log == "FRHS" && !Game::IsActive
		&& !WOL::IsAway);

	session.GameMode = 0;
	session.MPGameMode = nullptr;
	Game::SpecialDialog = 0;
	Game::Network::FrameSyncCount = 0;
	Unsorted::RecordingFlag = 0;
	CopyProtection::ProtectedData = nullptr;
	SessionClass::PausedLevels = savedLevels;
	HouseClass::CurrentPlayer = nullptr;
	house->Type = nullptr;
	WWMouseClass::Instance = nullptr;
	InputManagerClass::Instance = nullptr;
	ScenarioClass::Instance = savedScenario;
	ScoreDialog = nullptr;
	Platform::FindResourceHandler = nullptr;
	Platform::ClientRectHandler = nullptr;
	OwnerDraw::FrameLoaded = false;
	OwnerDraw::EndScoreArtLoaded = false;
	DSurface::Hidden = savedHidden;
	DSurface::Alternate = savedAlternate;
	DSurface::Temp = savedTemp;
	MSFont::InstanceCount = savedFonts;
	std::remove("MAPSELMD.INI");
	if (chdir("..") != 0) {
		std::printf("FAIL no way back\n");
		return 1;
	}
	::rmdir("w23a_p_scenarioend_test.d");
	if (failures == 0) {
		std::printf("w23a_p_scenarioend: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
