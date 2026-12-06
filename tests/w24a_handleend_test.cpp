// VERIFIES 0x55CFD0
// VERIFIES 0x686570
//
// Wave 24a: the end of a round (Game::Handle_End 0x55CFD0) and the abort
// it runs on ExitRequested (Do_Abort 0x686570). Expected values by hand
// from the disassembly: with no flag set the answer is !Game::IsActive and
// nothing else happens, except that every 0x400th frame without the
// protected data queues a Destruct event of the player's house on
// EventClass::OutList; an exit clears the four flags and InMainLoop, runs
// the abort (the scenario's clock stopped, TechLevel 1, the mouse let go:
// slot 16 on DSurface::Hidden and ReleaseMouse, the paused volume full
// again, Game::IsActive cleared) and answers true, Suspended back where it
// was; a win in a campaign without the protected data runs Do_Win (its
// early end: the mouse shown) with the flags cleared.
//
// Not pinned: the restart (Do_Restart 0x6863E0 starts the scenario again,
// a real load), the Internet game's route server shutdown, the
// statistics.
#include "fakes.h"
#include "w15a_peek.h"

#include "audio/volumestruct.h"
#include "file/rawfileclass.h"
#include "mix/mixfileclass.h"
#include "ui/ownerdraw.h"
#include "convert/convertclass.h"
#include "copyprotection/copyprotection.h"
#include "event/eventclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/systemtimer.h"
#include "scenario/scenarioclass.h"
#include "scenario/scenarioend.h"
#include "session/sessionclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdio>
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
// S ShowCursor.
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

// The ten frame shapes and three shell palettes OwnerDraw::ReloadFrame
// reads (the exit and the win reload the frame; its layout reads the
// shapes' sizes unchecked, as the executable does), written into this
// test's own directory.
char const * const shapeNames[10] = {"SDBTNANM.SHP", "SDMPBTN.SHP", "SDWRNTMP.SHP", "MNSCRNS.SHP", "MNSCRNL.SHP",
	"SDTP.SHP", "SDBTNBKGD.SHP", "SDBTM.SHP", "LWSCRNS.SHP", "LWSCRNL.SHP"};
char const * const paletteNames[3] = {"SHELL.PAL", "SHELL2.PAL", "SDBTNANM.PAL"};

void Write(char const * name, void const * bytes, int count)
{
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(bytes, count);
	file.Close();
}

void WriteFrameFiles()
{
	short const header[4] = {0, 168, 50, 1};
	for (char const * name : shapeNames) {
		Write(name, header, sizeof(header));
	}
	unsigned char const palette[768] = {};
	for (char const * name : paletteNames) {
		Write(name, palette, sizeof(palette));
	}
}

void RemoveFrameFiles()
{
	for (char const * name : shapeNames) {
		RawFileClass(name).DeleteFile();
	}
	for (char const * name : paletteNames) {
		RawFileClass(name).DeleteFile();
	}
}

char Good[] = "UIDATA,3DDATA,MAPS";
char Bad[] = "W24A";

} // namespace

int main()
{
	// The archives' CD check (CD::ForceAvailable) asks for no disc, as
	// Bootstrap has it for the game's own archives.
	Game::RequiredCD = -2;
	mkdir("w24a_handleend.d", 0755);
	if (chdir("w24a_handleend.d") != 0) {
		std::printf("FAIL the test directory\n");
		return 1;
	}
	WriteFrameFiles();
	static RulesClass rules;
	RulesClass::Instance = &rules;
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	Mouse mouse;
	WWMouseClass::Instance = &mouse;
	int window = 0;
	Game::hWnd = &window;
	W15aPeek::Queue input([](Platform::Message *, void *, unsigned, unsigned, unsigned) { return 0; });
	BSurface hidden(64, 64);
	DSurface::Hidden = &hidden;
	// The frame's drawers are made for the alternate surface, laid out for
	// 640 by 480.
	BSurface alternate(8, 8);
	ScreenSurface::Alternate = &alternate;
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	static InputManagerClass manager;
	InputManagerClass::Instance = &manager;
	AudioLevelsTag levels;
	SessionClass::PausedLevels = &levels;
	HouseTypeClass country;
	country.IncomeMult = 1.0f;
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	house->ArrayIndex = 5;
	HouseClass::CurrentPlayer = house.get();
	WinsockInterfaceClass::Instance = nullptr;
	// One size the same: no video mode change.
	DSurface::WindowBounds.Width = 800;
	DSurface::WindowBounds.Height = 600;
	GameOptionsClass::Instance.ShellWidth = 640;
	GameOptionsClass::Instance.ShellHeight = 600;
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;
	session.MPGameMode = nullptr;
	session.Suspended = 0;

	auto const fresh = [&] {
		Game::IsActive = true;
		Game::ScenarioStarted = true;
		Unsorted::TacticalActive = true;
		Game::InMainLoop = true;
		Game::PlayerWon = Game::PlayerLost = Game::RestartRequested = Game::ExitRequested = false;
		mouse.log.clear();
		mouse.surface = nullptr;
		mouse.alternate = true;
		scenario.TechLevel = 4;
		scenario.ElapsedTimer.StartTime = -1;
		scenario.ElapsedTimer.TimeLeft = 0;
		levels.Volume.Target = 0;
		CopyProtection::ProtectedData = Good;
		EventClass::OutList.Count = 0;
		EventClass::OutList.Head = 0;
		EventClass::OutList.Tail = 0;
	};

	// No flag: the answer and nothing else (frame 1: no protection check).
	fresh();
	Unsorted::CurrentFrame = 1;
	CopyProtection::ProtectedData = Bad;
	Check("none: not over", !Game::Handle_End() && Game::IsActive && Game::InMainLoop && mouse.log.empty());
	Check("none: no event off the 0x400th frame", EventClass::OutList.Count == 0);
	Game::IsActive = false;
	Check("none: over once inactive", Game::Handle_End());

	// Frame 0x800 without the protected data: a Destruct event of house 5.
	fresh();
	Unsorted::CurrentFrame = 0x800;
	CopyProtection::ProtectedData = Bad;
	Check("protection: not over", !Game::Handle_End());
	Check("protection: one Destruct event of the player's house", EventClass::OutList.Count == 1
		&& EventClass::OutList.Tail == 1 && EventClass::OutList[0].Type == EventType::Destruct
		&& EventClass::OutList[0].HouseIndex == 5);
	// With the data: none.
	fresh();
	Unsorted::CurrentFrame = 0x400;
	Check("protection: none with the data", !Game::Handle_End() && EventClass::OutList.Count == 0);
	// A full queue takes no more.
	fresh();
	Unsorted::CurrentFrame = 0;
	CopyProtection::ProtectedData = Bad;
	EventClass::OutList.Count = 128;
	Game::Handle_End();
	Check("protection: a full queue unchanged", EventClass::OutList.Count == 128 && EventClass::OutList.Tail == 0);

	// An exit: the abort.
	fresh();
	Unsorted::CurrentFrame = 7;
	Game::ExitRequested = true;
	unsigned const before = static_cast<unsigned>(SystemTimer::GetTime());
	scenario.ElapsedTimer.StartTime = static_cast<int>(before);
	scenario.ElapsedTimer.TimeLeft = 3;
	bool const over = Game::Handle_End();
	unsigned const after = static_cast<unsigned>(SystemTimer::GetTime());
	Check("exit: over", over && !Game::IsActive);
	Check("exit: the flags and InMainLoop down", !Game::ExitRequested && !Game::InMainLoop && !Game::ScenarioStarted
		&& !Unsorted::TacticalActive);
	Check("exit: TechLevel 1", scenario.TechLevel == 1);
	Check("exit: the elapsed timer stopped", scenario.ElapsedTimer.StartTime == -1
		&& scenario.ElapsedTimer.TimeLeft >= 3 && scenario.ElapsedTimer.TimeLeft <= 3 + static_cast<int>(after - before));
	// LockUserInput (0x684240) hides the cursor first (the fake's count is
	// 0), then the abort's slot 16 and release.
	Check("exit: the cursor hidden, the mouse let go (slot 16 on the hidden surface, release)", mouse.log == "HFR"
		&& mouse.surface == DSurface::Hidden && !mouse.alternate);
	Check("exit: the paused volume full", levels.Volume.Target == (0x4000 << 16));
	Check("exit: Suspended back", session.Suspended == 0);

	// Do_Abort alone, the same effects.
	fresh();
	Do_Abort();
	Check("abort: alone", !Game::IsActive && scenario.TechLevel == 1 && mouse.log == "FR" && !Game::ScenarioStarted
		&& levels.Volume.Target == (0x4000 << 16));

	// A win in a campaign without the protected data: Do_Win's early end
	// (the mouse shown), the flags cleared.
	fresh();
	Unsorted::CurrentFrame = 9;
	Game::PlayerWon = true;
	scenario.SkipScore = true;
	scenario.WinMovie = -1;
	scenario.PostScoreMovie = -1;
	scenario.PreMapSelectMovie = -1;
	CopyProtection::ProtectedData = Bad;
	Check("win: over", Game::Handle_End() && !Game::IsActive);
	Check("win: the flags and InMainLoop down", !Game::PlayerWon && !Game::InMainLoop);
	Check("win: Do_Win's way out, the mouse shown", !mouse.log.empty() && mouse.log.back() == 'S');
	Check("win: Suspended back", session.Suspended == 0);

	CopyProtection::ProtectedData = Good;
	HouseClass::CurrentPlayer = nullptr;
	WWMouseClass::Instance = nullptr;
	DSurface::Hidden = nullptr;
	SessionClass::PausedLevels = nullptr;
	InputManagerClass::Instance = nullptr;
	OwnerDraw::UnloadFrame();
	ScreenSurface::Alternate = nullptr;
	RemoveFrameFiles();
	if (chdir("..") == 0) {
		rmdir("w24a_handleend.d");
	}
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w24a_handleend: all passed\n");
	return 0;
}
