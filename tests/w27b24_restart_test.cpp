// The scenario restarted (Do_Restart 0x6863E0; wave 27, w27b24), on the
// failing StartScenario world of tests/w20a_startscenario_test.cpp (a
// random-map settings file that does not exist, Armageddon mode: the
// reader fails without clearing the scenario, shows its message box and
// leaves) and the chrono-effect Render of tests/w14a_render_test.cpp (no
// tactical pass, no tab layer; the map object's slot 17 asks the client
// rectangle, which answers 0). Expected values by hand from the
// disassembly: the frame loaded (already: nothing), the shell mode kept
// (the window and the shell sizes alike in height), ScenarioStarted and
// TacticalActive cleared, the game's tool tips switched off, the elapsed
// timer stopped (its ticks added), the in-game movies stopped, a 60-tick
// wait started, the music, effects, tracked voices and the announcer
// stopped, the cursor reset and the input queue emptied; StartScenario of
// the scenario's own FileName (upper-cased by it) without a briefing for
// its CampaignIndex; the carried-over state applied (EvadeClass::Do:
// global variables, money, Stage) after it; Game::CallBack until the wait
// is over (the clock here moves one tick an idle round, so 60 rounds in
// all, from the wait's start); the queue emptied again, the tips set to
// the options' Tooltips; the map rendered (the mouse's cursor saved and
// drawn on the composite surface, the tip drawn).
//
// Not covered: the shell mode change (Game::ChangeVideoMode needs a
// display), the frame's load (FrameLoaded unset needs the game's shapes)
// and a scenario that loads (a real map).
// VERIFIES 0x6863E0
#include "w24u_b_standins.h"
#include "w19l_callbackprobe.h"
#include "w13a_lastingrules.h"
#include "w13s_ddraw.h"

#include "audio/audiocontroller.h"
#include "display/displayclass.h"
#include "evade/evadeclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "pending/seams_media.h"
#include "platform/ime.h"
#include "platform/time.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "scenario/scenarioend.h"
#include "session/sessionclass.h"
#include "super/chronoscreeneffect.h"
#include "theme/themeclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/tooltipmanager.h"
#include "ui/wwmouseclass.h"

#include <csignal>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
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

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

std::vector<std::string> events;

// The clock: milliseconds, moved only by the idle rounds (one tick each).
unsigned Now = 0x200000;

unsigned Clock()
{
	return Now;
}

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void HideCursor() override { events.push_back("hide"); }
	void ShowCursor() override { events.push_back("show"); }
	void func_3C(Surface * surface, bool alternate) override
	{
		events.push_back(std::string("draw ") + (surface == DSurface::Composite ? "composite" : "other") + (alternate ? " 1" : " 0"));
	}
	void func_40(Surface * surface, bool alternate) override
	{
		events.push_back(std::string("save ") + (surface == DSurface::Composite ? "composite" : "other") + (alternate ? " 1" : " 0"));
	}
};

struct Tips : ToolTipManager
{
	void Draw(bool onSidebar) override { events.push_back(onSidebar ? "tip 1" : "tip 0"); }
};

int ClientRect(void *, LTRBStruct *)
{
	events.push_back("client rect");
	return 0;
}

void * Ime(void *, void *)
{
	return nullptr;
}

bool Global(int index)
{
	bool value = false;
	ScenarioClass::Instance->GetGlobalVariable(index, &value);
	return value;
}

void TestRestart()
{
	// The globals the function reads and writes, kept.
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	Surface * const savedHidden = DSurface::Hidden;
	Surface * const savedPrimary = DSurface::Primary;
	Surface * const savedComposite = DSurface::Composite;
	bool const savedFocused = DSurface::IsFocused;
	RectangleStruct const savedBounds = DSurface::WindowBounds;
	GameOptionsClass const savedOptions = GameOptionsClass::Instance;
	SessionClass & session = SessionClass::Instance;
	int const savedMode = session.GameMode;
	bool const savedScores = ThemeClass::ScoresPresent;
	bool const savedMusicOff = ThemeClass::MusicOff;
	bool const savedArmageddon = Unsorted::ArmageddonMode;
	RulesClass * const savedRules = RulesClass::Instance;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	ToolTipManager * const savedTips = ToolTipManager::GameInstance;
	auto * const savedClock = TimeGetTimeHandler;

	std::unique_ptr<ScenarioClass> const scenario(new ScenarioClass());
	ScenarioClass::Instance = scenario.get();
	Mouse mouse;
	WWMouseClass::Instance = &mouse;
	FakeDDSurface hiddenFake(16, 8);
	DSurface hidden(&hiddenFake);
	DSurface::Hidden = &hidden;
	FakeDDSurface primaryFake(16, 8);
	DSurface primary(&primaryFake);
	DSurface::Primary = &primary;
	BSurface composite(4, 4);
	DSurface::Composite = &composite;
	DSurface::IsFocused = true;
	DSurface::WindowBounds = RectangleStruct{0, 0, 640, 480};
	GameOptionsClass::Instance.ScreenWidth = 640;
	GameOptionsClass::Instance.ScreenHeight = 480;
	// The width differs, the height not: no mode change (both must differ).
	GameOptionsClass::Instance.ShellWidth = 800;
	GameOptionsClass::Instance.ShellHeight = 480;
	GameOptionsClass::Instance.Tooltips = true;
	ThemeClass::ScoresPresent = true;
	ThemeClass::MusicOff = false;
	Platform::ImeAssociateHandler = Ime;
	Platform::ClientRectHandler = ClientRect;
	Unsorted::ArmageddonMode = true;
	W13a::UseLastingRules();
	// What the game's rules always have: the three TeamDelays (the
	// handicap reads the difficulty's).
	while (RulesClass::Instance->TeamDelays.Count < 3) {
		RulesClass::Instance->TeamDelays.AddItem(600);
	}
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
	ChronoScreenEffect::Status = 1; // Render without the tactical passes
	Tips tips;
	tips.IsActive = true;
	ToolTipManager::GameInstance = &tips;
	TimeGetTimeHandler = Clock;

	// The player the carried-over state goes to.
	HouseTypeClass & country = *new HouseTypeClass("W27B24R"); // never deleted
	country.IncomeMult = 1.0f;
	HouseClass & player = *new HouseClass(); // never deleted
	player.Type = &country;
	player.Balance = 1000;
	player.StartingCredits = 300;
	HouseClass::CurrentPlayer = &player;
	EvadeClass & evade = EvadeClass::Instance;
	EvadeClass const savedEvade = evade;
	evade.CarryOverGlobals[3] = 1;
	evade.CarryOverMoney = 400;
	evade.CarryOverStage = 7;
	scenario->CarryOverMoney = 0.25;
	scenario->CarryOverCap = -1;

	// The scenario as it was: a campaign map of the generator, running.
	session.GameMode = 0;
	std::strcpy(scenario->FileName, "w27b24r.sed");
	scenario->CampaignIndex = -1;
	Game::ScenarioStarted = true;
	Unsorted::TacticalActive = true;
	unsigned const start = Now >> 4;
	scenario->ElapsedTimer.StartTime = static_cast<int>(start) - 25;
	scenario->ElapsedTimer.TimeLeft = 100;
	InputManagerClass::Instance->Put_Element(0x41);

	// The idle rounds: each moves the clock one tick and notes what was
	// done by then.
	int idles = 0;
	int idlesBeforeEvade = 0;
	bool tipsOffWhileIdle = true;
	bool flagsClearWhileIdle = true;
	CallBackProbe::ClockProbe probe([&]() {
		++idles;
		if (!Global(3)) {
			++idlesBeforeEvade;
		}
		tipsOffWhileIdle = tipsOffWhileIdle && !tips.IsActive;
		flagsClearWhileIdle = flagsClearWhileIdle && !Game::ScenarioStarted && !Unsorted::TacticalActive;
		Now += 16;
		events.push_back("idle");
	});

	Do_Restart();

	Check("flags cleared", !Game::ScenarioStarted && !Unsorted::TacticalActive);
	Check("the elapsed timer stopped, its 25 ticks added", scenario->ElapsedTimer.StartTime == -1
		&& scenario->ElapsedTimer.TimeLeft == 125);
	Check("restarted: the FileName upper-cased, the campaign kept", std::strcmp(scenario->FileName, "W27B24R.SED") == 0
		&& scenario->CampaignIndex == -1 && scenario->IsRandom);
	Check("the music stopped", ThemeClass::Instance.CurrentTheme == -1);
	// 60 ticks from the wait's start, the start before StartScenario: every
	// idle round moves the clock, so exactly 60, the last after the
	// carried-over state.
	CheckIs("idle rounds: 60", idles, 60);
	Check("idle rounds after the carried-over state", idlesBeforeEvade < idles);
	Check("idle: the tips off, the flags cleared", tipsOffWhileIdle && flagsClearWhileIdle);
	Check("carried over: global 3, money 100, Stage 7", Global(3) && !Global(2) && player.Balance == 1100
		&& player.StartingCredits == 400 && scenario->Stage == 7);
	Check("the tips back on (Tooltips)", tips.IsActive);
	Check("the input queue emptied", InputManagerClass::Instance->Is_Buffer_Empty());
	// The order: the cursor hidden and shown by StartScenario, its box
	// shown (the client rectangle), the idle rounds, then the render.
	std::vector<std::string> tail;
	std::size_t firstIdle = events.size();
	for (std::size_t i = 0; i < events.size(); ++i) {
		if (events[i] == "idle") {
			if (firstIdle == events.size()) {
				firstIdle = i;
			}
		} else if (firstIdle != events.size()) {
			tail.push_back(events[i]);
		}
	}
	Check("StartScenario before the idle rounds: hide, box, show", firstIdle >= 3 && events[0] == "hide"
		&& events[1] == "client rect" && events[2] == "show");
	Check("the render last: cursor saved, tip, cursor drawn, slot 17",
		tail == std::vector<std::string>{"save composite 0", "tip 0", "draw composite 0", "client rect"});

	// Back as it was.
	evade = savedEvade;
	ChronoScreenEffect::Status = 0;
	TimeGetTimeHandler = savedClock;
	HouseClass::CurrentPlayer = savedPlayer;
	ToolTipManager::GameInstance = savedTips;
	Platform::ImeAssociateHandler = nullptr;
	Platform::ClientRectHandler = nullptr;
	ScenarioClass::Instance = savedScenario;
	WWMouseClass::Instance = savedMouse;
	DSurface::Hidden = savedHidden;
	DSurface::Primary = savedPrimary;
	DSurface::Composite = savedComposite;
	DSurface::IsFocused = savedFocused;
	DSurface::WindowBounds = savedBounds;
	GameOptionsClass::Instance = savedOptions;
	session.GameMode = savedMode;
	ThemeClass::ScoresPresent = savedScores;
	ThemeClass::MusicOff = savedMusicOff;
	Game::ScenarioStarted = false;
	Unsorted::TacticalActive = false;
	Unsorted::ArmageddonMode = savedArmageddon;
	RulesClass::Instance = savedRules;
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
	// The restart asks the CD check for the campaign's disc: the game runs
	// without CDs here (the -CD switch).
	Seam::Media_NoCD = true;
	alarm(60); // a wait that never ends fails instead of hanging
	mkdir("w27b24_restart_test.d", 0755);
	if (chdir("w27b24_restart_test.d") != 0) {
		std::printf("FAIL cannot enter w27b24_restart_test.d\n");
		return 1;
	}
	TestRestart();
	if (chdir("..") == 0) {
		rmdir("w27b24_restart_test.d");
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
