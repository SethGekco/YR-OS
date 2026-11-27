#pragma once

// The internet game's setup dialogs (wave 23b, upper range, fork W2): the
// game creation dialog's procedure, the guest's game setup dialog's
// procedure (dialog 0xC9) and their helpers: the chat line sent to the
// selected users, the player and latency tooltips, and the two online
// calls the lobby code makes (the accept request, the rows check).

#include "core/basicstructures.h"

#include <cstdint>

class WideWstring;

namespace WOL {

// Platform shim, not a conversion (MERGE: platform/ is the place; the
// WOL code may not add files there): USER32's IsDlgButtonChecked
// (0x7E1410) and CheckDlgButton (0x7E1414), which are the button's
// BM_GETCHECK (0xF0) and BM_SETCHECK (0xF1, wParam the state) sent
// through SendDlgItemMessage; here they are exactly that, through
// Platform::Send_Dialog_Item_Message.
unsigned Is_Dlg_Button_Checked(void * dialog, int id);
int Check_Dlg_Button(void * dialog, int id, unsigned check);

// (?) The game creation dialog's procedure (0x78DB70, a __stdcall
// DLGPROC; WOL::Create_Game runs dialog 0xC3 with it and a
// CreateGameDialogControl). WM_INITDIALOG keeps the control (the init
// data's +4) as DWL_USER; UI::StandardWndProc first, its answer when not
// 0. WM_PAINT the owner-draw paint and pending fade-out, the window
// validated (0); WM_ERASEBKGND and WM_DRAWITEM (OwnerDraw::DrawItem) 1.
// WM_COMMAND: OK (1) GameMaxPlayers 7, the password field's (0x72C) text
// into the control's Text, the control ended with 1; Cancel (2) ended with
// 2; the tournament box 0x629 checked unchecks the squad box 0x66C (+0x10
// set, +0x11 cleared), unchecked clears +0x10; the squad box 0x66C checked
// unchecks 0x629 (+0x11 set, +0x10 cleared), unchecked clears +0x11; the
// boxes 0x6DF and 0x6E0 are a pair (one checked unchecks the other, one
// unchecked checks itself); 0x71E and 0x71F keep their state in +0x12
// (LimitResolution) and +0x13 (Observe); the password field (0x72C, with
// its handle) enables OK only while its text holds none of " ,;". 0x497
// sets the dialog up (the field emptied and limited to 8, focused; the
// boxes from the control; 0x66C disabled unless a clan quick match or a
// squad (PlayerSquadID >= 1); 0x71E disabled and unchecked on a screen
// 1,024 or more wide). 0x4DA clicks OK (BM_CLICK posted). Everything else
// 0. Named by behavior.
std::intptr_t Create_Game_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The guest's game setup dialog's procedure (0x791B10, a __stdcall
// DLGPROC outside the ledger, read from the disassembly; the chat sink's
// OnChannelJoin opens dialog 0xC9 with it). UI::StandardWndProc first.
// WM_DESTROY the progress window cleared and the map preview deleted;
// WM_PAINT the owner-draw paint, the pending fade-out, the preview's start
// points and the progress window; WM_DRAWITEM 1; WM_NCHITTEST the tooltip
// control 0x695 given the text of the control under the mouse
// (OwnerDraw::GetDialogTooltip, else GetTooltipString). WM_COMMAND: 0x3ED
// the chat box's line sent as an action (Send_Chat_Action), "TXT_NOT_IN_
// CHAN" outside a channel, "TXT_ENTER_MESSAGE" for an empty line; Cancel
// (2) leaves the channel (unless the game is starting) and closes the
// dialog when that fails; the chat box (0x540) entered: the page, reply
// and online commands, else the line sent (Send_Chat_Message); the accept
// button (0x59F) "A1" sent publicly; 0x5C2 the find page dialog (0xCF) run
// modally; a player row's combo changed: the row's choices sent privately
// to the host ("R%d,%d,%d,%d,%X,%x,%x"). 0x497 the dialog set up; 0x4E9 a
// tooltip's text (a row's player, his ladder text, a side, a colour, the
// latency icons 0x754..0x75B); 0x4ED hidden. Everything else 0 (quirk
// kept: WM_ERASEBKGND too). Named by behavior.
std::intptr_t Guest_Setup_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The find page dialog's procedure (0x78D120, a __stdcall DLGPROC
// outside the ledger, 2.6 KB, not converted): pending (no marker, as for
// the earlier dialog procedures known only by address). The setup
// dialogs' button 0x5C2 runs dialog 0xCF with it. Named by behavior.
std::intptr_t Find_Page_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The find page's idle work in a lobby (0x77D820, outside the ledger):
// UI::Updated, then the lobby dialog (NetShare::Lobby_Dialog), when there
// is one, invalidated (erased); false (the dialog stays). Named by
// behavior.
bool Find_Page_Service();

// (?) The selected users of the top dialog's user list (0x53E): the line
// `text` (ECX) sent to each of them as a private Unicode message (IChat
// slot +0xEC, the users chained in new blocks, deleted after): true; with
// none selected sent to the channel (RequestPublicUnicodeMessage, +0xE8):
// false. The list's selection is read into SelectedUsers (LB_GETSELITEMS,
// at most 0x20). Quirk kept: a selected index outside Users repeats the
// record before it (zero for the first). Named by behavior.
bool Send_Chat_Message(WideWstring & text);

// (?) The same with the actions (RequestPrivateUnicodeAction +0xF4,
// RequestPublicUnicodeAction +0xF0) and SelectedActionUsers. Named by
// behavior.
bool Send_Chat_Action(WideWstring & text);

// (?) The selections those two read (0xB766C0, 0xB7381C: the indexes the
// user list answered). Named by behavior.
extern int SelectedUsers[0x20];       // 0xB766C0
extern int SelectedActionUsers[0x20]; // 0xB7381C

// (?) A player's ladder tooltip (0x78F200, a __fastcall: `name` in ECX):
// his ladder record (ActiveLadders, the name narrowed and lower-cased),
// the user record of that name (Users; quirk kept: the last user when
// none matches), and when the user has a squad his clan's record
// (TournamentLadders, the squad's abbreviation lower-cased) formatted into
// PlayerTooltipText with TXT_PLAYER_TOOLTIP_R_C_CR, _R_C_CUNR, _R_NOC,
// _UNR_C_CR, _UNR_C_CUNR or _UNR_NOC (TXT_RANK or TXT_UNRANKED, the rungs,
// the squad's name). Named by behavior.
WideChar const * Player_Tooltip(WideChar const * name);
extern WideChar PlayerTooltipText[0x80]; // 0xB76238

// (?) A row's latency tooltip (0x78F5C0, a __fastcall: `name` in ECX):
// the ping of the row holding `name` (RowPings) formatted into
// LatencyTooltipText: TXT_LATENCY_ICON_TOOLTIP_NOPING with TXT_UNKNOWN and
// TXT_UNKNOWN_PING below 0, else TXT_LATENCY_ICON_TOOLTIP_PING with
// TXT_GOOD (below 300), TXT_FAIR (below 500) or TXT_POOR and the ping.
// Named by behavior.
WideChar const * Latency_Tooltip(WideChar const * name);
extern WideChar LatencyTooltipText[0x108]; // 0xB75F6C

// (?) The host asked for the guests' acceptance (0x7A2730): with a chat
// object its RequestPublicGameOptions with "G". NetShare::Ask_For_Accept
// calls it online. Named by behavior.
void Request_Accept();

// (?) NetShare::RowsInUse on the internet lobby's dialog (0xC2,
// UI::FindDialog; 0x7A2800: `start` in ECX, `ignoreComputers` in EDX,
// `ignoreObservers` on the stack). NetShare::Accept_Map_Choice calls it
// online. Named by behavior.
bool Rows_In_Use(int start, bool ignoreComputers, bool ignoreObservers);

} // namespace WOL
