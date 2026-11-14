// SessionClass::Pause (wave 15a), Resume's counterpart, and the empty
// routine it calls first.
// VERIFIES 0x69BB40 (SessionClass::Pause)
// VERIFIES 0x532130 (Game::PauseStub)
//
// Expected values by hand from the disassembly: nothing unless a frame is
// running; otherwise the flag cleared, the saved game speed put back and
// forgotten (left alone when none is saved, -1), the in-game movies
// deleted, the announcer reset (VoxClass::Reset clears PauseCount and
// DisableCount), the level set at PausedLevels set to full at once, the
// game's tooltips switched off (when there is a manager), the mouse
// released when captured and then hidden once, and the input unlock frame
// cleared.
#include "fakes.h"

#include "audio/volumestruct.h"
#include "audio/voxclass.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "movie/movie.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "ui/tooltipmanager.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

// The mouse's slots 3 to 5 noted in order (H hide, S show, R release); the
// hide count and the capture flag kept as the real ones keep them.
struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void HideCursor() override
	{
		Calls += 'H';
		--RefCount;
	}
	void ShowCursor() override
	{
		Calls += 'S';
		++RefCount;
	}
	void ReleaseMouse() override
	{
		Calls += 'R';
		Captured = false;
	}
	std::string Calls;
};

int deleted = 0;

struct Movie : FakeMovieHandle
{
	~Movie() override { ++deleted; }
};

void TestPause()
{
	SessionClass & session = SessionClass::Instance;
	Mouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	AudioLevelsTag levels{};
	SessionClass::PausedLevels = &levels;
	ToolTipManager tips{};
	int const savedSpeed = GameOptionsClass::Instance.GameSpeed;

	// No frame running: nothing at all.
	session.InGameFrameActive = false;
	SessionClass::SavedGameSpeed = 5;
	GameOptionsClass::Instance.GameSpeed = 2;
	ScenarioClass::InputUnlockFrame = 77;
	ToolTipManager::GameInstance = &tips;
	tips.IsActive = true;
	mouse.Captured = true;
	session.Pause();
	Check("not running: speed and saved speed alone", GameOptionsClass::Instance.GameSpeed == 2
		&& SessionClass::SavedGameSpeed == 5);
	Check("not running: the mouse untouched", mouse.Calls.empty() && mouse.Captured);
	Check("not running: the tips and the unlock frame alone", tips.IsActive && ScenarioClass::InputUnlockFrame == 77);
	Check("not running: the levels alone", levels.Volume.Target == 0);

	// A frame running, a speed saved, a movie playing, the announcer
	// paused, the mouse captured.
	session.InGameFrameActive = true;
	Game::InGameMovies.AddItem(new Movie);
	Game::InGameMovies.AddItem(new Movie);
	VoxClass::PauseCount = 2;
	VoxClass::DisableCount = 1;
	session.Pause();
	Check("running: the flag cleared", !session.InGameFrameActive);
	Check("running: the saved speed put back and forgotten", GameOptionsClass::Instance.GameSpeed == 5
		&& SessionClass::SavedGameSpeed == -1);
	Check("running: the movies deleted, the list emptied", deleted == 2 && Game::InGameMovies.Count == 0);
	Check("running: the announcer reset", VoxClass::PauseCount == 0 && VoxClass::DisableCount == 0);
	Check("running: the level set to full at once",
		levels.Volume.Target == 0x4000 << 16 && (levels.Volume.Flags & VolumeStruct::Immediate) != 0);
	Check("running: the tips switched off", !tips.IsActive);
	Check("running: released, then hidden", mouse.Calls == "RH" && !mouse.Captured && mouse.RefCount == -1);
	Check("running: the unlock frame cleared", ScenarioClass::InputUnlockFrame == 0);

	// Again: no speed saved (left alone), no tooltip manager, the mouse
	// not captured (only hidden).
	session.InGameFrameActive = true;
	GameOptionsClass::Instance.GameSpeed = 3;
	ToolTipManager::GameInstance = nullptr;
	tips.IsActive = true;
	mouse.Calls.clear();
	ScenarioClass::InputUnlockFrame = 9;
	session.Pause();
	Check("no saved speed: the speed alone", GameOptionsClass::Instance.GameSpeed == 3
		&& SessionClass::SavedGameSpeed == -1);
	Check("no manager: the tips not reached", tips.IsActive);
	Check("not captured: hidden only", mouse.Calls == "H" && mouse.RefCount == -2);
	Check("again: the unlock frame cleared", ScenarioClass::InputUnlockFrame == 0 && !session.InGameFrameActive);

	// The empty routine does nothing (and returns).
	Game::PauseStub();

	ToolTipManager::GameInstance = nullptr;
	GameOptionsClass::Instance.GameSpeed = savedSpeed;
	SessionClass::SavedGameSpeed = -1;
	SessionClass::PausedLevels = nullptr;
	WWMouseClass::Instance = savedMouse;
}

} // namespace

int main()
{
	TestPause();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
