// The owner-drawn list view's window procedure (wave 25b; ui/ownerdraw.h).

#include "platform/systemcall.h"
#include "ui/ownerdraw.h"
#include "convert/convertclass.h"
#include "platform/gdi.h"
#include "ui/dialogshims.h"
#include "ui/ui.h"

// gamemd 0x612A60 OwnerDraw::SysListViewHandler(HWND, UINT, WPARAM, LPARAM)
std::intptr_t OPENYR_CALLBACK OwnerDraw::SysListViewHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	// The old procedure (DialogProcs, inline: 0xAC1B48, hash 0xAC1B60).
	std::uintptr_t const * const found = DialogProcs.Find(window);
	std::uintptr_t const procedure = found != nullptr ? *found : 0;
	// The display and client rectangles are asked and the element looked
	// up (inline, hash 0xAC1B18); none of them is read.
	LTRBStruct display;
	LTRBStruct client;
	UI::GetDisplayRect(window, &display); // 0x775690
	Platform::Get_Client_Rect(window, &client); // 0x7E14C4
	(void)Dialogs.Find(window);
	if (message != 0x133) {
		return Platform::Call_Window_Proc(procedure, window, message, wParam, lParam); // 0x7E1488
	}
	// WM_CTLCOLORSTATIC: the text in PrimaryTextColor on no background,
	// the hollow brush.
	void * const dc = reinterpret_cast<void *>(wParam);
	Platform::Set_Text_Color(dc, PrimaryTextColor); // 0x7E106C; 0xAC18A4
	Platform::Set_Bk_Mode(dc, 1); // 0x7E1074; TRANSPARENT
	return reinterpret_cast<std::intptr_t>(Platform::Get_Stock_Object(5)); // 0x7E1094; NULL_BRUSH
}
