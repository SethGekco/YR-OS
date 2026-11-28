#pragma once

#include <cstdint>

// (?) The in-game options' "leave the game" dialog (the dialog resource
// 0xB6, GOptions.CPP; wave 22b, lower range): one button leaves
// ("GUI:Leave", control 0x6C9), a second restarts the mission
// ("GUI:Restart", in a campaign) or lets the player watch on ("GUI:Observe",
// in a network game with another human still in), control 0x712; IDOK and
// 0x686 go back to the game. Game::ShowSpecialDialog (0x48C8B0, not
// converted) runs it and acts on its answer. Names by behavior.
namespace AbortDialog {

// (?) What the leave button answers (0xA8EE7C, no initializer): 2, or 3
// when the second button is the observe one. Set by the procedure's 0x497.
extern int LeaveAnswer;

// (?) What the second button answers (0xA8EE80, no initializer): 5
// restart, 4 observe, 0 when hidden or without a text.
extern int OtherAnswer;

// (?) Runs the dialog (a __fastcall without arguments): BeginDialog of
// resource 0xB6 with Procedure; without a dialog 0. Otherwise the dialog's
// value (SetWindowLongA index 8) points at the answer, which starts at 0;
// the dialog is shown and focused (FocusOnWindow); while the answer is 0
// the dialogs' wait round runs (UI::Updated), and when that says the game
// is over the answer is 1. The dialog is ended (EndDialog). The answer:
// 1 back to the game, else LeaveAnswer or OtherAnswer.
int Run();

// (?) The dialog's procedure (0x4F18B0, a __stdcall DLGPROC the ledger
// does not list: converted without a marker). UI::StandardWndProc first,
// its answer when nonzero. 0x497 (the dialog prepared): the leave button
// gets "GUI:Leave", LeaveAnswer 2, OtherAnswer 0; then by
// SessionClass::GameMode: a campaign (0): the second button gets
// "GUI:Restart" and OtherAnswer 5; a skirmish (5): the second button is
// hidden (ShowWindow 0); a network game (3 or 4): with two or more human
// houses not defeated and the player's not defeated, LeaveAnswer 3, the
// second button "GUI:Observe" and OtherAnswer 4, else it is hidden; other
// modes leave it as it is. Both buttons' tooltip variants are set to
// their answers (OwnerDraw::SetTooltipVariant). WM_COMMAND (0x111) with a
// high word of 0: 0x6C9 stores LeaveAnswer through the dialog's value,
// 0x712 OtherAnswer, IDOK (1) and 0x686 1. A dialog without a value is
// written through null (a fault); FIX AbortDialogNoValue in the body
// stores nothing.
// Always 0 after the standard handling.
std::intptr_t Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

} // namespace AbortDialog
