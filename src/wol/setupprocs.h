#pragma once

// The internet game's setup dialogs (wave 23b, upper range, fork W2): the
// game creation dialog's procedure, the guest's game setup dialog's
// procedure (dialog 0xC9) and their helpers: the chat line sent to the
// selected users, the player and latency tooltips, and the two online
// calls the lobby code makes (the accept request, the rows check). Wave
// 25a: the host's game setup dialog's procedure (dialog 0xC2) and the find
// page's (dialog 0xCF).

#include "platform/systemcall.h"
#include "core/basicstructures.h"

#include <cstdint>

class WideWstring;

namespace WOL {

// Platform shim, not a conversion (MERGE: platform/ is the place; the
// WOL code may not add files there): USER32's IsDlgButtonChecked
// (0x7E1410) and CheckDlgButton (0x7E1414), which are the button's
// BM_GETCHECK (0xF0) and BM_SETCHECK (0xF1, wParam the state) sent
// through SendDlgItemMessage; here they are exactly that, through
// Platform::Send_Dialog_Item_Message. Wave 28b: on Windows that is
// SendDlgItemMessageA itself, so the buttons are the real dialog's; the
// two imports are not called by name (their bodies are in setupprocs.cpp,
// a conversion this wave does not change).
unsigned Is_Dlg_Button_Checked(void * dialog, int id);
int Check_Dlg_Button(void * dialog, int id, unsigned check);

// (?) The row (0 to 7) of a game setup dialog's latency icon 0x754 to
// 0x75B, -1 for any other control (0x78F6B0, a __fastcall on the id; no
// caller). Named by behavior.
int Latency_Icon_Row(int id);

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
std::intptr_t OPENYR_CALLBACK Create_Game_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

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
std::intptr_t OPENYR_CALLBACK Guest_Setup_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The host's game setup dialog's procedure (0x78F7F0, a __stdcall
// DLGPROC outside the ledger, read from the disassembly; the game list
// opens dialog 0xC2 with it for a game this player hosts).
// UI::StandardWndProc first. Before the game starts (GamePhase 0) a game
// option's check box (bases, short game, crates, ... ; WM_COMMAND) is read
// into the session's options first (bases off clears the short game, the
// short game on sets bases; all but 0x69A and 0x69D withdraw the other
// seats' acceptance), a slider let go (WM_HSCROLL SB_ENDSCROLL) reads the
// three sliders and withdraws it, and 0x497 first fixes a tournament or
// clan game's options and shows them. Then: WM_DESTROY the map preview
// deleted and the progress window cleared; WM_PAINT the owner-draw paint,
// the pending fade-out, the preview's start points (the random map's with
// no map chosen) and the progress window; WM_ERASEBKGND and WM_DRAWITEM 1;
// WM_NCHITTEST the tooltip control 0x695's text. WM_COMMAND: Cancel (2,
// before the game starts) saves the options, closes the dialog and leaves
// the channel (JoinLobbyNow); 0x3ED the action; 0x540 the chat line; the
// start button 0x588 checks the game and asks the chat object to start it
// (GamePhase 1, GameStartSent); the map button 0x5AA runs the map dialog;
// 0x5C2 the find page; a row's combo changed (before the game starts) its
// node, side, colour, start or team, the options sent. WM_TIMER 0x14AF8
// the users' pings; WM_HSCROLL and WM_VSCROLL the campaign difficulty
// slider (0x732) or the three sliders; 0x497 the dialog set up; 0x49B a
// control's text; 0x4E9 a tooltip's text; 0x4ED hidden. Everything else
// 0. Named by behavior.
std::intptr_t OPENYR_CALLBACK Host_Setup_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The find page dialog's procedure (0x78D120, a __stdcall DLGPROC
// outside the ledger, read from the disassembly; the setup dialogs'
// button 0x5C2 runs dialog 0xCF with it). UI::StandardWndProc first.
// WM_PAINT the owner-draw paint and pending fade-out; WM_DRAWITEM 1.
// WM_COMMAND (any notification): Cancel (2) closes it; the name box
// (0x5C1) and the message box (0x540) enable the page button (0x5C2)
// while both hold text, and leaving the name box for the message box
// finds the name (RequestFind); the page button pages the message box's
// line to the name (RequestUnicodePage, "[nick] line"; TXT_OBSERVER_CANT_
// PAGE for an observer naming a player of the game, TXT_NAME_ERROR,
// TXT_ENTER_MESSAGE); the find button (0x5C3) finds the name
// (TXT_NAME_ERROR without one); 0x607 pages the squad ("0"; TXT_NOSQUAD
// without one, TXT_ENTER_MESSAGE). 0x497 sets the name box up (9
// characters, empty) and, for a page in the last 300 ticks (PagedTimer),
// puts the pager's name in it and spends the timer; 0x4DA clicks the page
// button; 0x4DB moves the focus on, finding the name when it leaves the
// name box. Everything else 0. The box last used is FindPageField. Named
// by behavior.
std::intptr_t OPENYR_CALLBACK Find_Page_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The find page's box last used (0xB77E8C, zero in the image): the
// name box 0x5C1, the message box 0x540 or the page button 0x5C2. Named by
// behavior.
extern int FindPageField; // 0xB77E8C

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
