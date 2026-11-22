#include "ui/gameoptionsdialog.h"

#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "session/sessionclass.h"
#include "ui/loadoptionsclass.h"

namespace {

unsigned const TrackBarSetPos = 0x405;   // TBM_SETPOS
unsigned const TrackBarSetRange = 0x406; // TBM_SETRANGE

// A slider given the range 0 to `top` and the position `position`, both
// redrawn (wParam 1).
void Set_Slider(void * slider, int top, int position)
{
	Platform::Send_Message(slider, TrackBarSetRange, 1, static_cast<std::intptr_t>(top) << 16); // 0x7E14A4
	Platform::Send_Message(slider, TrackBarSetPos, 1, position);
}

} // namespace

// gamemd 0x4F1720 GameOptionsDialog::Set_Controls(HWND) (?)
void GameOptionsDialog::Set_Controls(void * dialog)
{
	SessionClass const & session = SessionClass::Instance; // 0xA8B238
	int const mode = session.GameMode;
	if (mode == 0 || mode == 5) {
		bool loadable = false;
		{
			LoadOptionsClass options;           // 0x558740, on the stack
			loadable = options.HasLoadableFile(); // 0x559C20
		} // 0x558790
		if (void * const control = Platform::Get_Dialog_Item(dialog, 0x51E)) { // 0x7E14A8
			Platform::Enable_Window(control, loadable ? 1 : 0); // 0x7E14A0
		}
		if (void * const control = Platform::Get_Dialog_Item(dialog, 0x520)) {
			Platform::Enable_Window(control, loadable ? 1 : 0);
		}
		return;
	}
	if (mode != 4 || session.MultiplayerObserver != 0) { // +0x300, 0xA8B538
		return;
	}
	if (void * const slider = Platform::Get_Dialog_Item(dialog, 0x3EF)) {
		Set_Slider(slider, 3, 3 - Game::Network::LatencyFudge); // 0xA8DB9C
	}
	if (void * const slider = Platform::Get_Dialog_Item(dialog, 0x529)) {
		Set_Slider(slider, 6, 6 - GameOptionsClass::Instance.GameSpeed); // 0xA8EB60
	}
}
