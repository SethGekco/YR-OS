#pragma once

#include "platform/systemcall.h"
#include "runtime/structures.h"

#include <cstdint>

// The game's modal message box (YRpp WWMessageBox), wave 18a. The object
// only carries a caption pointer the box does not read: the callers pass
// the wide string L" " at 0x82083C (YRpp calls it WWMessageBox::Instance).
class WWMessageBox
{
public:
	explicit WWMessageBox(WideChar const * caption = nullptr) : Caption(caption) {}

	// Shows `message` with up to three buttons and waits for one; answers
	// the button pressed (0 for `button1`, 1 for `button2`, 2 for
	// `button3`), 0 at once when no button is given, -1 when the dialog was
	// not made or the wait ended first. A text counts when it is given and
	// not empty. The dialog frame is drawn (Draw_Dialog_Frame(null, true)),
	// then the dialog opened from template 0x121 with a third button, 0x120
	// with a second, else 0xCE (UI::BeginDialog, DialogProc below), its
	// value (DWL_USER) pointing at the answer. Each text goes to its control
	// as the lParam of message 0x4B2: the message to 0x5B0, the buttons to
	// 0x5AE, 2 and 0x5AF. The dialog is brought to the front
	// (UI::FocusOnWindow). With a button the cursor is shown (ShowCursor
	// until the mouse's count is 0), and until an answer is set or
	// UI::Updated answers true, the dialog frame is refreshed
	// (Refresh_Dialog_Frame(false)) while the game is not active
	// (Game::IsActive). The dialog is ended (UI::EndDialog). Last, also when
	// no dialog was made, the cursor is hidden again (HideCursor) until the
	// mouse's count is back where it was. `unused` is not read. The mouse
	// (WWMouseClass::Instance) is called through unchecked (FIX
	// MessageBoxMouseNull: without one the cursor is left alone). A
	// __thiscall (ret 0x14).
	int Process(WideChar const * message, WideChar const * button1, WideChar const * button2,
		WideChar const * button3, bool unused);

	// (?) The box's dialog procedure (a __stdcall DLGPROC): StandardWndProc's
	// answer when it is not 0. On WM_COMMAND (0x111) with notification 0 the
	// answer the dialog's value (DWL_USER) points at is set: 0 for control
	// 0x5AE, 1 for 1 and 2 (IDOK, IDCANCEL), 2 for 0x5AF; WM_MOVING (0x216)
	// answers Game::OnWindowMoving's (the rectangle in lParam), else 0.
	// Without a value the answer is written through null (FIX
	// MessageBoxAnswerNull: nothing set). Named by behavior.
	static std::intptr_t OPENYR_CALLBACK DialogProc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

	// (?) DialogProc's WM_COMMAND out of line (0x5D3760; the dialog in ECX,
	// the id in EDX, then the control and the notification; no caller):
	// the answer the dialog's value (DWL_USER) points at set for a
	// notification of 0: 0 for the id 0x5AE, 1 for 1 or 2, 2 for 0x5AF.
	// The value is read first and written unchecked (FIX
	// MessageBoxAnswerNull). Named by behavior.
	static void On_Command(void * dialog, int id, void * control, unsigned notification);

	WideChar const * Caption; // +0x00  (?) not read by Process
};
