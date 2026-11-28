// VERIFIES 0x52D9A0
//
// Wave 23a (foundation): the game's choice in the menus and its start
// (Game::Select_Game) through the platform handlers, as in
// tests/w23a_mainmenu_test.cpp: every dialog template asked is recorded;
// a template is found only when it is the next of the run's script, and
// one dialog is made for it; each pump then answers it once with the
// script's value: the main menu through its procedure (a button pressed),
// the campaign menu by its choice record, every other dialog (the pending
// menus' procedures, the message box) by its answer word. A main menu
// whose template is not found answers 7, so every run ends when its
// script is used up. The dialog frame is empty (no shapes), the hidden
// surface logs its clears, the client area is refused (which ends each
// UpdatePrimarySurface). The start is reached with a saved game pending
// (SessionClass::LoadGame 1), so StartScenario is not called; the mouse
// is a double counting its hides and shows; the cursor is shown already
// without a shape (UpdateCursor stops at once) and the sidebar is active
// (TabClass::Activate changes nothing). Runs in its own directory
// (w23a_selectgame.d): RA2MD.INI, the recording REC.BIN. Expected values
// by hand from the disassembly of 0x52D9A0.
//
// Not driven here: StartScenario's call (the campaign's first scenario or
// FileName) and what follows a start that fails (back to the top; in
// Armageddon mode false), the recording written (RecordingFlag 1), the
// port probe times, the fades (Switch16 set throughout), the wait for
// the music at the end, the network interface deleted at the top of a
// round (with the route server's shutdown), the modem lobbies with a
// connection, the LAN lobby, the campaign menu's last sound waited for,
// the internet game whose network fails (Init_Network is true for
// GameMode 4) and the LAN timing.
#include "audio/audiocontroller.h"
#include "campaign/campaignclass.h"
#include "convert/bytepalette.h"
#include "display/displayclass.h"
#include "ego/egoclass.h"
#include "event/eventclass.h"
#include "evade/evadeclass.h"
#include "file/ccfileclass.h"
#include "file/rawfileclass.h"
#include "game/gameoptionsclass.h"
#include "ini/cciniclass.h"
#include "game/globals.h"
#include "game/init.h"
#include "game/initialvalues.h"
#include "game/mainloop.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "ipx/connectionclass.h"
#include "ipx/commbufferclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "movie/movie.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "pending/seams_media.h"
#include "platform/datetime.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "runtime/wstring.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "session/wolaway.h"
#include "sidebar/sidebarclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/titlepicture.h"
#include "ui/tooltipmanager.h"
#include "ui/ui.h"
#include "ui/wwmouseclass.h"
#include "winsock/winsockinterfaceclass.h"
#include "wol/channellist.h"
#include "wol/flowinit.h"
#include "wol/options.h"
#include "w19n_fakechat.h"
#include "w24u_b_standins.h" // the dialog scale's measure the game always has (FIX ScaleControlZeroBase)

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <memory>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A hidden surface that logs its clears.
struct Target : BSurface
{
	Target(int width, int height)
		: BSurface(width, height)
	{
	}

	bool Fill(unsigned) override
	{
		++Fills;
		return true;
	}

	bool CopyFromWhole(Surface *, bool, bool) override { return true; }

	int Fills = 0;
};

struct Mouse : WWMouseClass
{
	int Hides = 0;
	int Shows = 0;
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void HideCursor() override { ++Hides; }
	void ShowCursor() override { ++Shows; }
};

struct Step
{
	int Id;
	int Answer;
};

char TemplateResource = 0;
char Dialog = 0;
char GameWindow = 0;
std::intptr_t Value = 0;
int Made = 0;
int ValueFor = 0;
int Answered = 0;
int LastId = 0;
bool CampaignSound = false;
int HoverPumps = 0;
std::deque<Step> Script;
std::vector<int> Asked;
std::vector<int> FillsAt;
Target * Hidden = nullptr;
InputManagerClass Input;

void * Item(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x30000 + id));
}

void Install()
{
	Game::hWnd = &GameWindow;
	InputManagerClass::Instance = &Input;
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		LastId = static_cast<int>(reinterpret_cast<std::uintptr_t>(name));
		Asked.push_back(LastId);
		FillsAt.push_back(Hidden->Fills);
		return !Script.empty() && Script.front().Id == LastId ? &TemplateResource : nullptr;
	};
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void *, void const *, void *, Platform::DialogProc,
												std::intptr_t) -> void * {
		++Made;
		return &Dialog;
	};
	Platform::SetWindowLongHandler = [](void * window, int index, std::intptr_t value) -> std::intptr_t {
		if (window == &Dialog && index == 8) {
			Value = value;
			ValueFor = Made;
		}
		return 0;
	};
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		return window == &Dialog && index == 8 ? Value : 0;
	};
	Platform::DialogItemHandler = [](void *, int id) { return Item(id); };
	Platform::SendMessageHandler = [](void *, unsigned, std::uintptr_t, std::intptr_t) -> std::intptr_t { return 0; };
	Platform::WindowPosHandler = [](void *, void *, int, int, int, int, unsigned) { return 1; };
	Platform::ShowWindowHandler = [](void *, int) { return 0; };
	Platform::ForegroundWindowHandler = [](void *) { return 1; };
	Platform::DestroyWindowHandler = [](void *) { return 1; };
	Platform::FocusHandler = [](void *) -> void * { return nullptr; };
	Platform::ClientRectHandler = [](void *, LTRBStruct *) { return 0; };
	Platform::SystemTimeHandler = [](Platform::SystemTime * time) { *time = Platform::SystemTime{}; };
	Platform::PeekWindowMessageHandler = [](Platform::Message *, void *, unsigned, unsigned, unsigned) -> int {
		if (Made == 0 || Answered == Made || ValueFor != Made || Script.empty()) {
			return 0;
		}
		if (CampaignSound && LastId == 0x94 && ++HoverPumps < 3) {
			// The focus's two pumps (InputManagerClass::DoSomething) hover
			// a button (the procedure asks for its sound); the wait's
			// first pump chooses.
			Game::CampaignMenuSoundIndex = 5;
			return 0;
		}
		Answered = Made;
		Step const step = Script.front();
		Script.pop_front();
		if (step.Id != LastId) {
			std::printf("script: dialog 0x%X answered as 0x%X\n", LastId, step.Id);
			++failures;
		}
		if (LastId == 0xE2) {
			Game::MainMenuProc(&Dialog, 0x111, static_cast<std::uintptr_t>(step.Answer), 0); // WM_COMMAND
		} else if (LastId == 0x94) {
			auto * const choice = reinterpret_cast<Game::CampaignChoice *>(Value);
			choice->Selection = step.Answer;
			choice->Done = true;
		} else {
			*reinterpret_cast<int *>(Value) = step.Answer;
		}
		return 0;
	};
}

// The menus' state before a run: the script, and every value the top of
// Select_Game resets made dirty.
void Prepare(std::deque<Step> script)
{
	Script = std::move(script);
	Asked.clear();
	FillsAt.clear();
	Made = 0;
	ValueFor = 0;
	Answered = 0;
	Value = 0;
	static int someone = 0;
	Game::IsActive = false;
	HouseClass::CurrentPlayer = reinterpret_cast<HouseClass *>(&someone);
	EventClass::DoList.Count = 3;
	EventClass::DoList.Head = 4;
	EventClass::DoList.Tail = 5;
	EventClass::OutList.Count = 6;
	EventClass::OutList.Head = 7;
	EventClass::OutList.Tail = 8;
	Unsorted::CurrentFrame = 77;
	ScenarioClass & scenario = *ScenarioClass::Instance;
	scenario.MissionTimer.StartTime = 50;
	scenario.MissionTimer.TimeLeft = 90;
	scenario.Difficulty1 = 2;
	scenario.Difficulty2 = 0;
	Game::PlayerWon = true;
	Game::PlayerLost = true;
	Game::RestartRequested = true;
	Game::ExitRequested = true;
	HouseClass::MuteSWLaunches = 1;
	DisplayClass & display = DisplayClass::Instance;
	display.CurrentBuilding = reinterpret_cast<ObjectClass *>(&someone);
	display.CurrentBuildingType = reinterpret_cast<ObjectTypeClass *>(&someone);
	display.CurrentBuildingOwnerArrayIndex = 3;
	display.MouseCursorLastIndex = 9;
	SessionClass & session = SessionClass::Instance;
	session.ProcessTicks = 11;
	session.ProcessFrames = 12;
	Game::Network::RequestedFPS = 60;
	EventClass::TimingFrame = 13;
	EventClass::TimingDeferFrame = 14;
	session.ScoreColumn = 2;
	for (CampaignScoreType & line : session.Scores) {
		line.Kills[2] = 7;
	}
	session.LoadGame = 1;
}

// The top's resets (the first round's; every run goes through it).
void Check_Top(char const * name)
{
	char what[128];
	auto const check = [&](char const * part, bool ok) {
		std::snprintf(what, sizeof what, "%s: %s", name, part);
		Check(what, ok);
	};
	ScenarioClass const & scenario = *ScenarioClass::Instance;
	SessionClass const & session = SessionClass::Instance;
	DisplayClass const & display = DisplayClass::Instance;
	check("active, no player", Game::IsActive && HouseClass::CurrentPlayer == nullptr);
	check("the queues emptied", EventClass::DoList.Count == 0 && EventClass::DoList.Head == 0
		&& EventClass::DoList.Tail == 0 && EventClass::OutList.Count == 0 && EventClass::OutList.Head == 0
		&& EventClass::OutList.Tail == 0);
	check("the timer stopped", scenario.MissionTimer.StartTime == -1 && scenario.MissionTimer.TimeLeft == 0);
	check("the end flags", !Game::PlayerWon && !Game::PlayerLost && !Game::RestartRequested && !Game::ExitRequested
		&& HouseClass::MuteSWLaunches == 0);
	check("no building placed", display.CurrentBuilding == nullptr && display.CurrentBuildingType == nullptr
		&& display.CurrentBuildingOwnerArrayIndex == -1);
	check("the pace", session.ProcessTicks == 0 && session.ProcessFrames == 0 && Game::Network::RequestedFPS == 30
		&& EventClass::TimingFrame == 0 && EventClass::TimingDeferFrame == 0);
	check("the kills of lines 0 to 3", session.Scores[0].Kills[2] == -1 && session.Scores[1].Kills[2] == -1
		&& session.Scores[2].Kills[2] == -1 && session.Scores[3].Kills[2] == -1 && session.Scores[4].Kills[2] == 7);
	check("the cursor 0", display.MouseCursorLastIndex == 0);
}

bool Same(std::vector<int> const & seen, std::vector<int> const & expected)
{
	if (seen == expected) {
		return true;
	}
	std::printf("asked:");
	for (int id : seen) {
		std::printf(" 0x%X", id);
	}
	std::printf("\n");
	return false;
}

void TestQuit()
{
	// No main menu: 7, the end. The frame, timer and the rest reset; the
	// difficulties 1 (no campaign chosen).
	Prepare({});
	SessionClass::Instance.GameMode = 0;
	Check("quit: false", !Game::Select_Game());
	Check_Top("quit");
	Check("quit: the difficulties 1", ScenarioClass::Instance->Difficulty1 == 1
		&& ScenarioClass::Instance->Difficulty2 == 1);
	Check("quit: the main menu asked once", Same(Asked, {0xE2}));
	Check("quit: the frame 0", Unsorted::CurrentFrame == 0);

	// The quit question (button 0x3EE: 6): cancelled (1) the main menu
	// comes again; confirmed (0) the options are saved (RA2MD.INI) and the
	// game ends.
	std::remove("RA2MD.INI");
	Prepare({{0xE2, 0x3EE}, {0x120, 1}, {0xE2, 0x3EE}, {0x120, 0}});
	Check("question: false", !Game::Select_Game());
	Check("question: the dialogs", Same(Asked, {0xE2, 0x120, 0xE2, 0x120}));
	struct stat info {};
	Check("question: the options saved", stat("RA2MD.INI", &info) == 0 && info.st_size > 0);
}

// A game mode, lent for the whole test: the session's settings read the
// first mode's index unchecked (FIX SessionOptionsNoMode), and the game
// always has its modes.
struct Mode : MPGameModeClass
{
	int FirstValidMapIndex() override { return 0; }
	void PopulateTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void DrawTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void PopulateTeamDropdownForPlayer(void *, int) override {}
	int RandomHumanCountryIndex() override { return 0; }
	int RandomAICountryIndex() override { return 0; }
	bool StartingPositionsToHouseBaseCells(char) override { return false; }
	bool StartingPositionsToHouseBaseCells2(bool) override { return false; }
	bool AllyTeams() override { return false; }
	void CreateMPTeams(DynamicVectorClass<MPTeam *> *) override {}
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }
};

void TestSinglePlayer()
{
	// Button 0x683 (1): the single player menu (0x100, the observer mode
	// off); 10 shows it again, 0x12 goes back to the main menu.
	Game::ObserverMode = 1;
	Prepare({{0xE2, 0x683}, {0x100, 10}, {0x100, 0x12}});
	Check("single: false", !Game::Select_Game());
	Check("single: the dialogs", Same(Asked, {0xE2, 0x100, 0x100, 0xE2}));
	Check("single: no observer", Game::ObserverMode == 0);

	// 11, the skirmish: GameMode 5, the session's settings read, the
	// skirmish dialog (0x102) not made: back to the single player menu with
	// GameMode 0.
	SessionClass::Instance.Suspended = 2;
	Prepare({{0xE2, 0x683}, {0x100, 11}, {0x100, 0x12}});
	Check("skirmish: false", !Game::Select_Game());
	Check("skirmish: the dialogs", Same(Asked, {0xE2, 0x100, 0x102, 0x100, 0xE2}));
	Check("skirmish: GameMode 0, not suspended", SessionClass::Instance.GameMode == 0
		&& SessionClass::Instance.Suspended == 0);
}

void TestExtras()
{
	// Button 0x686 (4): the extras menu (0x101). 13 the intro movie (not
	// found: nothing) and 15 the credits come back to it; 14 the movie list
	// (0x129): -1 back; an entry of the movie tables (the second Allied
	// movie; no CDs needed) plays it and redraws the frame, the list again;
	// a word that is no entry plays nothing, the list again; -1; 0x12.
	Seam::Media_NoCD = true;
	// The credits (Show_Who_Was_Responsible, converted in wave 24a): there
	// is no CREDITSMD.TXT in this test's directory, so all they do is make
	// the alternate surface (null here) the composing one (DSurface::Temp)
	// and make no lines.
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = nullptr;
	DSurface::Temp = DSurface::Hidden;
	auto const entry = static_cast<int>(static_cast<std::uint32_t>(
		reinterpret_cast<std::uintptr_t>(&MovieUnlockableInfo::Allied[1])));
	Prepare({{0xE2, 0x686}, {0x101, 13}, {0x101, 15}, {0x101, 14}, {0x129, -1}, {0x101, 14}, {0x129, entry},
		{0x129, 0x13579}, {0x129, -1}, {0x101, 0x12}});
	Check("extras: false", !Game::Select_Game());
	Check("extras: the dialogs", Same(Asked, {0xE2, 0x101, 0x101, 0x101, 0x129, 0x101, 0x129, 0x129, 0x129, 0x101,
		0xE2}));
	Check("extras: the credits (Temp the alternate surface, no lines)", DSurface::Temp == nullptr
		&& EgoClass::Array.Count == 0);
	DSurface::Alternate = savedAlternate;
	// The frame drawn once more after the movie than after the word that
	// names none (the two answers otherwise run the same code).
	Check("extras: the movie's frame", FillsAt.size() == 11
		&& FillsAt[7] - FillsAt[6] == FillsAt[8] - FillsAt[7] + 1);
	Seam::Media_NoCD = false;
}

void TestCampaign()
{
	// The FS art (OwnerDraw::LoadFSArt 0x72D9A0 and UnloadFSArt 0x72DAA0,
	// converted in wave 23b): no files here, so loading leaves the
	// palettes alone and the shapes null; unloading frees a palette given
	// beforehand (the effect looked at).
	OwnerDraw::FSAPalette = new BytePalette;
	BytePalette * const marker = OwnerDraw::FSAPalette;

	// No campaign (no BATTLEMD*.INI here): the carry-over record reset, the
	// campaign -1, the single player menu again.
	EvadeClass::Instance.CarryOverMoney = 500;
	EvadeClass::Instance.CarryOverDifficulty = 0;
	Prepare({{0xE2, 0x683}, {0x100, 8}, {0x100, 0x12}});
	Check("no campaign: false", !Game::Select_Game());
	Check("no campaign: the dialogs", Same(Asked, {0xE2, 0x100, 0x100, 0xE2}));
	Check("no campaign: the record reset", EvadeClass::Instance.CarryOverMoney == 0
		&& EvadeClass::Instance.CarryOverDifficulty == 1);
	Check("no campaign: -1", ScenarioClass::Instance->CampaignIndex == -1);
	Check("no campaign: no art", OwnerDraw::FSAPalette == marker);

	// One campaign, chosen (0) in the menu (0x94) in the wait's first pump,
	// after the focus's pumps have hovered a button (the procedure asks
	// for sound 5); the audio clock at 5,000: the sound plays in the wait's
	// first round (past 0) and is forgotten; the menu's clock then 8,000 (no sound playing to wait
	// for). Difficulty 3: the scenario's (0, 1). The game starts (a saved
	// game pending: no scenario started): true.
	auto * const campaign = new CampaignClass("TESTCAMP");
	Campaign::Difficulty = 3;
	Game::AudioGetTimeCallback = []() -> unsigned long long { return 5000; };
	Game::CampaignMenuHover = 9;
	Game::CampaignMenuSoundTime = 0;
	CampaignSound = true;
	HoverPumps = 0;
	WOL::IsAway = true;
	Mouse & mouse = *static_cast<Mouse *>(WWMouseClass::Instance);
	mouse.Hides = 0;
	mouse.Shows = 0;
	Prepare({{0xE2, 0x683}, {0x100, 8}, {0x94, 0}});
	Hidden->Fills = 0;
	DSurface::Temp = nullptr;
	Check("campaign: true", Game::Select_Game());
	Check("campaign: the dialogs", Same(Asked, {0xE2, 0x100, 0x94}));
	Check("campaign: the art loaded and freed", OwnerDraw::FSAPalette == nullptr && OwnerDraw::FSAShape == nullptr
		&& OwnerDraw::FSBackgroundShape == nullptr && !OwnerDraw::FSShapeAllocated[0]);
	Check("campaign: the sound played", Game::CampaignMenuSoundIndex == -1);
	Check("campaign: the clocks", Game::CampaignMenuSoundTime == 8000 && Game::CampaignMenuHover == 0);
	ScenarioClass const & scenario = *ScenarioClass::Instance;
	Check("campaign: chosen", scenario.CampaignIndex == 0 && SessionClass::Instance.GameMode == 0);
	Check("campaign: the difficulties", scenario.Difficulty2 == 0 && scenario.Difficulty1 == 1);
	Check("campaign: the start's screen", DSurface::Temp == DSurface::Hidden && Hidden->Fills >= 1);
	Check("campaign: the mouse hidden twice, shown once", mouse.Hides == 2 && mouse.Shows == 1);
	Check("campaign: not away", !WOL::IsAway);
	CampaignSound = false;
	Game::AudioGetTimeCallback = nullptr;

	// The other difficulties.
	int const expected[5][2] = {{2, 0}, {2, 1}, {1, 1}, {0, 1}, {0, 2}};
	for (int level = 0; level < 5; ++level) {
		Campaign::Difficulty = level;
		Prepare({{0xE2, 0x683}, {0x100, 8}, {0x94, 0}});
		Game::Select_Game();
		Check("campaign: difficulty", ScenarioClass::Instance->Difficulty2 == expected[level][0]
			&& ScenarioClass::Instance->Difficulty1 == expected[level][1]);
	}
	// Another value leaves the two at 1.
	Campaign::Difficulty = 7;
	Prepare({{0xE2, 0x683}, {0x100, 8}, {0x94, 0}});
	Game::Select_Game();
	Check("campaign: difficulty 7", ScenarioClass::Instance->Difficulty2 == 1
		&& ScenarioClass::Instance->Difficulty1 == 1);
	Campaign::Difficulty = 0;

	// No campaign chosen (-1): the single player menu again.
	Prepare({{0xE2, 0x683}, {0x100, 8}, {0x94, -1}, {0x100, 0x12}});
	Check("campaign none: false", !Game::Select_Game());
	Check("campaign none: the dialogs", Same(Asked, {0xE2, 0x100, 0x94, 0x100, 0xE2}));
	delete campaign;
	CampaignClass::Array.Count = 0;
}

// The recording's values, written as Select_Game reads them.
void Write_Recording(char const * name)
{
	GameOptionsClass options;
	options.GameSpeed = 2;
	options.ScreenWidth = 800;
	options.KeyQueueMove2 = 0x51;
	std::FILE * const file = std::fopen(name, "wb");
	int const tech = 7;
	int const seed = 0x1234;
	int const mission = 3;
	char fileName[0x104] = "TEST.MAP";
	int const word = 0x55;
	unsigned const flags = 0xC4;
	std::fwrite(&tech, 4, 1, file);
	std::fwrite(&seed, 4, 1, file);
	std::fwrite(&mission, 4, 1, file);
	std::fwrite(fileName, 0x104, 1, file);
	std::fwrite(&word, 4, 1, file);
	std::fwrite(&flags, 4, 1, file);
	std::fwrite(&options, 0xB8, 1, file);
	std::fclose(file);
}

void Dirty_Recorded()
{
	Unsorted::TechLevel = 1;
	Unsorted::Seed = 2;
	ScenarioClass::Instance->TechLevel = 4;
	std::strcpy(ScenarioClass::Instance->FileName, "OLD.MAP");
	Game::Unknown_A8EC90 = 6;
	EventClass::SpecialFlags = 0;
	GameOptionsClass::Instance.GameSpeed = 0;
	GameOptionsClass::Instance.ScreenWidth = 640;
	GameOptionsClass::Instance.KeyQueueMove2 = 0;
}

bool Recorded()
{
	return Unsorted::TechLevel == 7 && Unsorted::Seed == 0x1234 && ScenarioClass::Instance->TechLevel == 3
		&& std::strcmp(ScenarioClass::Instance->FileName, "TEST.MAP") == 0 && Game::Unknown_A8EC90 == 0x55
		&& EventClass::SpecialFlags == 0xC4 && GameOptionsClass::Instance.GameSpeed == 2
		&& GameOptionsClass::Instance.ScreenWidth == 800 && GameOptionsClass::Instance.KeyQueueMove2 == 0x51;
}

void TestRecording()
{
	Write_Recording("REC.BIN");
	SessionClass & session = SessionClass::Instance;
	GameOptionsClass const savedOptions = GameOptionsClass::Instance;

	// Played back (RecordingFlag 2) from the start: the values read, no
	// menu, the game starts (no special flag 4 cleared: no scenario
	// started).
	session.RecordFile.SetFileName("REC.BIN");
	Unsorted::RecordingFlag = 2;
	Dirty_Recorded();
	Prepare({});
	Check("playback: true", Game::Select_Game());
	Check("playback: no dialog", Asked.empty());
	Check("playback: the values", Recorded());
	Check("playback: the bit kept", Unsorted::RecordingFlag == 2);
	session.RecordFile.Close();

	// Without the file: the menus, the bit kept.
	session.RecordFile.SetFileName("NONE.BIN");
	Prepare({});
	Check("playback, no file: false", !Game::Select_Game());
	Check("playback, no file: the main menu", Same(Asked, {0xE2}));
	Check("playback, no file: the bit kept", Unsorted::RecordingFlag == 2);

	// Choice -1 (the single player menu's answer here) with the bit 4: the
	// bit 2 set and the values read; the game starts.
	session.RecordFile.SetFileName("REC.BIN");
	Unsorted::RecordingFlag = 4;
	Dirty_Recorded();
	Prepare({{0xE2, 0x683}, {0x100, -1}});
	Check("choice -1: true", Game::Select_Game());
	Check("choice -1: the dialogs", Same(Asked, {0xE2, 0x100}));
	Check("choice -1: the values", Recorded() && Unsorted::RecordingFlag == 6);
	session.RecordFile.Close();

	// Choice -1 without the file: the main menu again, the bits as they
	// were.
	session.RecordFile.SetFileName("NONE.BIN");
	Unsorted::RecordingFlag = 4;
	Prepare({{0xE2, 0x683}, {0x100, -1}});
	Check("choice -1, no file: false", !Game::Select_Game());
	Check("choice -1, no file: the dialogs", Same(Asked, {0xE2, 0x100, 0xE2}));
	Check("choice -1, no file: the bits", Unsorted::RecordingFlag == 4);
	Unsorted::RecordingFlag = 0;
	GameOptionsClass::Instance = savedOptions;
}

void TestArmageddon()
{
	// Armageddon mode: no menu, the game starts, the sidebar's tab not
	// activated.
	Unsorted::ArmageddonMode = true;
	TabClass::Instance.IsSidebarActive = false;
	Prepare({});
	Check("armageddon: true", Game::Select_Game());
	Check("armageddon: no dialog", Asked.empty());
	Check_Top("armageddon");
	Check("armageddon: the tab left alone", !TabClass::Instance.IsSidebarActive);
	Unsorted::ArmageddonMode = false;
	TabClass::Instance.IsSidebarActive = true;
}

void TestModem()
{
	// GameMode 1 from the start (choice 0x10): the session's settings, the
	// cheats but the fourth cleared, the lobby flag; no modem connection:
	// GameMode 0 and the main menu.
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 1;
	session.ModemFlags = 0;
	session.Suspended = 3;
	session.InLobby = false;
	Game::PengoCheat = true;
	Game::HiResCheat = true;
	ScenarioClass::ReadSkirmishRules = true;
	Game::AllowModeToggle = true;
	Prepare({});
	Check("modem: false", !Game::Select_Game());
	Check("modem: the main menu", Same(Asked, {0xE2}));
	Check("modem: the cheats", !Game::PengoCheat && !Game::HiResCheat && !ScenarioClass::ReadSkirmishRules
		&& Game::AllowModeToggle);
	Check("modem: the lobby, GameMode 0", session.InLobby && session.GameMode == 0 && session.Suspended == 0);
	Game::AllowModeToggle = false;
	session.InLobby = false;
}

// The online code's main loop (WOL::Main, converted in wave 24w) run for
// real, at its information screen (the session's unknown_0C 6, the
// online code started): the server list's wait answers it. The online
// code started has its chat object (Create_Objects 0x785370 fails
// without one), which the server list's request reads unchecked (FIX
// WOLServerListNullChat): a stand-in is lent, released and dropped by
// Shut_Down on the way out. The abort (event 0) answers -2, event 8 -1. Main answers 1 only
// from an online screen's game and never 2, so Select_Game's ways for
// those are not driven here any more.
std::deque<unsigned> MainWaits;

unsigned On_Main_Wait(void * const *, unsigned, unsigned)
{
	if (MainWaits.empty()) {
		return 0; // the abort: no wait loops forever
	}
	unsigned const answer = MainWaits.front();
	MainWaits.pop_front();
	return answer;
}

bool On_Main_Reset(void *)
{
	return true;
}

void Prepare_Main(std::deque<unsigned> waits)
{
	static W19nFakeChat chat;
	SessionClass::Instance.unknown_0C = 6; // the information screen: no log-in
	WOL::InternetStarted = true;           // Initialize answers 1 at once
	WOL::Chat = &chat;
	InitialValues::g_b73e40 = Wstring("neo"); // a nick: no persona read
	MainWaits = std::move(waits);
	WOL::WaitEventsHandler = &On_Main_Wait;
	WOL::ResetEventHandler = &On_Main_Reset;
}

void TestInternet()
{
	SessionClass & session = SessionClass::Instance;

	// GameMode 4 (choice 0x11, back from a game): the firewall records and
	// the word at 0xA8E2A8 cleared, the network up, the online menus run;
	// -2 (the server list's wait aborted): the interface deleted, GameMode
	// 0, the main menu. The online code shut down on the way out.
	session.GameMode = 4;
	for (unsigned & firewall : session.PlayerFirewall) {
		firewall = 5;
	}
	session.unknown_3070 = 9;
	Prepare_Main({0});
	Prepare({});
	Check("internet -2: false", !Game::Select_Game());
	Check("internet -2: cleared", session.PlayerFirewall[0] == 0 && session.PlayerFirewall[7] == 0
		&& session.unknown_3070 == 0);
	Check("internet -2: no interface, GameMode 0, not in the lobby", WinsockInterfaceClass::Instance == nullptr
		&& session.GameMode == 0 && !session.InLobby);
	Check("internet -2: the waiting dialog, then the main menu", Same(Asked, {0xC4, 0xE2}));
	Check("internet -2: the online code shut down", !WOL::InternetStarted && session.unknown_0C == 0);

	// -1 (the server list's event 8): the game ends at once.
	session.GameMode = 4;
	Prepare_Main({8});
	Prepare({});
	Check("internet -1: false", !Game::Select_Game());
	Check("internet -1: no interface, no menu", WinsockInterfaceClass::Instance == nullptr
		&& Same(Asked, {0xC4}));

	WOL::WaitEventsHandler = nullptr;
	WOL::ResetEventHandler = nullptr;
	WOL::InternetStarted = false;
	WOL::Chat = nullptr;
	InitialValues::g_b73e40 = Wstring("");
	session.unknown_0C = 0;
	session.GameMode = 0;
	session.InLobby = false;
}

} // namespace

int main()
{
	alarm(120); // a script that does not end the menus would loop forever
	mkdir("w23a_selectgame.d", 0755);
	if (chdir("w23a_selectgame.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	RulesClass::Instance = new RulesClass;
	static Mode mode;
	MPGameModeClass::ModeList()->AddItem(&mode);
	CCINIClass rules; // empty: no countries, sides or houses
	CCINIClass::INI_Rules = &rules;
	static RectangleStruct none{0, 0, 0, 0};
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	OwnerDraw::FrameLoaded = true;
	Target hidden(32, 20);
	Hidden = &hidden;
	DSurface::Hidden = &hidden;
	std::unique_ptr<ScenarioClass> const scenario(new ScenarioClass());
	ScenarioClass::Instance = scenario.get();
	Mouse mouse;
	WWMouseClass::Instance = &mouse;
	DisplayClass::CursorShown = true;
	DisplayClass::MouseShape = nullptr;
	TabClass::Instance.IsSidebarActive = true;
	Game::Switch16 = true;
	Install();

	TestQuit();
	TestSinglePlayer();
	TestExtras();
	TestCampaign();
	TestRecording();
	TestArmageddon();
	TestModem();
	TestInternet();

	if (chdir("..") != 0) {
		std::printf("FAIL leaving the directory\n");
		++failures;
	}
	if (failures == 0) {
		std::printf("w23a_selectgame: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
