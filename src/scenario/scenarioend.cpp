// The scenario's end: Do_Win and Do_Lose (wave 23a foundation, fork P2;
// see scenario/scenarioend.h).
#include "scenario/scenarioend.h"

#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "audio/volumestruct.h"
#include "audio/voxclass.h"
#include "campaign/campaignclass.h"
#include "convert/bytepalette.h"
#include "convert/palettefade.h"
#include "copyprotection/copyprotection.h"
#include "display/displayclass.h"
#include "ego/credits.h"
#include "evade/evadeclass.h"
#include "event/exitwait.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ipx/ipxmanagerclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "movie/movie.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "mpgamemode/mpscore.h"
#include "pending/seams_foundation.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"
#include "score/scoreclass.h"
#include "runtime/timer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "session/wolaway.h"
#include "text/stringtable.h"
#include "theme/themeclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/titlepicture.h"
#include "ui/tooltipmanager.h"
#include "ui/wwmessagebox.h"
#include "ui/wwmouseclass.h"
#include "winsock/ipxinterfaceclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstring>
#include <new>

namespace {

// The empty wide string at 0x887734 (WOL::Set_Away's message).
WideChar const EmptyMessage[] = {0};

// The executable's source file name for the string table lookups
// (0x83D838; it only feeds the compiled-out debug print).
char const SourceFile[] = "D:\\ra2mdpost\\Scenario.CPP";

bool Is_Network_Mode(SessionClass const & session)
{
	return session.GameMode == 3 || session.GameMode == 4;
}

// A co-operative mode: a LAN or Internet game whose game mode's slot 2
// (+0x08) says so; read anew at each use, as in the original.
bool Is_Cooperative(SessionClass const & session)
{
	return Is_Network_Mode(session) && session.MPGameMode != nullptr && session.MPGameMode->vt_entry_08();
}

// The beginning both share up to the sounds: a network or skirmish game
// that is not a recording played back leaves the network; the scenario's
// clock stopped; the movies, the mouse and the cursor.
void Leave_Game()
{
	SessionClass const & session = SessionClass::Instance; // 0xA8B238
	if (session.GameMode != 0 && session.GameMode != 5 && (Unsorted::RecordingFlag & 2) == 0) { // 0xA8D5F8
		NetQueue::Wait_To_Exit_Game(); // 0x648350
		Disconnect_Gracefully();   // 0x55CF10
	}
	Game::ScenarioStarted = false;    // 0xA8ED5C
	Unsorted::TacticalActive = false; // 0xA8E378
	// The elapsed time stopped: the ticks since its start (the system
	// timer, its Clock word +0x618 as the object) added in.
	CDTimerClass & elapsed = ScenarioClass::Instance->ElapsedTimer; // 0xA8B230; +0x614
	if (elapsed.StartTime != -1) {
		int const now = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
		int const started = elapsed.StartTime;
		elapsed.StartTime = -1;
		elapsed.TimeLeft += now - started; // +0x61C
	}
	Game::StopInGameMovies(); // 0x5BF450
	WWMouseClass::Instance->func_40(DSurface::Hidden, false); // 0x887640, slot 16; 0x88730C
	WWMouseClass::Instance->ReleaseMouse();                    // slot 5
	DisplayClass::Instance.SetCursor(0, false);                // 0x87F7E8; 0x5BDA80
	WWMouseClass::Instance->HideCursor();                      // slot 3
}

// Both sizes of the window differ from the shell's (both: a change of
// one only keeps the mode): back to the shell's mode.
void Restore_Shell_Mode()
{
	GameOptionsClass const & options = GameOptionsClass::Instance; // 0xA8EB60
	if (DSurface::WindowBounds.Width != options.ShellWidth && DSurface::WindowBounds.Height != options.ShellHeight) { // 0x886FB8, 0x886FBC; 0xA8EB8C, 0xA8EB90
		Debug::Log("Toggle display mode back to shell res\n"); // 0x83D924
		Game::ChangeVideoMode(options.ShellWidth, options.ShellHeight); // 0x560BF0
	}
}

// The sounds: the paused levels faded out (0x87E758; 0x407070, 0x4070B0),
// the announcer given up to 300 ticks of the tick stopwatch (0x887338, its
// reading in line), then everything stopped and the paused volume full.
void Silence()
{
	AudioLevelsTag * const levels = SessionClass::PausedLevels; // 0x87E758
	levels->Volume.FadeOut();
	levels->Volume.WaitForTarget();
	int const deadline = TickStopwatch::Instance.Value() + 300;
	if (VoxClass::IsBusy()) { // 0x7529E0
		while (TickStopwatch::Instance.Value() < deadline) {
			Game::CallBack(); // 0x48D080
			if (!VoxClass::IsBusy()) {
				break;
			}
		}
	}
	VoxClass::Stop(true);         // 0x7529A0
	VoxClass::HaltSecondStream(); // 0x752CA0
	Audio::StopEffects();         // 0x406E80
	VocClass::StopAllTracked();   // 0x750FA0
	SessionClass::PausedLevels->Volume.Set(0x4000); // 0x407150
}

// The network part both share (GameMode not campaign): whether the
// campaign's way goes on. `line` is the away text's line in the
// executable's source; `leaving` slot 41's argument.
bool Network_Score(int line, unsigned leaving)
{
	SessionClass & session = SessionClass::Instance;
	bool goOn = false;
	if ((Unsorted::RecordingFlag & 2) == 0) {
		++session.unknown_2344; // 0xA8D57C
		if (session.GameMode == 4) {
			WOL::Set_Away(true, StringTable::LoadString("TXT_AWAY_SCORESCREEN", nullptr, SourceFile, line)); // 0x83DB0C; 0x78ABF0
		}
		if (Is_Cooperative(session)) {
			Draw_Dialog_Frame(nullptr, true); // 0x52FEC0
		} else {
			Game::NetworkText[0] = 0; // 0xA8D610
			// The score object on the stack: its constructor (0x5C9700)
			// zeroes the score words and answers the object.
			MPScore score;
			for (int & word : MPScore::unknown_ABF958) {
				word = 0;
			}
			MPScore::unknown_ABF9F4 = 0;
			MPScore::unknown_ABF9F8 = 0;
			Seam::MPScore_Presentation(&score); // 0x5C9720
		}
		if (session.MPGameMode != nullptr) { // 0xA8B23C
			goOn = session.MPGameMode->vt_entry_A8(); // slot 42
		}
		if (++session.ScoreColumn >= 4) { // 0xA8D588
			session.ScoreColumn = 3;
		}
		if (goOn) {
			session.MPGameMode->vt_entry_AC(); // slot 43
			WOL::Set_Away(false, EmptyMessage); // 0x887734
			return true;
		}
	}
	Game::NetworkText[0] = 0;
	if (session.MPGameMode != nullptr) {
		session.MPGameMode->vt_entry_A4(leaving); // slot 41
	}
	Game::IsActive = false; // 0xA8E9A0
	WOL::Set_Away(false, EmptyMessage);
	return false;
}

// A co-operative game's network made again for the next mission: the
// interface (a LAN game a new IPXInterfaceClass in place of the old one)
// started; the player rows, the AI slots' colours, countries and
// difficulties and AIPlayers kept across the lobby's network start (they
// are copied in and out of the stack). False when the lobby's network did
// not start: the interface deleted.
bool Restart_Network()
{
	SessionClass & session = SessionClass::Instance;
	if (session.GameMode == 3) {
		WinsockInterfaceClass::Instance->Close_Sockets(); // 0x887628, slot 1
		if (WinsockInterfaceClass::Instance != nullptr) {
			delete WinsockInterfaceClass::Instance; // slot 0 with 1
		}
		WinsockInterfaceClass::Instance = nullptr;
		WinsockInterfaceClass::Instance = new (std::nothrow) IPXInterfaceClass(); // 0x3F310 bytes; 0x7B0D90
	}
	// The interface started unchecked (a failed allocation is called
	// through).
	bool start = true;
	if constexpr (Fixes::Enabled) {
		// (see FIX RestartInterfaceNull in Do_Win)
		start = WinsockInterfaceClass::Instance != nullptr;
	}
	if (start) {
		WinsockInterfaceClass::Instance->Init(); // 0x7B1DE0
	}
	GameOptionsType & config = session.Config;
	int const aiPlayers = config.AIPlayers; // 0xA8B274
	NodeNameType * rows[8];
	int colors[8];
	int countries[8];
	int difficulties[8];
	std::memcpy(rows, session.PlayerRowNodes, sizeof rows);                       // 0xA8DA90
	std::memcpy(colors, config.AISlots.Colors, sizeof colors);                    // 0xA8B2BC
	std::memcpy(countries, config.AISlots.Countries, sizeof countries);           // 0xA8B29C
	std::memcpy(difficulties, config.AISlots.Difficulties, sizeof difficulties);  // 0xA8B27C
	if (!NetShare::Init_Lobby_Network()) { // 0x5DB680
		if (WinsockInterfaceClass::Instance != nullptr) {
			delete WinsockInterfaceClass::Instance;
			WinsockInterfaceClass::Instance = nullptr;
		}
		return false;
	}
	config.AIPlayers = aiPlayers;
	std::memcpy(config.AISlots.Difficulties, difficulties, sizeof difficulties);
	std::memcpy(config.AISlots.Countries, countries, sizeof countries);
	std::memcpy(config.AISlots.Colors, colors, sizeof colors);
	std::memcpy(session.PlayerRowNodes, rows, sizeof rows);
	InputManagerClass::Instance->DoSomething(); // 0x87F770; 0x54F720
	return true;
}

// max(response time + 2, floor), the response time asked again when it
// is used (the comparison unsigned).
int Retry_Delta(unsigned floor)
{
	IPXManagerClass & ipx = IPXManagerClass::Instance; // 0xA8E9C0
	if (ipx.Global_Response_Time() + 2 < floor) { // 0x5424C0
		return static_cast<int>(floor);
	}
	return static_cast<int>(ipx.Global_Response_Time() + 2);
}

// A co-operative game's players connected and the network's timing set.
void Connect_Players()
{
	SessionClass & session = SessionClass::Instance;
	if (!Is_Cooperative(session)) {
		return;
	}
	session.CreateConnections(); // 0x697B70
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	if (session.GameMode == 3) {
		ipx.SetTiming(Retry_Delta(15), -1, 600, true); // 0x540C60
		ipx.SetGlobalTiming(Retry_Delta(60), -1, 600); // 0x540D10
	} else if (session.GameMode == 4 && session.PrecalcDesiredFrameRate == 0) { // 0xA8B570
		ipx.SetTiming(Retry_Delta(60), -1, 600, true);
	}
}

// The carried-over state applied, the tooltips, the map drawn.
void Resume_Play()
{
	EvadeClass::Instance.Do(); // 0x8A38E0; 0x4C6210
	if (ToolTipManager::GameInstance != nullptr) { // 0x887368
		ToolTipManager::GameInstance->SetState(GameOptionsClass::Instance.Tooltips); // 0xA8EB80; 0x7241A0
	}
	MapClass::Instance.Render(); // 0x87F7E8; GScreenClass::Render 0x4F4480
}

void Play_Movie(int movie)
{
	Game::PlayMovieByIndex(movie, -1, 1, 1, 1); // 0x5BF260
}

} // namespace

// gamemd 0x685670 Do_Win() (?)
void Do_Win()
{
	if constexpr (Library::Points) {
		// LIBRARY Delta4 SaveVariablesOnScenarioEnd= (Phobos 0.4).
		Library::Delta4::Scenario_Ended();
	}
	Leave_Game();
	Silence();
	Restore_Shell_Mode();
	SessionClass & session = SessionClass::Instance;
	if (session.GameMode != 0 && !Network_Score(0x7E8, 1)) {
		return;
	}

	ScenarioClass * scenario = ScenarioClass::Instance;
	Play_Movie(scenario->WinMovie); // +0x143C
	if ((Unsorted::RecordingFlag & 2) == 0) {
		InputManagerClass::Instance->DoSomething();
		if (!ScenarioClass::Instance->SkipScore) { // +0x34AE
			// The score object of no fields, which Presentation does not
			// read.
			ScoreClass score; // 0x6C8E70
			score.Presentation(); // 0x6C8E80
		}
		if (ScenarioClass::Instance->PostScoreMovie != -1) { // +0x1448
			Play_Movie(ScenarioClass::Instance->PostScoreMovie);
		}
		if (ScenarioClass::Instance->PreMapSelectMovie != -1) { // +0x144C
			Play_Movie(ScenarioClass::Instance->PreMapSelectMovie);
		}
		scenario = ScenarioClass::Instance;
		if (!CopyProtection::CheckProtectedData() || scenario->OneTimeOnly) { // 0x49F7A0; +0x34AF
			Game::IsActive = false;
			WWMouseClass::Instance->ShowCursor(); // slot 4
			return;
		}
		if (scenario->EndOfGame) { // +0x34AC
			if (scenario->CampaignIndex != -1) { // +0x34CC
				Play_Movie(CampaignClass::Array.Items[scenario->CampaignIndex]->FinalMovie); // 0xA83CFC; +0x29C
			}
			Show_Who_Was_Responsible(); // 0x4C3E30
			Game::IsActive = false;
			WWMouseClass::Instance->ShowCursor();
			return;
		}
		if (!Is_Cooperative(session)) {
			scenario = ScenarioClass::Instance;
			if (scenario->SkipMapSelect) { // +0x34B0
				// Global variable 1's value (+0x1CD9) picks the other one.
				char const * const next = scenario->GlobalVariables[1].Value ? scenario->AltNextScenario // +0x108
					: scenario->NextScenario; // +0x04
				Seam::Next_Mission(scenario, next); // 0x5ADE20
			} else {
				WWMouseClass::Instance->ShowCursor();
				Seam::Map_Selection(scenario); // 0x5ADD10
				WWMouseClass::Instance->HideCursor();
			}
		}
		InputManagerClass::Instance->DoSomething();
	}
	WWMouseClass::Instance->ShowCursor();
	EvadeClass::Instance.Capture(); // 0x4C6180
	++ScenarioClass::Instance->TechLevel; // +0x1254
	// FIX RestartInterfaceNull: in the co-operative restart (Restart_Network,
	// inline here and in Do_Lose) the executable starts the interface
	// through WinsockInterfaceClass::Instance unchecked (a fault when there
	// is none); this skips it.
	if (Is_Cooperative(session) && !Restart_Network()) {
		// The mouse is not shown on this way out.
		Game::IsActive = false;
		return;
	}
	Game::IsActive = CopyProtection::CheckProtectedData();
	if (!Game::IsActive) {
		WWMouseClass::Instance->ShowCursor();
		return;
	}
	// Started again until it starts (with its briefing).
	while (!ScenarioClass::StartScenario(ScenarioClass::Instance->FileName, true, ScenarioClass::Instance->CampaignIndex)) { // 0x683AB0; +0x125C, +0x34CC
	}
	Connect_Players();
	Resume_Play();
	Fade_Palette_To(FileSystem::TEMPERAT_PAL, 7, &Game::CallBack); // 0x885780; 0x4A3C30
}

// gamemd 0x685DC0 Do_Lose() (?)
void Do_Lose()
{
	if constexpr (Library::Points) {
		// LIBRARY Delta4 SaveVariablesOnScenarioEnd= (Phobos 0.4).
		Library::Delta4::Scenario_Ended();
	}
	Leave_Game();
	Restore_Shell_Mode();
	Silence();
	SessionClass & session = SessionClass::Instance;
	bool goOn = false;
	if (session.GameMode != 0) {
		if (!Network_Score(0x9BC, 0)) {
			return;
		}
		goOn = true;
	}

	Play_Movie(ScenarioClass::Instance->LoseMovie); // +0x1440
	Draw_Dialog_Frame(nullptr, true); // 0x52FEC0
	bool replay = goOn;
	if (session.GameMode == 0 && (Unsorted::RecordingFlag & 2) == 0) {
		// The three texts are looked up last to first.
		WideChar const * const no = StringTable::LoadString("TXT_NO", nullptr, SourceFile, 0x9FF);   // 0x829F1C
		WideChar const * const yes = StringTable::LoadString("TXT_YES", nullptr, SourceFile, 0x9FF); // 0x829F14
		WideChar const * const ask = StringTable::LoadString("TXT_TO_REPLAY", nullptr, SourceFile, 0x9FF); // 0x83DB24
		WWMessageBox box(u" "); // the caption at 0x82083C
		// LIBRARY Delta3: a third button, Load Game; a game loaded from it
		// is played on.
		replay = (Library::Points ? Library::Delta3::Retry_Answer(box, ask, yes, no)
			: box.Process(ask, yes, no, nullptr, false)) == 0 || goOn; // 0x5D3490
		if constexpr (Library::Points) {
			if (Library::Delta3::Retry_Loaded()) {
				Resume_Play();
				return;
			}
		}
	}
	if (!replay) {
		Game::IsActive = false;
		return;
	}
	if (session.GameMode == 4) {
		WOL::Set_Away(true, StringTable::LoadString("TXT_AWAY_LOADING", nullptr, SourceFile, 0xA06)); // 0x8262F0
	}
	if (Is_Cooperative(session) && !Restart_Network()) {
		Game::IsActive = false;
	} else {
		// Started once, without its briefing.
		ScenarioClass::StartScenario(ScenarioClass::Instance->FileName, false, ScenarioClass::Instance->CampaignIndex); // 0x683AB0
		Connect_Players();
		Resume_Play();
	}
	if (session.GameMode == 4) {
		WOL::Set_Away(false, EmptyMessage);
	}
}

// gamemd 0x6863E0 Do_Restart() (?)
void Do_Restart()
{
	OwnerDraw::LoadFrame(); // 0x72DDB0
	Restore_Shell_Mode();
	Game::ScenarioStarted = false;    // 0xA8ED5C
	Unsorted::TacticalActive = false; // 0xA8E378
	if (ToolTipManager::GameInstance != nullptr) { // 0x887368
		ToolTipManager::GameInstance->SetState(false); // 0x7241A0
	}
	CDTimerClass & elapsed = ScenarioClass::Instance->ElapsedTimer; // 0xA8B230; +0x614
	if (elapsed.StartTime != -1) {
		int const now = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
		int const started = elapsed.StartTime;
		elapsed.StartTime = -1;
		elapsed.TimeLeft += now - started; // +0x61C
	}
	Game::StopInGameMovies(); // 0x5BF450
	// A countdown of 60 ticks on the system timer (the stack timer is
	// started twice: first with 0, then a temporary of 60 copied over it).
	CDTimerClass wait;
	wait.StartTime = static_cast<int>(SystemTimer::GetTime());
	wait.TimeLeft = 0;
	wait.StartTime = static_cast<int>(SystemTimer::GetTime());
	wait.TimeLeft = 60;
	ThemeClass::Instance.Stop(true); // 0xA83D10; 0x720EA0
	Audio::StopEffects();            // 0x406E80
	VocClass::StopAllTracked();      // 0x750FA0
	VoxClass::Stop(true);            // 0x7529A0
	VoxClass::HaltSecondStream();    // 0x752CA0
	DisplayClass::Instance.SetCursor(0, false); // 0x87F7E8; 0x5BDA80
	InputManagerClass::Instance->DoSomething(); // 0x87F770; 0x54F720
	// The same scenario started once, without its briefing.
	ScenarioClass::StartScenario(ScenarioClass::Instance->FileName, false, ScenarioClass::Instance->CampaignIndex); // 0x683AB0; +0x125C, +0x34CC
	EvadeClass::Instance.Do(); // 0x8A38E0; 0x4C6210
	while (wait.GetSystemTimeLeft() > 0) {
		Game::CallBack(); // 0x48D080
	}
	InputManagerClass::Instance->DoSomething();
	if (ToolTipManager::GameInstance != nullptr) {
		ToolTipManager::GameInstance->SetState(GameOptionsClass::Instance.Tooltips); // 0xA8EB80
	}
	MapClass::Instance.Render(); // 0x87F7E8; GScreenClass::Render 0x4F4480
}

// gamemd 0x686570 Do_Abort() (?)
void Do_Abort()
{
	Game::ScenarioStarted = false;    // 0xA8ED5C
	Unsorted::TacticalActive = false; // 0xA8E378
	CDTimerClass & elapsed = ScenarioClass::Instance->ElapsedTimer; // 0xA8B230; +0x614
	if (elapsed.StartTime != -1) {
		int const now = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
		int const started = elapsed.StartTime;
		elapsed.StartTime = -1;
		elapsed.TimeLeft += now - started; // +0x61C
	}
	ScenarioClass::Instance->TechLevel = 1; // +0x1254
	Game::StopInGameMovies(); // 0x5BF450
	InputManagerClass::Instance->DoSomething(); // 0x87F770; 0x54F720
	WWMouseClass::Instance->func_40(DSurface::Hidden, false); // 0x887640, slot 16; 0x88730C
	WWMouseClass::Instance->ReleaseMouse();                    // slot 5
	DisplayClass::Instance.SetCursor(0, false);                // 0x87F7E8; 0x5BDA80
	ThemeClass::Instance.Stop(true);                           // 0xA83D10; 0x720EA0
	AudioLevelsTag * const levels = SessionClass::PausedLevels; // 0x87E758, read at each use
	levels->Volume.FadeOut(); // 0x407070
	VoxClass::Play("EVA_BattleControlTerminated", 2, -1); // 0x83DB34; 0x752700
	SessionClass::PausedLevels->Volume.WaitForTarget(); // 0x4070B0
	// The announcer given up to 300 ticks of the tick stopwatch.
	int const deadline = TickStopwatch::Instance.Value() + 300; // 0x887338
	while (VoxClass::IsBusy()) { // 0x7529E0
		if (TickStopwatch::Instance.Value() >= deadline) {
			break;
		}
		Game::CallBack(); // 0x48D080
	}
	VoxClass::Stop(true);         // 0x7529A0
	VoxClass::HaltSecondStream(); // 0x752CA0
	Audio::StopEffects();         // 0x406E80
	VocClass::StopAllTracked();   // 0x750FA0
	SessionClass::PausedLevels->Volume.Set(0x4000); // 0x407150
	Restore_Shell_Mode();
	Game::IsActive = false; // 0xA8E9A0
}
