#pragma once

// The co-operative campaign's setup dialog (wave 18, lower range): the
// helpers its dialog procedure (0x46FC00, not converted) calls on the
// dialog window. The dialog has two player rows (0 and 1) on the
// multiplayer setup's player rows (SessionClass::PlayerRowNodes): a name
// combo each (control 0x411 and 0x412) and the side, colour and start
// position combos of GDlgSupp's columns A, B and C. The executable keeps
// this code with CampScor.cpp (the file name its string table lookups
// give) and its log lines say "Campaign Options". Every function takes the
// dialog in ECX (and a second argument in EDX), a __fastcall. All named by
// behavior; YRpp names none of them.
namespace CoopCampaignDialog {

// (?) Whether each player row has accepted the game (the bytes at
// 0x89E000): the procedure's helpers at 0x46D400..0x46D490, which are not
// in the ledger, set and clear them (all set, then the first n cleared;
// cleared for every player's row; one set or read). ShowAcceptPictures
// reads them.
extern bool Accepted[8]; // 0x89E000

// (?) The name combo of player row `row`: 0x411 for row 0, 0x412 for row
// 1, -1 for any other row.
int NameComboId(int row);

// (?) The colour shown for player row `row` (unchecked): a computer
// player's slot colour (SessionClass Config.AISlots.Colors), -2 for an
// open, closed or waiting row and for the open observer row, else the
// node's colour (NodeNameType::GetColor). A null row node is asked as a
// player's (the original reads through it).
int RowColor(int row);

// (?) The start position shown for player row `row` (unchecked): as
// RowColor with Config.AISlots.Starts and NodeNameType::GetStartPoint.
int RowStart(int row);

// (?) Fills the name combos of rows 0 and 1: each combo is hidden; one
// that was visible is emptied (CB_RESETCONTENT, through the dialog), given
// the row node's name as its only item (the combo's own message 0x4C2 with
// the node as the string; the item's data is the node) and selected, then
// shown again. Quirk kept: a visible combo whose row has no node stays
// hidden.
void FillNameCombos(void * dialog);

// (?) Selects each row's side in its side combo (GDlgSupp column A,
// GDlgSupp::SelectSide): the combo is hidden first and the row passed over
// when it was hidden already. The side is a computer player's slot
// country (Config.AISlots.Countries), the game mode's fallback for an open,
// closed or waiting row, -3 for the open observer row, else the node's
// country. The fallback is -2, or the game mode's slot 10 answer in a LAN
// or Internet game (GameMode 3 or 4) with a game mode. A side the game mode
// refuses (its slot 7 answers false) becomes the fallback, stored back
// into the slot (a computer player) or the node (a player). The combo is
// shown again afterwards.
void SelectSides(void * dialog);

// (?) Selects each row's colour in its colour combo (GDlgSupp column B,
// GDlgSupp::SelectColor, RowColor in line): this computer's row
// (SessionClass OwnRow) first, when it has one, then every other row in
// order.
void SelectColors(void * dialog);

// (?) Selects each row's start position in its start combo (GDlgSupp
// column C, GDlgSupp::SelectStart, RowStart in line), rows 0 to 7.
void SelectStarts(void * dialog);

// (?) The accept pictures beside the names (controls 0x6D2 and 0x6D3, rows
// 0 and 1, each only when the row holds a player and the control exists):
// the picture is "wolhost.pcx" for row 0 and "wolacpt.pcx" for row 1 (both
// looked up in the PCX cache first) while the row has Accepted, none
// otherwise (OwnerDraw::SetStaticPCX).
void ShowAcceptPictures(void * dialog);

// (?) Enables (or disables, by the low byte of `enable`) the name, side,
// colour and start controls of every row that holds a player and is not
// this computer's row (OwnRow). Rows past 1 have no name combo: the
// control asked for is -1, and the answer (no window) is passed to
// EnableWindow all the same, as every control here is unchecked.
void EnableOtherRows(void * dialog, int enable);

// (?) The same for this computer's row (OwnRow) alone; then, when the
// session's handle is the network name (NetShare::IsHandleNetworkName),
// control 0x732 too, which is then repainted (InvalidateRect, no erase).
void EnableOwnRow(void * dialog, int enable);

// (?) Shows (ShowWindow with `command`) the dialog's controls, each only
// when it exists: 0x732 (repainted, as EnableOwnRow), 0x72F, 0x798 to
// 0x79B, 0x77E, the accept pictures, the name combos, the side pictures
// of rows 0 and 1 (0x6DA, 0x6DB), their side, colour and start combos
// (0x6A1, 0x510, 0x6A2, 0x522, 0x6A3, 0x6A4), 0x6D1 and 0x5A8; control
// 0x71C the other way (SW_SHOW 1 for SW_HIDE 0, else SW_HIDE); 0x468 last.
void ShowControls(void * dialog, int command);

} // namespace CoopCampaignDialog
