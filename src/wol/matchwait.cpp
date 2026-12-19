// The tour match's wait dialog (wol/matchwait.h), wave 24w.

#include "platform/systemcall.h"
#include "wol/matchwait.h"

#include "ipx/modemlobby.h"
#include "mapseed/mapseedclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "scenario/previewclass.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/dialogshims.h"
#include "ui/ownerdraw.h"
#include "ui/progressscreenclass.h"
#include "ui/ui.h"

// gamemd 0x7A2600 WOL::Match_Wait_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK WOL::Match_Wait_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (std::intptr_t const answer = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return answer;
	}
	switch (message) {
	case 0x2: // WM_DESTROY
		if (PreviewClass * const preview = ModemLobby::Preview) { // 0xAC1154
			delete preview; // ~PreviewClass 0x6406F0, operator delete 0x7C8B3D
			ModemLobby::Preview = nullptr;
		}
		return 0;

	case 0xF: { // WM_PAINT
		OwnerDraw::Paint(dialog);             // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog); // 0x607FD0
		PreviewClass * preview = ModemLobby::Preview;
		if (preview == nullptr && SessionClass::Instance.Config.ScenarioIndex == -1) { // 0xA8B254
			preview = MapSeedClass::Instance.Preview; // 0xABE154
		}
		if (preview != nullptr) {
			preview->DrawStartPoints(dialog); // 0x640710
		}
		ProgressScreenClass & progress = ProgressScreenClass::Instance; // 0xAC4F58
		if (progress.HasWindow()) { // 0x643E60
			progress.Draw(-1, -1);   // 0x643AE0
		}
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 1;
	}

	case 0x14: // WM_ERASEBKGND
		return 1;

	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;

	case 0x111: // WM_COMMAND
		if ((wParam & 0xFFFF) == 0x5C0) { // the cancel button (cmp bx)
			Platform::Set_Event(Events[EventAbort]); // 0xB73684; SetEvent 0x7E1234
			UI::CloseDialog(dialog, 0x5C0);          // 0x7757E0
		}
		return 0;

	default:
		return 0;
	}
}
