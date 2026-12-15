#include "scenario/scenarioclass.h"

#include "campaign/campaignclass.h"
#include "cddrive/cd.h"
#include "cddrive/cddrivemanagerclass.h"
#include "display/displayclass.h"
#include "file/ccfileclass.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "movie/movie.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "runtime/systemtimer.h"
#include "scenario/dropshiploadout.h"
#include "session/multimission.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wolaway.h"
#include "theme/themeclass.h"
#include "ui/ownerdraw.h"
#include "ui/wwmouseclass.h"

#include <cctype>
#include <cstddef>

char ScenarioClass::unknown_A83E48[0x80] = {}; // 0xA83E48

namespace {

// The empty wide string at 0x887734 (WOL::Set_Away's message).
WideChar const EmptyMessage[] = {0};

// strcpy into FileName (inline rep movs, unbounded: a longer name runs on
// into the fields after it; see FIX StartScenarioFileNameBound), then
// _strupr (0x7DCFC4; the ASCII fold of the "C" locale) of what is there.
void Set_File_Name(char * field, std::size_t size, char const * name)
{
	std::size_t i = 0;
	for (; (!Fixes::Enabled || i + 1 < size) && name[i] != '\0'; ++i) {
		field[i] = name[i];
	}
	field[i] = '\0';
	for (char * c = field; *c != '\0'; ++c) {
		*c = static_cast<char>(std::toupper(static_cast<unsigned char>(*c)));
	}
}

// The leaving step of both answers: an Internet game clears WOL's away
// state (WOL::Set_Away 0x78ABF0 with false and the empty string).
void Leave()
{
	if (SessionClass::Instance.GameMode == 4) { // 0xA8B238
		WOL::Set_Away(false, EmptyMessage); // 0x887734
	}
}

} // namespace

// gamemd 0x683AB0 ScenarioClass::StartScenario(const char*, bool, int)
bool ScenarioClass::StartScenario(char const * name, bool briefing, int campaign)
{
	if ((name == nullptr || name[0] == '\0') && campaign != -1) {
		if (DisplayClass::unknown_A8ED5D) { // 0xA8ED5D, compared with 1
			name = unknown_A83E48; // 0xA83E48
		} else {
			name = CampaignClass::ArrayItems[campaign]->Scenario; // 0xA83CFC; +0x9C
		}
	}
	if constexpr (Fixes::Enabled) {
		// FIX StartScenarioNullName: the executable reads a null name
		// through null (a fault: no name and no campaign); this takes an
		// empty name.
		if (name == nullptr) {
			name = "";
		}
	}
	Instance->CampaignIndex = campaign; // 0xA8B230; +0x34CC
	Debug::Log("\n----- Starting scnenario: %s -----\n", name); // 0x83D8C4 (its spelling)
	Debug::Log("Player Count: %d\n", NodeNameType::Array.Count); // 0x83D8B0; 0xA8DA84
	// FIX StartScenarioFileNameBound: the executable copies the name into
	// FileName unbounded (strcpy), over the fields after it for a name that
	// does not fit; this cuts it at the field's end.
	Set_File_Name(Instance->FileName, sizeof(Instance->FileName), name); // +0x125C

	CDDriveManagerClass::SetRequiredCD(-1); // 0x4790B0
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	if (session.GameMode == 0) {
		int const index = Instance->CampaignIndex;
		if (index != -1) {
			CDDriveManagerClass::SetRequiredCD(CampaignClass::ArrayItems[index]->idxCD); // +0x98
		}
	} else {
		int const index = session.Config.ScenarioIndex; // 0xA8B254
		if (index != -1) {
			MultiMission const * const mission = session.MultiMission.Items[index]; // 0xA8B8CC, unchecked
			if (!mission->Allows_Players(CDDriveManagerClass::GetCurrentCDNumber(60))) { // 0x4790A0 (ECX 0x3C), 0x69AC30
				CDDriveManagerClass::SetRequiredCD(mission->First_Players()); // 0x69ACC0
			}
		}
	}

	++session.Suspended; // 0xA8DAB4
	CD check; // on the stack, its vtable (0x7E4C30) alone written
	if (!check.ForceAvailable(Game::RequiredCD)) { // 0x81C1D0; slot 0 (0x4790E0) called directly
		// Quirk kept: Suspended stays raised.
		Leave();
		return false;
	}
	--session.Suspended;
	WWMouseClass::Instance->HideCursor(); // 0x887640, slot 3

	{
		// The scenario file's own movie, before it is read: [Basic] Intro,
		// else Brief (INIClass::ReadMovie, -1 when absent).
		CCINIClass ini;        // the constructor inlined (vtable 0x7E1AF4)
		CCFileClass file(name); // 0x4739F0
		if (ini.ReadCCFile(&file, true, false) != 0) { // 0x4741F0
			int movie = ini.ReadMovie("Basic", "Intro", -1); // 0x4757D0; 0x82BF9C, 0x8241C0
			if (movie == -1) {
				movie = ini.ReadMovie("Basic", "Brief", -1); // 0x83D8A8
			}
			if (movie != -1) {
				ThemeClass::Instance.Stop(false); // 0xA83D10, 0x720EA0
				Game::PlayMovieByIndex(movie, -1, 1, 1, 1); // 0x5BF260
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma6 [Basic] LoadingTheme= (Ares 0.7).
			Library::Gamma6::Read_Map_Theme(&ini);
			// LIBRARY Delta4 [Basic] MCVRedeploys= (Phobos 0.4).
			Library::Delta4::Read_Map_Basic(&ini);
		}
		// The file's destructor (0x43AE50, 0x431B80) and the INI's (0x5256F0).
	}

	Debug::Log("Reading scenario: %s\n", name); // 0x83D890
	// LIBRARY Gamma6 LoadingTheme= (Ares 0.7): the mission's or the
	// country's.
	ThemeClass::Instance.Play((Library::Points ? Library::Gamma6::Loading_Theme(ThemeClass::Instance.FindIndex("LOADING"))
		: ThemeClass::Instance.FindIndex("LOADING"))); // 0x721210, 0x720BB0; 0x82C1BC
	if (!Read_Scenario(name)) { // 0x684620
		WWMouseClass::Instance->ShowCursor(); // slot 4
		Leave();
		return false;
	}

	// (A "%s.VQA" of BriefMovie's name, 0x83D888, is formatted here into a
	// buffer nothing reads: left out.)
	if (Instance->StartingDropships > 0) { // +0x34D0
		Dropship_Loadout(); // 0x4B6C30
	}
	if (briefing) {
		Game::PlayMovieByIndex(Instance->ActionMovie, -1, 1, 1, 1); // +0x1444
	}
	GameOptionsClass & options = GameOptionsClass::Instance; // 0xA8EB60
	if (DSurface::WindowBounds.Width != options.ScreenWidth || DSurface::WindowBounds.Height != options.ScreenHeight) { // 0x886FB8, 0x886FBC; 0xA8EB84, 0xA8EB88
		Debug::Log("Toggle display mode to %d x %d\n", options.ScreenWidth, options.ScreenHeight); // 0x83D868
		Game::ChangeVideoMode(options.ScreenWidth, options.ScreenHeight); // 0x560BF0
	}
	OwnerDraw::UnloadFrame(); // 0x72DEF0
	options.Set(); // 0x5FB160
	DSurface::Hidden->Fill(0); // 0x88730C, slot 6
	DisplayClass::UpdatePrimarySurface(true, DSurface::Hidden, nullptr); // 0x4F4780
	if constexpr (Library::Points) {
		// LIBRARY Delta4 ShowBriefing=, BriefingTheme= (Phobos 0.4).
		Library::Delta4::Startup_Briefing();
	}
	if (Instance->ElapsedTimer.StartTime == -1) { // +0x614
		Instance->ElapsedTimer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40 (the Clock word, +0x618, as its object)
	}
	if (Instance->ThemeIndex != -1) { // +0x1C70
		ThemeClass::Instance.Queue(Instance->ThemeIndex); // 0x720B20
	} else {
		ThemeClass::Instance.Stop(true); // 0x720EA0
	}
	OwnerDraw::DisableIME(); // 0x7781A0
	Game::ScenarioStarted = true;    // 0xA8ED5C
	Unsorted::TacticalActive = true; // 0xA8E378
	Leave();
	return true;
}

// Read_Scenario (0x684620) is in readscenario.cpp.
