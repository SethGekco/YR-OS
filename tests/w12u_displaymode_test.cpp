// The display mode around a movie: ScenarioClass::ToggleDisplayMode (wave
// 12b, upper range).
// VERIFIES 0x6842F0
//
// Expected values by hand from the disassembly. The mode itself is set by
// Game::ChangeVideoMode (0x560BF0, converted in wave 15a), run windowed on
// the stage of tests/w15a_videostage.h: each change makes the surfaces
// once, at the size asked. To the game's size when either side of the
// window differs; to the shell's only when both differ.
#include "w10a_world.h"
#include "w15a_videostage.h"

#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "scenario/scenarioclass.h"

#include <cstdio>

using namespace W10a;

namespace {

W15aVideo::Stage * Video = nullptr;
int Before = 0;

void Window(int width, int height)
{
	DSurface::WindowBounds = RectangleStruct{0, 0, width, height};
	Before = Video->Allocations;
}

// The changes since Window, and the last size asked.
int Calls() { return Video->Allocations - Before; }
int Width() { return Video->AllocHidden.Width; }
int Height() { return Video->AllocHidden.Height; }

void TestToggle()
{
	W15aVideo::Stage stage;
	Video = &stage;
	DSurface::WindowedMode = true;
	GameOptionsClass & options = GameOptionsClass::Instance;
	options.ScreenWidth = 1024;
	options.ScreenHeight = 768;
	options.ShellWidth = 800;
	options.ShellHeight = 600;

	// To the game's mode.
	Window(800, 600);
	ScenarioClass::ToggleDisplayMode(true);
	Check("game: both sides differ, set", Calls() == 1 && Width() == 1024 && Height() == 768);
	Window(1024, 600);
	ScenarioClass::ToggleDisplayMode(true);
	Check("game: the height differs, set", Calls() == 1 && Width() == 1024 && Height() == 768);
	Window(800, 768);
	ScenarioClass::ToggleDisplayMode(true);
	Check("game: the width differs, set", Calls() == 1 && Width() == 1024 && Height() == 768);
	Window(1024, 768);
	ScenarioClass::ToggleDisplayMode(true);
	CheckIs("game: already so, nothing", Calls(), 0);

	// To the shell's: both sides must differ.
	Window(1024, 768);
	ScenarioClass::ToggleDisplayMode(false);
	Check("shell: both sides differ, set", Calls() == 1 && Width() == 800 && Height() == 600);
	Window(800, 768);
	ScenarioClass::ToggleDisplayMode(false);
	CheckIs("shell: the shell's width, another height: nothing (quirk)", Calls(), 0);
	Window(1024, 600);
	ScenarioClass::ToggleDisplayMode(false);
	CheckIs("shell: the shell's height, another width: nothing (quirk)", Calls(), 0);
	Window(800, 600);
	ScenarioClass::ToggleDisplayMode(false);
	CheckIs("shell: already so, nothing", Calls(), 0);

	options.ScreenWidth = 0;
	options.ScreenHeight = 0;
	options.ShellWidth = 0;
	options.ShellHeight = 0;
	Video = nullptr;
}

} // namespace

int main()
{
	static World world;
	TestToggle();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
