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

// (?) Every mark set, then the first `count` cleared (a __fastcall, the
// count in ECX; rep stos, unbounded: a count past 8 clears the bytes after
// the marks; FIX CoopAcceptsResetBound in the body stops at 8). Nothing
// calls it: CampaignScoreClass::Show has it in line with 8.
void Reset_Accepts(int count);

// (?) The marks of the rows whose node is a player's
// (NetShare::IsPlayerNode of SessionClass PlayerRowNodes) cleared.
void Clear_Player_Accepts();

// (?) Whether all eight rows have accepted.
bool All_Accepted();

// (?) Row `row`'s mark set to `accepted` (a __fastcall, the row in ECX,
// the mark in DL) or read: unchecked, as in the executable (FIX
// CoopAcceptRowBound in each body: nothing for a row outside 0..7, false
// read). Nothing calls them.
void Set_Accepted(int row, bool accepted);
bool Is_Accepted(int row);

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

// (?) The accept button (control 0x6D1) and control 0x5C0: while the lobby
// (NodeNameType::Array) holds fewer players than the score table
// (SessionClass ScoreCount) the button is disabled and 0x5C0 enabled;
// otherwise the button is enabled unless this computer's row (OwnRow,
// unchecked) has Accepted. Nothing without the button.
void Enable_Accept(void * dialog);

// (?) The host's options sent to each player (command 0x32, "Sending
// Campaign Options", CampaignOptionsPacket) when the session's handle is
// the network name (NetShare::IsHandleNetworkName): the campaign
// difficulty, each row's start point, country and colour (-1 each for an
// empty, open or closed row) and the computer players' settings
// (Config.AISlots); then the packet goes to the node of each of rows 1 to
// 7 that holds a player (IPXManagerClass::Send_Named_Message with an
// acknowledgement, then Service). The packet's other bytes are zeros here
// (the original's stack).
void Send_Options();

// (?) This player's own choices sent to the host (command 0x33,
// PlayerOptionsPacket): the sender's handle (SessionClass Handle, strcpy
// unbounded), the start point, country and colour of the lobby's first
// node (NodeNameType::Array, read unchecked); the packet goes, with an
// acknowledgement, to the node of player row 0 when there is one
// (IPXManagerClass::Send_Named_Message, then Service). The packet's other
// bytes are the executable's stack (zeros here). Named by behavior; the
// lobby code calls it only through the in-line copies elsewhere (nothing
// calls 0x46D810).
void Send_Player_Options();

// (?) Control `id` of `dialog` told the text of `value` ("%d", swprintf
// into 64 characters; message 0x4B2 with the text as lParam). A
// __fastcall (the dialog in ECX, the id in EDX). The executable has two
// copies (0x46DA20 and 0x470C40, the second among CampaignEndScoreClass's
// code); nothing calls either.
void Set_Item_Number(void * dialog, int id, int value);

// (?) The network serviced while a message box of the score screens is
// up: in a LAN game (SessionClass GameMode 3) NetShare::
// Lobby_Packets_Service, in an Internet game (4) WOL::Pump (their
// answers), else Game::CallBack and false. Nothing calls it (no pointer
// to it in the executable). Named by behavior.
bool Service_Network();

// (?) The host's options taken from the global channel's received packet
// (SessionClass GlobalReceivePacket) when it is command 0x32 ("Decoding
// Campaign Options"): the campaign difficulty (posted to control 0x732
// of the dialog pushed with 0xBC6, message 0x405, wParam 1), each player
// row's start point, country and colour (rows that hold no node or the
// open or closed placeholder are passed over) and the computer players'
// settings. True when any of them changed; false for another command.
bool Decode_Options();

// (?) A player's own choices (command 0x33, PlayerOptionsPacket) applied
// to the player row whose node's name is the sender's (false when none
// is): the country when the game mode takes it (slot 7), else kept when
// the mode takes the node's own, else the mode's fallback (slot 10); none
// without a game mode. The colour unless another row holds it
// (GDlgSupp::ColorTaken): then random (-2) when it is not the node's own.
// The start point likewise (GDlgSupp::StartTaken). True when the country
// or colour differed, or the colour differed from the start point asked
// for (the original compares GetColor there; quirk kept), or a taken
// colour became random; a taken start point turned random does not count.
bool Decode_Player_Options();

// (?) The score table (SessionClass Scores, ScoreCount, ScoreSurvivor)
// made afresh: a line for each house that exists, whose country is not
// MultiplayPassive and that a human controls (HouseClass::
// IsControlledByHuman), in house order. Each line: the house's name and
// colour scheme, Survived 1 for a house not defeated (that line also
// becomes ScoreSurvivor), Lost, Kills, Built and Score as
// CampaignScoreType tells. Modelling: the executable writes a ninth line
// past the table (over ScoreCount and the words after it); no game has
// more than eight players, so no more than eight human houses, and the
// ninth and later are left out here only to keep the table in bounds.
void Fill_Score_Table();

} // namespace CoopCampaignDialog
