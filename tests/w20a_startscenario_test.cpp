// A scenario started (wave 20a): ScenarioClass::StartScenario. Since
// wave 20b the scenario reader (0x684620) and the random map's load
// (MapSeedClass::Load, 0x597A10) are real: the maps here are random-map
// settings files (.sed) that do not exist, so the load reads nothing and
// fails (a file that exists is read whatever its sections and the map is
// generated, which needs a whole generator world: tests/w20m_loader.h),
// in Armageddon mode (no load screen); the reader's
// failure path then fades the palette (a 16-bit primary surface: no fade)
// and shows TXT_UNABLE_READ_SCENARIO (no dialog resource here: the box
// draws its frame, shown once through the client rectangle, and answers
// at once). The success half of StartScenario (the dropship loadout
// 0x4B6C30, the ActionMovie, the hidden surface shown, the timer, the
// theme, the IME, the started flags) is no longer reached here. Expected values by hand from the
// disassembly of 0x683AB0: the name from the campaign (or the saved
// name at 0xA83E48), FileName upper-cased; the required CD -1, the
// campaign's (any disc counts as 2) or, in a multiplayer game, the map's
// first CD when the current disc (-1 here: no drive answers) is not on
// its list; no file, so no [Basic] Intro or Brief movie (seen through
// GameOptionsClass::UnlockMovie, which every movie asked for passes; the
// choice between the two needs a file the load then reads: not covered
// here since the load is real); the generator's branch copies the name as
// given into FileName after its load and leaves the generator's settings
// as they were; a failed read shows the cursor again and leaves. An Internet
// game (GameMode 4) clears WOL's away flag. The CD shim always answers true here, so the
// failing CD path (Suspended left raised) is not reached.
// VERIFIES 0x683AB0
#include "scenario/scenarioclass.h"

#include "audio/audiocontroller.h"
#include "campaign/campaignclass.h"
#include "display/displayclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "mapseed/mapseedclass.h"
#include "platform/cd.h"
#include "platform/ime.h"
#include "platform/windowops.h"
#include "runtime/systemtimer.h"
#include "session/multimission.h"
#include "session/sessionclass.h"
#include "session/wolaway.h"
#include "theme/themeclass.h"
#include "ui/ownerdraw.h"
#include "ui/wwmouseclass.h"
#include "w13a_lastingrules.h"
#include "w13s_ddraw.h"

#include <cstdio>
#include <cstring>
#include <memory>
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

// What the handlers saw.
struct Seen
{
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
	// The reader's failure path: Armageddon mode (no load screen), the
	// rules (Shroud on: the map stays shrouded), a 16-bit primary surface
	// (the palette fade answers at once).
	bool const savedArmageddon = Unsorted::ArmageddonMode;
	Unsorted::ArmageddonMode = true;
	RulesClass * const savedRules = RulesClass::Instance;
	W13a::UseLastingRules();
	Surface * const savedPrimary = DSurface::Primary;
	FakeDDSurface primaryFake(16, 8);
	DSurface primary(&primaryFake);
	DSurface::Primary = &primary;
	// The box's frame laid out empty, as in tests/w18a_messagebox_test.cpp.
	static RectangleStruct none{0, 0, 0, 0};
	RectangleStruct * const savedRects[6] = {OwnerDraw::MainScreenRect, OwnerDraw::SideTopRect,
		OwnerDraw::ButtonBackgroundRect, OwnerDraw::SmallButtonAnimRect, OwnerDraw::SideBottomRect,
		OwnerDraw::LowerScreenRect};
	int const savedBackgrounds = OwnerDraw::ButtonBackgroundCount;
	bool const savedFrameLoaded = OwnerDraw::FrameLoaded;
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	OwnerDraw::FrameLoaded = true;
	int const cdRequests = Platform::CD_Requests;

	// Left undeleted (taken out of Array at the end): its destructor
	// announces the pointer gone to the rules, which this test does not
	// have.
	CampaignClass & campaign = *new CampaignClass("W20ACAMP");
	campaign.idxCD = 0;
	std::strcpy(campaign.Scenario, "w20aintro.sed");
	int const campaignIndex = CampaignClass::Array.Count - 1;

	// The generator's settings, which a load that reads nothing leaves.
	MapSeedClass & generator = MapSeedClass::Instance;
	int const savedSeed = generator.Seed;
	int const savedWidth = generator.Width;
	generator.Seed = 1234;
	generator.Width = 3;

	// 1. A campaign: the campaign's scenario, its CD, the Intro movie.
	ResetState(*scenario);
	session.GameMode = 0;
	DisplayClass::unknown_A8ED5D = false;
	scenario->ThemeIndex = 3;
	scenario->StartingDropships = 1;
	scenario->ActionMovie = 2;
	int const initBefore = Unsorted::ScenarioInit;
	Check("campaign: the read fails", !ScenarioClass::StartScenario(nullptr, false, campaignIndex));
	Check("campaign: the campaign's scenario read on the generator, nothing read", scenario->IsRandom
		&& generator.Seed == 1234 && generator.Width == 3);
	// StartScenario upper-cases the name into FileName; the random map's
	// reader then keeps the name as given.
	Check("campaign: CampaignIndex, FileName the name read", scenario->CampaignIndex == campaignIndex
		&& std::strcmp(scenario->FileName, "w20aintro.sed") == 0);
	Check("campaign: a random map", scenario->IsRandom);
	Check("campaign: the campaign's CD (0 counts as 2), asked for once", Game::RequiredCD == 2
		&& Platform::CD_LastRequested == 2 && Platform::CD_Requests == cdRequests + 1);
	Check("campaign: Suspended back before the read", session.Suspended == 5);
	Check("campaign: the cursor hidden, then shown again", mouse.Hides == 1 && mouse.Shows == 1);
	Check("campaign: no file, no movie", GameOptionsClass::Instance.LastUnlockedSovMovie == -1
		&& GameOptionsClass::Instance.LastUnlockedAllMovie == -1);
	Check("campaign: the music stopped (the loading theme asked for: none here)", ThemeClass::Instance.CurrentTheme == -1);
	Check("campaign: the reader's count and loading byte given back", Unsorted::ScenarioInit == initBefore
		&& (scenario->unknown_3598 & 0xFF) == 0);
	// The message box's frame is shown once (UpdatePrimarySurface asks
	// for the client rectangle); nothing of the success half runs.
	Check("campaign: the box's frame shown, nothing after the read", seen.ClientRects == 1 && seen.ImeCalls == 0
		&& !Game::ScenarioStarted && !Unsorted::TacticalActive && scenario->ElapsedTimer.StartTime == -1);
	Check("campaign: not an Internet game, away kept", WOL::IsAway);

	// 2. The saved name (0xA83E48), a campaign without a CD: no file, no
	// movie (the ActionMovie belongs to the success half).
	ResetState(*scenario);
	DisplayClass::unknown_A8ED5D = true;
	std::strcpy(ScenarioClass::unknown_A83E48, "w20asaved.sed");
	campaign.idxCD = -1;
	scenario->ElapsedTimer.StartTime = 77;
	Check("saved: the read fails", !ScenarioClass::StartScenario("", true, campaignIndex));
	Check("saved: the saved name, read on the generator", scenario->IsRandom
		&& std::strcmp(scenario->FileName, "w20asaved.sed") == 0);
	Check("saved: no CD", Game::RequiredCD == -1);
	Check("saved: no file, no movie", GameOptionsClass::Instance.LastUnlockedSovMovie == -1
		&& GameOptionsClass::Instance.LastUnlockedAllMovie == -1);
	Check("saved: the timer kept", scenario->ElapsedTimer.StartTime == 77);
	DisplayClass::unknown_A8ED5D = false;

	// 3. A name given; a LAN game without a map index keeps the CD at -1.
	ResetState(*scenario);
	session.GameMode = 3;
	session.Config.ScenarioIndex = -1;
	Check("brief: the read fails", !ScenarioClass::StartScenario("w20abrief.sed", false, -1));
	Check("brief: the name given, campaign -1", std::strcmp(scenario->FileName, "w20abrief.sed") == 0
		&& scenario->CampaignIndex == -1);
	Check("brief: CD -1", Game::RequiredCD == -1);
	Check("brief: no file, no movie", GameOptionsClass::Instance.LastUnlockedAllMovie == -1
		&& GameOptionsClass::Instance.LastUnlockedSovMovie == -1);
	Check("brief: a LAN game keeps the away flag", WOL::IsAway);

	// 4. An Internet game whose map is not on the current disc: its first
	// CD.
	MultiMission mission(nullptr, u"Net", nullptr, false, nullptr, 2, 4); // CD list {-2}
	session.MultiMission.Clear();
	session.MultiMission.AddItem(&mission);
	ResetState(*scenario);
	session.GameMode = 4;
	session.Config.ScenarioIndex = 0;
	mouse.Hides = 0;
	mouse.Shows = 0;
	Check("internet: the read fails", !ScenarioClass::StartScenario("w20anet.sed", false, -1));
	Check("internet: the map's first CD", Game::RequiredCD == -2);
	Check("internet: the cursor hidden, then shown again", mouse.Hides == 1 && mouse.Shows == 1);
	Check("internet: away cleared", !WOL::IsAway);
	// A map that takes any disc (-1) leaves the CD at -1.
	mission.Players.Clear();
	mission.Players.AddItem(-1);
	ResetState(*scenario);
	Check("internet, any disc: the read fails", !ScenarioClass::StartScenario("w20anet.sed", false, -1));
	Check("internet, any disc: CD -1", Game::RequiredCD == -1);
	Check("internet, any disc: away cleared", !WOL::IsAway);
	session.MultiMission.Clear();

	CampaignClass::Array.RemoveItem(campaignIndex);
	generator.Seed = savedSeed;
	generator.Width = savedWidth;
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
	Unsorted::ArmageddonMode = savedArmageddon;
	RulesClass::Instance = savedRules;
	DSurface::Primary = savedPrimary;
	OwnerDraw::MainScreenRect = savedRects[0];
	OwnerDraw::SideTopRect = savedRects[1];
	OwnerDraw::ButtonBackgroundRect = savedRects[2];
	OwnerDraw::SmallButtonAnimRect = savedRects[3];
	OwnerDraw::SideBottomRect = savedRects[4];
	OwnerDraw::LowerScreenRect = savedRects[5];
	OwnerDraw::ButtonBackgroundCount = savedBackgrounds;
	OwnerDraw::FrameLoaded = savedFrameLoaded;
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
