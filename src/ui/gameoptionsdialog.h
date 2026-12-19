#pragma once

#include "platform/systemcall.h"
#include <cstdint>

// (?) The in-game options dialog's helpers (GOptions.CPP; wave 22b, lower
// range; its run wave 23a, dialog pass; its procedure wave 25b). Names by
// behavior.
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

// (?) The dialog's procedure (0x4F11B0, a __stdcall DLGPROC; Run hands
// it to BeginDialog). UI::StandardWndProc first, its answer when nonzero;
// every other way answers 0. 0x497 (the dialog prepared): Set_Controls.
// WM_HSCROLL (0x114) with TB_THUMBTRACK (low word 5) from the speed slider
// 0x529 or the connection slider 0x3EF: the label of the thumb position
// (the high word; TXT_SLOWEST to TXT_FASTEST, TXT_WORST_CONNECTION to
// TXT_BEST_CONNECTION) shown in 0x671 or 0x672 (message 0x4B2), when that
// control is found. WM_COMMAND (0x111): the dialog's value (index 8) is
// the answer; two function-local timers on the system clock are made the
// first time (the speed one with no time left, the latency one by the
// timer constructor with 0); then only with a high word of 0: 0x3EC
// answers 0x3EC; 0x51E (load) hides the dialog and runs LoadOptionsClass's
// load dialog, answering 0x51E when a game was loaded, else shows and
// paints the dialog again (ShowWindow 5, UpdateWindow); 0x51F (save) in a
// network game queues a SaveGame event of the player and answers 0x51F,
// in a campaign or skirmish hides the dialog, runs the save dialog with
// the scenario's name (UINameLoaded in a campaign, Name in a skirmish) as
// the description, brings the controls up to date and shows the dialog
// again; 0x520 (delete) the same with the delete dialog; 0x521 sets
// Game::SpecialDialog 5 and answers 1; 0x522 sets it 2 in an internet
// tournament game (WOL::Tournament nonzero), 3 otherwise, and answers 2;
// 0x675 and 0x686 answer 1, first in an internet game for a player who is
// no observer queueing a LatencyFudge event of 3 less the connection
// slider's position when that differs from Game::Network::LatencyFudge,
// and a GameSpeed event of 6 less the speed slider's when that differs
// from GameOptionsClass::GameSpeed, each only when its timer has run out
// (the timer then restarted with 900 ticks). A dialog without a value is
// written through null (a fault); FIX OptionsDialogNoValue in the body
// stores nothing. A thumb position past the labels reads past the table;
// FIX OptionsSliderLabelBound shows nothing for it.
std::intptr_t OPENYR_CALLBACK Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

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
