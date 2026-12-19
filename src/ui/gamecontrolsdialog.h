#pragma once

#include "platform/systemcall.h"
#include <cstdint>

// (?) The in-game "Game Controls" options dialog (its log line, "GameControls:
// GameSpeed ...", names it): an object holding the dialog's window, which
// the dialog run (Run, 0x4E1D00, wave 22b) opens and closes. Named by
// behavior; not in YRpp. Wave 18, lower range; its procedure wave 23a
// (dialog pass).
class GameControlsDialog
{
public:
	// (?) Runs the dialog (a __thiscall): the answer starts at -1; Window
	// becomes the dialog BeginDialog makes of resource 0xBBB while a game
	// runs (Game::IsActive), 0xF5 otherwise, with Procedure (0x4E1FE0;
	// passed as the lower range's forwarder, Seam::GameControls_Procedure,
	// which the foundation closes onto it) and the value 0. Without a
	// dialog nothing
	// more. Otherwise the dialog's value (SetWindowLongA index 8) points at
	// the answer and the dialog is focused (UI::FocusOnWindow); while the
	// answer is -1 the dialogs' wait round runs (UI::Updated; when it says
	// the game is over the answer is 2) and, outside a game, the dialog
	// frame is redrawn when dirty (Refresh_Dialog_Frame(false)). An answer
	// of 1 (OK) applies the controls (Apply) and saves the options
	// (GameOptionsClass::Save_Settings). The dialog is ended (UI::
	// EndDialog); Window keeps its old value. The options' speed, scroll
	// rate and detail go to the compiled-out debug print before and after.
	// Named by behavior.
	void Run();

	// (?) The dialog's controls read back into the options (Run calls it
	// when the dialog closed with OK). Each control is asked only when
	// GetDlgItem finds it:
	// - the speed slider (0x529, TBM_GETPOS 0x400): the game speed becomes
	//   6 less its position. When it changed during a network game in
	//   progress (Game::IsActive, GameMode neither 0 nor 5) an event of
	//   kind 0xD with the new speed for the player's house goes on
	//   EventClass::OutList (nothing when it holds 128) and the speed is
	//   left for the event to change; otherwise it is set at once;
	// - the scroll rate slider (0x52A): 6 less its position;
	// - the detail slider (0x52B): its position, and when that changed the
	//   map's lighting is made again (DisplayClass::ResetAllLighting);
	// - the check boxes (BM_GETCHECK 0xF0, checked when it answers 1):
	//   0x601 the unit action lines (also copied into
	//   TechnoClass::Flag_843108 through Set_843108), 0x604 ShowHidden,
	//   0x602 the tooltips (ToolTipManager::SetState on the game's tooltip
	//   manager when there is one and a game is running);
	// - outside a game the difficulty slider (0x50F): its position becomes
	//   the campaign difficulty.
	// Named by behavior.
	void Apply();

	// (?) The dialog's procedure (a __stdcall DLGPROC). UI::StandardWndProc
	// first, its answer when nonzero. Otherwise:
	// - WM_COMMAND (0x111): the answer the dialog's value (index 8) points
	//   at is set to 1 by 0x686 (OK); while a game runs (Game::IsActive)
	//   the clicked (notification 0) buttons 0x52C and 0x52D also set it,
	//   after Game::SpecialDialog became 4 (the keyboard dialog) or 6 (the
	//   sound controls);
	// - WM_HSCROLL (0x114) with the low word TB_THUMBTRACK (5): the label
	//   beside the slider being dragged (0x529 speed: 0x671 with TXT_SLOWEST
	//   .. TXT_FASTEST; 0x52A scroll rate: 0x672, the same seven; 0x52B
	//   detail: 0x673 with TXT_LOW, TXT_MEDIUM, TXT_HIGH; outside a game
	//   0x50F difficulty: 0x670 with TXT_EASY, TXT_NORMAL, TXT_HARD), the
	//   text of the thumb's position (the high word) sent to it (0x4B2) when
	//   it is there;
	// - 0x497 (the dialog prepared): the speed slider hidden with 0x714 and
	//   0x671 in a campaign (GameMode 0) without -SPEEDCONTROL, else (when
	//   found) sent 0x4AC, the range 0..6 (TBM_SETRANGE) and the position 6
	//   less the game speed (TBM_SETPOS); for an observer (SessionClass::
	//   MultiplayerObserver) those three hidden, twice (quirk kept). The
	//   scroll rate slider the same (6 less ScrollRate), the detail slider
	//   the range 0..2 and DetailLevel; the check boxes 0x601, 0x604 and
	//   0x602 checked (BM_SETCHECK) from UnitActionLines, ShowHidden and
	//   Tooltips. In a game the sound button 0x52D is enabled only with a
	//   sound device (Audio::HasDevice); outside one the difficulty slider
	//   gets the range 0..2 and Difficulty.
	// 0 in every case.
	static std::intptr_t OPENYR_CALLBACK Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

	// (?) The procedure's WM_COMMAND part as a function of its own (a
	// __fastcall: `dialog` in ECX, `id` in EDX, then the control and the
	// notification): the dialog's value (DWL_USER) read first; the
	// keyboard button 0x52C (notification 0, in a game) sets
	// Game::SpecialDialog 4 and the answer 1, the sound button 0x52D the
	// same with 6, the back button 0x686 the answer 1. The control is not
	// read. Named by behavior; nothing in the executable calls it.
	static void On_Command(void * dialog, int id, void * control, unsigned code);

	void * Window = nullptr; // +0x00 HWND
};
