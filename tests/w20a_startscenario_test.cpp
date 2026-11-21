// A scenario started (wave 20a): ScenarioClass::StartScenario over the
// pending scenario reader (0x684620) and dropship loadout (0x4B6C30),
// which handlers stand in for. Expected values by hand from the
// disassembly of 0x683AB0: the name from the campaign (or the saved
// name at 0xA83E48), FileName upper-cased; the required CD -1, the
// campaign's (any disc counts as 2) or, in a multiplayer game, the map's
// first CD when the current disc (-1 here: no drive answers) is not on
// its list; the scenario file's [Basic] Intro, else Brief, played before
// the read (seen through GameOptionsClass::UnlockMovie, which every movie
// asked for passes: S03_F00e is Soviet 2, A05_F00e Allied 4, A07_F00e
// Allied 6); then, after a read that worked, the loadout when
// StartingDropships > 0, the ActionMovie with `briefing`, the hidden
// surface cleared and shown, the elapsed timer started when stopped, the
// theme queued (or the music stopped for -1), the IME detached and the
// two started flags set. An Internet game (GameMode 4) clears WOL's away
// flag on both exits. The CD shim always answers true here, so the
// failing CD path (Suspended left raised) is not reached.
// VERIFIES 0x683AB0
#include "scenario/scenarioclass.h"

#include "audio/audiocontroller.h"
#include "campaign/campaignclass.h"
#include "display/displayclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "movie/movie.h"
#include "platform/cd.h"
#include "platform/ime.h"
#include "platform/windowops.h"
#include "runtime/pending.h"
#include "runtime/systemtimer.h"
#include "session/multimission.h"
#include "session/sessionclass.h"
#include "session/wolaway.h"
#include "theme/themeclass.h"
#include "ui/wwmouseclass.h"
#include "w13s_ddraw.h"

#include <cstdio>
#include <cstring>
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

struct Mouse : WWMouseClass
{
	int Hides = 0;
	int Shows = 0;
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void HideCursor() override { ++Hides; }
	void ShowCursor() override { ++Shows; }
};

void WriteFile(char const * name, char const * text)
{
	std::FILE * file = std::fopen(name, "wb");
	std::fwrite(text, 1, std::strlen(text), file);
	std::fclose(file);
}

// What the handlers saw.
struct Seen
{
	int Reads = 0;
	std::string Name;
	int ThemeAtRead = 0;
	int SuspendedAtRead = 0;
	bool Answer = true;
	int Loadouts = 0;
	int ImeCalls = 0;
	void * ImeContext = reinterpret_cast<void *>(1);
	int ClientRects = 0;
};

Seen seen;

void * Ime(void *, void * context)
{
	++seen.ImeCalls;
	seen.ImeContext = context;
	return nullptr;
}

int ClientRect(void *, LTRBStruct *)
{
	++seen.ClientRects;
	return 0; // UpdatePrimarySurface stops there
}

void ResetState(ScenarioClass & scenario)
{
	seen = Seen{};
	ThemeClass & theme = ThemeClass::Instance;
	theme.CurrentTheme = 7;
	theme.LastTheme = 7;
	theme.QueuedTheme = 7;
	GameOptionsClass::Instance.LastUnlockedSovMovie = -1;
	GameOptionsClass::Instance.LastUnlockedAllMovie = -1;
	Game::ScenarioStarted = false;
	Unsorted::TacticalActive = false;
	WOL::IsAway = true;
	scenario.ElapsedTimer.StartTime = -1;
	scenario.CampaignIndex = 99;
	std::strcpy(scenario.FileName, "OLD");
}

void TestStart()
{
	// The globals the function reads and writes, kept.
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	Surface * const savedHidden = DSurface::Hidden;
	RectangleStruct const savedBounds = DSurface::WindowBounds;
	GameOptionsClass const savedOptions = GameOptionsClass::Instance;
	SessionClass & session = SessionClass::Instance;
	int const savedMode = session.GameMode;
	int const savedIndex = session.Config.ScenarioIndex;
	int const savedSuspended = session.Suspended;
	int const savedCD = Game::RequiredCD;
	bool const savedScores = ThemeClass::ScoresPresent;
	bool const savedMusicOff = ThemeClass::MusicOff;
	AudioDeviceTag * const savedDevice = Audio::Device;
	bool const savedRestored = DisplayClass::unknown_A8ED5D;

	std::unique_ptr<ScenarioClass> const scenario(new ScenarioClass());
	ScenarioClass::Instance = scenario.get();
	Mouse mouse;
	WWMouseClass::Instance = &mouse;
	FakeDDSurface hiddenFake(16, 8);
	DSurface hidden(&hiddenFake);
	DSurface::Hidden = &hidden;
	bool const savedFocused = DSurface::IsFocused;
	DSurface::IsFocused = true; // a full-screen surface is filled only while the game has the focus
	DSurface::WindowBounds = RectangleStruct{0, 0, 640, 480};
	GameOptionsClass::Instance.ScreenWidth = 640;
	GameOptionsClass::Instance.ScreenHeight = 480;
	// The theme player answers only with music files and a device.
	static AudioDeviceTag device;
	Audio::Device = &device;
	ThemeClass::ScoresPresent = true;
	ThemeClass::MusicOff = false;
	Platform::ImeAssociateHandler = Ime;
	Platform::ClientRectHandler = ClientRect;
	session.Suspended = 5;

	MovieInfo::Array.Clear();
	MovieInfo::Array.AddItem("S03_F00e");
	MovieInfo::Array.AddItem("A05_F00e");
	MovieInfo::Array.AddItem("A07_F00e");
	WriteFile("w20aintro.map", "[Basic]\nIntro=S03_F00e\nBrief=A05_F00e\n");
	WriteFile("w20abrief.map", "[Basic]\nBrief=A05_F00e\n");

	// Left undeleted (taken out of Array at the end): its destructor
	// announces the pointer gone to the rules, which this test does not
	// have.
	CampaignClass & campaign = *new CampaignClass("W20ACAMP");
	campaign.idxCD = 0;
	std::strcpy(campaign.Scenario, "w20aintro.map");
	int const campaignIndex = CampaignClass::Array.Count - 1;

	Pending::Handler read(0x684620, [](char const * name) -> bool {
		++seen.Reads;
		seen.Name = name;
		seen.ThemeAtRead = ThemeClass::Instance.CurrentTheme;
		seen.SuspendedAtRead = SessionClass::Instance.Suspended;
		// A theme as the scenario's reading would start one.
		ThemeClass::Instance.CurrentTheme = 9;
		ThemeClass::Instance.LastTheme = 9;
		ThemeClass::Instance.QueuedTheme = 9;
		return seen.Answer;
	});
	Pending::Handler loadout(0x4B6C30, []() { ++seen.Loadouts; });

	// 1. A campaign: the campaign's scenario, its CD, the Intro movie.
	ResetState(*scenario);
	session.GameMode = 0;
	DisplayClass::unknown_A8ED5D = false;
	scenario->ThemeIndex = 3;
	scenario->StartingDropships = 1;
	scenario->ActionMovie = 2;
	hiddenFake.FillWords(0x1234);
	unsigned const before = SystemTimer::GetTime();
	bool const started = ScenarioClass::StartScenario(nullptr, false, campaignIndex);
	unsigned const after = SystemTimer::GetTime();
	Check("campaign: started", started);
	Check("campaign: the campaign's scenario read, as named", seen.Reads == 1 && seen.Name == "w20aintro.map");
	Check("campaign: CampaignIndex, FileName upper-cased", scenario->CampaignIndex == campaignIndex
		&& std::strcmp(scenario->FileName, "W20AINTRO.MAP") == 0);
	Check("campaign: the campaign's CD (0 counts as 2), asked for", Game::RequiredCD == 2 && Platform::CD_LastRequested == 2);
	Check("campaign: Suspended back before the read", seen.SuspendedAtRead == 5 && session.Suspended == 5);
	Check("campaign: the cursor hidden once, not shown", mouse.Hides == 1 && mouse.Shows == 0);
	Check("campaign: the Intro movie asked for, not Brief", GameOptionsClass::Instance.LastUnlockedSovMovie == 2
		&& GameOptionsClass::Instance.LastUnlockedAllMovie == -1);
	Check("campaign: the music stopped before the read", seen.ThemeAtRead == -1);
	Check("campaign: the loadout once", seen.Loadouts == 1);
	bool cleared = true;
	for (int y = 0; y < 8; ++y) {
		for (int x = 0; x < 16; ++x) {
			cleared = cleared && hiddenFake.Word(x, y) == 0;
		}
	}
	Check("campaign: the hidden surface cleared", cleared);
	Check("campaign: the hidden surface shown", seen.ClientRects == 1);
	Check("campaign: the timer started now", scenario->ElapsedTimer.StartTime != -1
		&& static_cast<unsigned>(scenario->ElapsedTimer.StartTime) >= before
		&& static_cast<unsigned>(scenario->ElapsedTimer.StartTime) <= after);
	Check("campaign: theme 3 queued, the read's theme kept", ThemeClass::Instance.QueuedTheme == 3
		&& ThemeClass::Instance.CurrentTheme == 9);
	Check("campaign: the IME detached", seen.ImeCalls == 1 && seen.ImeContext == nullptr);
	Check("campaign: started flags", Game::ScenarioStarted && Unsorted::TacticalActive);
	Check("campaign: not an Internet game, away kept", WOL::IsAway);

	// 2. The saved name (0xA83E48), a campaign without a CD, the briefing
	// movie, no theme (the music stopped), the timer running already.
	ResetState(*scenario);
	DisplayClass::unknown_A8ED5D = true;
	std::strcpy(ScenarioClass::unknown_A83E48, "w20asaved.map");
	campaign.idxCD = -1;
	scenario->ThemeIndex = -1;
	scenario->StartingDropships = 0;
	scenario->ElapsedTimer.StartTime = 77;
	Check("saved: started", ScenarioClass::StartScenario("", true, campaignIndex));
	Check("saved: the saved name", seen.Name == "w20asaved.map" && std::strcmp(scenario->FileName, "W20ASAVED.MAP") == 0);
	Check("saved: no CD", Game::RequiredCD == -1);
	Check("saved: no file, no Intro; the ActionMovie", GameOptionsClass::Instance.LastUnlockedSovMovie == -1
		&& GameOptionsClass::Instance.LastUnlockedAllMovie == 6);
	Check("saved: no loadout", seen.Loadouts == 0);
	Check("saved: the timer kept", scenario->ElapsedTimer.StartTime == 77);
	Check("saved: theme -1 stops the music", ThemeClass::Instance.CurrentTheme == -1
		&& ThemeClass::Instance.LastTheme == -1 && ThemeClass::Instance.QueuedTheme == -1);
	DisplayClass::unknown_A8ED5D = false;

	// 3. A name given: Brief when there is no Intro; a LAN game without a
	// map index keeps the CD at -1.
	ResetState(*scenario);
	session.GameMode = 3;
	session.Config.ScenarioIndex = -1;
	scenario->ThemeIndex = 3;
	Check("brief: started", ScenarioClass::StartScenario("w20abrief.map", false, -1));
	Check("brief: the name given, campaign -1", seen.Name == "w20abrief.map" && scenario->CampaignIndex == -1);
	Check("brief: CD -1", Game::RequiredCD == -1);
	Check("brief: the Brief movie", GameOptionsClass::Instance.LastUnlockedAllMovie == 4
		&& GameOptionsClass::Instance.LastUnlockedSovMovie == -1);
	Check("brief: a LAN game keeps the away flag", WOL::IsAway);

	// 4. An Internet game whose map is not on the current disc: its first
	// CD; the read fails.
	MultiMission mission(nullptr, u"Net", nullptr, false, nullptr, 2, 4); // CD list {-2}
	session.MultiMission.Clear();
	session.MultiMission.AddItem(&mission);
	ResetState(*scenario);
	session.GameMode = 4;
	session.Config.ScenarioIndex = 0;
	seen.Answer = false;
	mouse.Hides = 0;
	mouse.Shows = 0;
	Check("internet: the read fails", !ScenarioClass::StartScenario("w20anet.map", false, -1));
	Check("internet: the map's first CD", Game::RequiredCD == -2);
	Check("internet: the cursor hidden, then shown again", mouse.Hides == 1 && mouse.Shows == 1);
	Check("internet: away cleared", !WOL::IsAway);
	Check("internet: nothing after the read", !Game::ScenarioStarted && !Unsorted::TacticalActive && seen.ImeCalls == 0
		&& seen.ClientRects == 0 && scenario->ElapsedTimer.StartTime == -1);
	// A map that takes any disc (-1) leaves the CD at -1.
	mission.Players.Clear();
	mission.Players.AddItem(-1);
	ResetState(*scenario);
	seen.Answer = true;
	Check("internet, any disc: started", ScenarioClass::StartScenario("w20anet.map", false, -1));
	Check("internet, any disc: CD -1", Game::RequiredCD == -1);
	Check("internet, any disc: away cleared on success too", !WOL::IsAway && Game::ScenarioStarted);
	session.MultiMission.Clear();

	CampaignClass::Array.RemoveItem(campaignIndex);
	std::remove("w20aintro.map");
	std::remove("w20abrief.map");
	MovieInfo::Array.Clear();
	Platform::ImeAssociateHandler = nullptr;
	Platform::ClientRectHandler = nullptr;
	ScenarioClass::unknown_A83E48[0] = '\0';
	ScenarioClass::Instance = savedScenario;
	WWMouseClass::Instance = savedMouse;
	DSurface::Hidden = savedHidden;
	DSurface::IsFocused = savedFocused;
	DSurface::WindowBounds = savedBounds;
	GameOptionsClass::Instance = savedOptions;
	session.GameMode = savedMode;
	session.Config.ScenarioIndex = savedIndex;
	session.Suspended = savedSuspended;
	Game::RequiredCD = savedCD;
	ThemeClass::ScoresPresent = savedScores;
	ThemeClass::MusicOff = savedMusicOff;
	Audio::Device = savedDevice;
	DisplayClass::unknown_A8ED5D = savedRestored;
	Game::ScenarioStarted = false;
	Unsorted::TacticalActive = false;
}

} // namespace

int main()
{
	mkdir("w20a_startscenario_test.d", 0755);
	if (chdir("w20a_startscenario_test.d") != 0) {
		std::printf("FAIL cannot enter w20a_startscenario_test.d\n");
		return 1;
	}
	TestStart();
	if (chdir("..") == 0) {
		rmdir("w20a_startscenario_test.d");
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
