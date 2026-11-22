#pragma once

// (?) The skirmish set-up dialog (the executable's source file
// Skirmish.cpp; its functions at 0x6ACB20-0x6AE3E0). Only what wave 22u
// (upper range) converted is here. Named by behavior.
namespace SkirmishDialog {

// (?) A computer row's player combo `id` (a __fastcall: `dialog` in ECX,
// `id` in EDX) took a new choice. The combos 0x50B, 0x50E, 0x516, 0x51A,
// 0x51B, 0x51C and 0x51D are rows 1 to 7; any other id counts as row 0.
// With a dialog and a game mode (SessionClass's MPGameMode) the row's team
// combo (column D; for row 0 those of rows 1 to 7) selects team 3 when the
// mode allows allies (AlliesAllowed), else none (-2) (GDlgSupp::
// SelectTeam). The combo's selected item data 0, 1 or 2 (a computer
// player) enables the row's colour, side, start and team controls (columns
// B, A, C, D); any other disables them, after their colour, side and start
// went back to random (-2: GDlgSupp::SelectColor, SelectSide,
// SelectStart). Named by behavior.
void Computer_Choice_Changed(void * dialog, int id);

// (?) The team controls follow the game mode (a __fastcall: `dialog` in
// ECX; null means the dialog pushed with 0x102, UI::FindDialog). Without
// control 0x76D (row 0's team combo) nothing happens. It is enabled when
// the session's MPGameMode allows allies (AlliesAllowed, +0x3C; not
// without a mode); then the team combos of rows 1 to 7 are enabled when
// allies are allowed and the row's player combo (0x50B ... 0x51D) has a
// choice whose item data is not -1 (open, closed or a computer). Named by
// behavior.
void Update_Team_Controls(void * dialog);

// (?) Whether any computer row from `row` (a __fastcall: `row` in ECX) to
// 7 has a computer player (item data 0, 1 or 2 in its player combo) in
// the dialog at Window. Nothing is asked for a row of 8 or more. Row 0
// asks control -1 first (quirk kept: no such control in the executable,
// whose answer, 0, counts as a computer). Named by behavior.
bool Any_Computer_From(int row);

// (?) The skirmish dialog's window while it is open (0xB0B59C).
extern void * Window;

} // namespace SkirmishDialog
