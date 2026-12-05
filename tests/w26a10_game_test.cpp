// VERIFIES 0x561400 (Game::Mode_List_Dialog_Proc)
//
// Wave 26 (w26a10): the video-mode list dialog's commands on the wave 23d
// dialog stage (tests/w23d_stage.h): cancel, the list's selection, and OK
// with the selection as it started (the stretch box read). The start
// message (it asks DirectDraw for the display modes) and OK after a new
// selection (it centres the window) are not run here. The frame capture
// (0x55CC20) needs the primary surface and the game window's client area
// and is not run either.
#include "w23d_stage.h"

#include "game/gameoptionsclass.h"
#include "game/videomode.h"

#include <cstdio>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	W23dStage::Install();
	int answer = -7;
	W23dStage::Values[0] = reinterpret_cast<std::intptr_t>(&answer);
	void * const dialog = &W23dStage::Windows[0];
	W23dStage::Answer = [](void *, unsigned message, std::uintptr_t, std::intptr_t) -> std::intptr_t {
		if (message == 0x188) { // LB_GETCURSEL
			return 3;
		}
		if (message == 0xF0) { // BM_GETCHECK
			return 1;
		}
		return 0;
	};

	// Cancel: the list freed, the answer 2.
	Game::ModeListModes = static_cast<int *>(::operator new(16));
	Check("cancel: handled", Game::Mode_List_Dialog_Proc(dialog, 0x111, 0x686, 0) == 0);
	Check("cancel: the answer 2, the list freed", answer == 2 && Game::ModeListModes == nullptr);

	// The list: the selection taken from it.
	answer = -7;
	Game::ModeListSelection = -1;
	Game::Mode_List_Dialog_Proc(dialog, 0x111, 0x5D9, 0);
	Check("list: the selection", Game::ModeListSelection == 3 && answer == -7);

	// OK (1 and 0x6CB) with the selection as it started: the mode kept, the
	// stretch box read, the list freed, the answer 1.
	Game::ModeListStartSelection = 3;
	Game::ChosenModeWidth = 800;
	Game::ChosenModeHeight = 600;
	unsigned const oks[2] = {1, 0x6CB};
	for (unsigned const id : oks) {
		answer = -7;
		GameOptionsClass::Instance.StretchMovies = false;
		Game::ModeListModes = static_cast<int *>(::operator new(16));
		Game::Mode_List_Dialog_Proc(dialog, 0x111, id, 0);
		Check("OK: the answer 1, the list freed", answer == 1 && Game::ModeListModes == nullptr);
		Check("OK: the stretch box read", GameOptionsClass::Instance.StretchMovies);
		Check("OK: the mode kept", Game::ChosenModeWidth == 800 && Game::ChosenModeHeight == 600);
	}

	// Another command: nothing.
	answer = -7;
	Game::Mode_List_Dialog_Proc(dialog, 0x111, 0x5DA, 0);
	Check("others: nothing", answer == -7);
	W23dStage::Remove();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w26a10_game: all passed\n");
	return 0;
}
