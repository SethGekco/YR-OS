// The scenario reader's outer steps (wave 27b, batch 11). Expected values
// by hand from the disassembly:
// - ScenarioClass::Wait_For_Players_Loaded (0x684370): true at once for
//   game mode 0 or 5 (0xA8B238). Otherwise the clock read three times
//   (0x6C8C40; a resend timer of 300 and a give-up timer of 3600), the
//   progress screen's mean share (0x6433D0) kept, then a loop:
//   InputManagerClass::Check (0x54F000), Game::CallBack (0x48D080); in game
//   mode 1 with a modem (0xB72D20) whose status (slot 3) lacks 0x80, false;
//   the give-up timer run out: every node after the first whose player's
//   share is under 0.999 dropped, then false; a mean share of 0.9995 or
//   more: SessionClass::SetProgress (0x69AE90) with 100 (200 for a random
//   map) and true; else the give-up timer restarted at 7200 when the share
//   moved and the progress sent again every 60 ticks.
// - ScenarioClass::Read_Scenario_INI (0x686730; the name in ECX, a plain
//   `ret`): the CD (slot 0 of the CD object, 0x4790E0, with
//   Game::RequiredCD 0x81C1D0) asked first, false when it is not at hand
//   (the host's shim always has it); CurrentFrame (0xA8ED84) 0; the file
//   read into a CCINIClass (0x4741F0 with 1, 0): false when that fails,
//   the scenario's FileName left; else the name copied to FileName
//   (+0x125C) and ReadScenarioINI (0x686B20, ECX the INI, DL 0) answered.
// - ScenarioClass::Read_Scenario (0x684620): CurrentFrame 0, the loading
//   byte (+0x3598) set, ScenarioInit (0xA8E7AC) counted up; IsRandom
//   (+0x34BD) set when the last four characters are ".SED" (_stricmp);
//   in Armageddon mode (0xA8ED6B) no load screen; then Read_Scenario_INI
//   (not random) or MapSeedClass::Load (random; FileName the name after
//   it); without Shroud the map's shroud cleared. A failed read: the
//   palette faded, TXT_UNABLE_READ_SCENARIO in a message box, ScenarioInit
//   counted down, the loading byte cleared, false.
// The reads here fail: the files do not exist in the test's directory.
// The success half (a map read: ReadScenarioINI, the random map's
// generator) needs the scenario world, which this test does not build.
// VERIFIES 0x684370
// VERIFIES 0x686730
// VERIFIES 0x684620
#include "scenario/scenarioclass.h"

#include "display/displayclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "mapseed/mapseedclass.h"
#include "platform/cd.h"
#include "platform/time.h"
#include "platform/windowops.h"
#include "serial/winmodemclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/progressscreenclass.h"
#include "ui/wwmouseclass.h"
#include "w13a_lastingrules.h"
#include "w13s_ddraw.h"
#include "w19l_callbackprobe.h"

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

// The clock: each reading `Step` milliseconds after the last.
unsigned Now = 0;
unsigned Step = 0;
unsigned Clock()
{
	Now += Step;
	return Now;
}

struct Modem : WinModemClass
{
	unsigned Get_Modem_Status() override
	{
		++Asked;
		return Status;
	}
	unsigned Status = 0;
	int Asked = 0;
};

void TestWait(ScenarioClass & scenario)
{
	SessionClass & session = SessionClass::Instance;
	ProgressScreenClass & screen = ProgressScreenClass::Instance;
	int callbacks = 0;
	CallBackProbe::Probe probe([&] { ++callbacks; });
	NodeNameType self{};
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&self); // one node: SetProgress sends nothing
	InputManagerClass input;
	InputManagerClass * const savedInput = InputManagerClass::Instance;
	InputManagerClass::Instance = &input;
	TimeGetTimeHandler = Clock;
	bool const savedArmageddon = Unsorted::ArmageddonMode;
	Unsorted::ArmageddonMode = false;
	screen.TotalPlayers = 1;
	screen.MainProgress = 100.0;
	scenario.IsRandom = false;

	for (int mode : {0, 5}) {
		session.GameMode = mode;
		screen.PlayerProgresses[0] = 10.0;
		callbacks = 0;
		Check("wait: a game mode without others, true at once", scenario.Wait_For_Players_Loaded()
			&& callbacks == 0 && screen.PlayerProgresses[0] == 10.0);
	}

	// Everyone loaded (a mean share of 0.9996): one pass, then the
	// progress sent: player 0's share (99.96 %) raised to 100.
	session.GameMode = 3;
	Step = 16;
	screen.PlayerProgresses[0] = 99.96;
	callbacks = 0;
	Check("wait: loaded, true", scenario.Wait_For_Players_Loaded());
	Check("wait: loaded, one pass", callbacks == 1);
	Check("wait: loaded, the progress sent (100)", screen.PlayerProgresses[0] == 100.0);

	// The give-up timer run out on the first pass (the clock jumps a
	// minute and more a reading): false; one node, nobody dropped.
	Step = 0x10000;
	screen.PlayerProgresses[0] = 50.0;
	callbacks = 0;
	Check("wait: timed out, false", !scenario.Wait_For_Players_Loaded());
	Check("wait: timed out after one pass", callbacks == 1 && NodeNameType::Array.Count == 1
		&& screen.PlayerProgresses[0] == 50.0);

	// A modem game whose carrier is lost: false before the timers.
	Modem modem;
	WinModemClass * const savedModem = WinModemClass::Instance;
	WinModemClass::Instance = &modem;
	session.GameMode = 1;
	Step = 16;
	modem.Status = 0x7F;
	callbacks = 0;
	Check("wait: carrier lost, false", !scenario.Wait_For_Players_Loaded() && modem.Asked == 1 && callbacks == 1);
	modem.Status = 0x80;
	screen.PlayerProgresses[0] = 100.0;
	Check("wait: carrier there, loaded, true", scenario.Wait_For_Players_Loaded() && modem.Asked == 2);
	// Not a modem game: the modem is not asked.
	session.GameMode = 2;
	modem.Status = 0;
	Check("wait: game mode 2, the modem not asked", scenario.Wait_For_Players_Loaded() && modem.Asked == 2);
	WinModemClass::Instance = savedModem;

	TimeGetTimeHandler = nullptr;
	Step = 0;
	Unsorted::ArmageddonMode = savedArmageddon;
	InputManagerClass::Instance = savedInput;
	NodeNameType::Array.Clear();
	session.GameMode = 0;
}

struct Mouse : WWMouseClass
{
	int Hides = 0;
	int Shows = 0;
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void HideCursor() override { ++Hides; }
	void ShowCursor() override { ++Shows; }
};

int ClientRects = 0;

int ClientRect(void *, LTRBStruct *)
{
	++ClientRects;
	return 0;
}

void TestRead(ScenarioClass & scenario)
{
	// The failure path's world, as tests/w20a_startscenario_test.cpp
	// builds it: Armageddon mode (no load screen), lasting rules, a 16-bit
	// primary surface (no fade), the message box's frame laid out empty.
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;
	Mouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	Platform::ClientRectHandler = ClientRect;
	bool const savedFocused = DSurface::IsFocused;
	DSurface::IsFocused = true;
	RectangleStruct const savedBounds = DSurface::WindowBounds;
	DSurface::WindowBounds = RectangleStruct{0, 0, 640, 480};
	bool const savedArmageddon = Unsorted::ArmageddonMode;
	Unsorted::ArmageddonMode = true;
	RulesClass * const savedRules = RulesClass::Instance;
	W13a::UseLastingRules();
	Surface * const savedHidden = DSurface::Hidden;
	FakeDDSurface hiddenFake(16, 8);
	DSurface hidden(&hiddenFake);
	DSurface::Hidden = &hidden;
	Surface * const savedPrimary = DSurface::Primary;
	FakeDDSurface primaryFake(16, 8);
	DSurface primary(&primaryFake);
	DSurface::Primary = &primary;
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
	int const savedCD = Game::RequiredCD;

	// Read_Scenario_INI alone: the CD asked for, the frame counter reset,
	// no file.
	Game::RequiredCD = 3;
	int const cdRequests = Platform::CD_Requests;
	std::strcpy(scenario.FileName, "OLD");
	Unsorted::CurrentFrame = 55;
	Check("ini: no file, false", !scenario.Read_Scenario_INI("w27b11none.map", true));
	Check("ini: the CD asked for once", Platform::CD_Requests == cdRequests + 1 && Platform::CD_LastRequested == 3);
	Check("ini: the frame counter 0", Unsorted::CurrentFrame == 0);
	Check("ini: FileName left", std::strcmp(scenario.FileName, "OLD") == 0);
	Check("ini: no box", ClientRects == 0);

	// Read_Scenario of a map file: not random, Read_Scenario_INI fails.
	int const init = Unsorted::ScenarioInit;
	Unsorted::CurrentFrame = 55;
	scenario.IsRandom = true;
	scenario.unknown_3598 = 0xAB00;
	Check("read: a map file, false", !scenario.Read_Scenario("w27b11none.map"));
	Check("read: a map file, not random", !scenario.IsRandom);
	Check("read: the CD asked for again", Platform::CD_Requests == cdRequests + 2);
	Check("read: FileName left", std::strcmp(scenario.FileName, "OLD") == 0);
	Check("read: the frame counter 0", Unsorted::CurrentFrame == 0);
	Check("read: ScenarioInit back, the loading byte cleared", Unsorted::ScenarioInit == init
		&& scenario.unknown_3598 == 0xAB00);
	Check("read: the box shown", ClientRects == 1);

	// A random map's settings (".sEd" without case): the generator's
	// load fails, the name kept, the INI reader not asked.
	MapSeedClass & generator = MapSeedClass::Instance;
	int const savedSeed = generator.Seed;
	generator.Seed = 4321;
	Check("read: a random map, false", !scenario.Read_Scenario("w27b11none.sEd"));
	Check("read: a random map, random", scenario.IsRandom && generator.Seed == 4321);
	Check("read: a random map, the name kept", std::strcmp(scenario.FileName, "w27b11none.sEd") == 0);
	Check("read: a random map, no CD asked", Platform::CD_Requests == cdRequests + 2);
	Check("read: a random map, ScenarioInit back, the box shown", Unsorted::ScenarioInit == init
		&& (scenario.unknown_3598 & 0xFF) == 0 && ClientRects == 2);
	// ".SED" only as the last four characters.
	Check("read: .SED not at the end, false", !scenario.Read_Scenario("w27b11.sed.map"));
	Check("read: .SED not at the end, not random", !scenario.IsRandom && Platform::CD_Requests == cdRequests + 3);
	generator.Seed = savedSeed;

	Game::RequiredCD = savedCD;
	Platform::ClientRectHandler = nullptr;
	WWMouseClass::Instance = savedMouse;
	DSurface::IsFocused = savedFocused;
	DSurface::WindowBounds = savedBounds;
	Unsorted::ArmageddonMode = savedArmageddon;
	RulesClass::Instance = savedRules;
	DSurface::Primary = savedPrimary;
	DSurface::Hidden = savedHidden;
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
	mkdir("w27b11_readscenario_test.d", 0755);
	if (chdir("w27b11_readscenario_test.d") != 0) {
		std::printf("FAIL cannot enter w27b11_readscenario_test.d\n");
		return 1;
	}
	std::unique_ptr<ScenarioClass> const scenario(new ScenarioClass());
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = scenario.get();
	TestWait(*scenario);
	TestRead(*scenario);
	ScenarioClass::Instance = savedScenario;
	if (chdir("..") == 0) {
		rmdir("w27b11_readscenario_test.d");
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
