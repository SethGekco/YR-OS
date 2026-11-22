#pragma once

#include <cstdint>

// (?) The in-game options dialog's helpers (GOptions.CPP; wave 22b, lower
// range; its run wave 23a, dialog pass). Its procedure (0x4F11B0) is not
// converted; it calls Set_Controls twice. Names by behavior.
namespace GameOptionsDialog {

// (?) The in-game options dialog run (a __fastcall without arguments; the
// first of Game::ShowSpecialDialog's dialogs): BeginDialog of resource 0xB5
// in a campaign or skirmish (GameMode 0 or 5), 0xFF in an Internet game
// (mode 4) for a player who is no observer, 0xBBA otherwise, with
// Procedure and the value 0. With a dialog the answer (0 to start) is its
// value (SetWindowLongA index 8), the dialog is focused (UI::FocusOnWindow)
// and the dialogs' wait round (UI::Updated) runs while the answer is 0; a
// game over answers 1. The dialog is ended (UI::EndDialog). An answer of
// 0x3EC restates the mission (RestateDialog::Run on ScenarioClass::
// Instance); last the sidebar is redrawn (MapClass::RedrawSidebar(2)).
// Named by behavior.
void Run();

// (?) The dialog's procedure (0x4F11B0, a __stdcall DLGPROC the ledger
// does not list, about 1,390 bytes): not converted, a pending call without
// a marker. Run hands its address to BeginDialog.
std::intptr_t Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The options dialog's controls brought up to date (a __fastcall,
// `dialog` in ECX). In a campaign or a skirmish (SessionClass::GameMode 0
// or 5) the controls 0x51E and 0x520 (each when GetDlgItem finds it) are
// enabled when a saved game can be loaded and disabled otherwise: a local
// LoadOptionsClass built (0x558740), asked (HasLoadableFile, 0x559C20) and
// destroyed (0x558790). In mode 4 while the player is no observer
// (SessionClass::MultiplayerObserver 0): the slider 0x3EF, when found, gets
// the range 0 to 3 (TBM_SETRANGE 0x406, redrawn) and the position 3 less
// Game::Network::LatencyFudge (TBM_SETPOS 0x405, redrawn); then the slider
// 0x529, when found, the range 0 to 6 and the position 6 less
// GameOptionsClass::GameSpeed. Any other mode: nothing.
void Set_Controls(void * dialog);

} // namespace GameOptionsDialog
