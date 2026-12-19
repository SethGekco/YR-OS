#pragma once

// The log-in to the chat server (wave 24w, WOL pass, fork L1): the
// connection to a listed server with the player's locale settled, the
// log-in dialog and the locale question.

#include "platform/systemcall.h"
#include <cstdint>

class Wstring;

namespace WOL {

struct TServer;

// (?) A listed server connected to (0x7864C0, __fastcall on the server):
// the nick (InitialValues::g_b73e40) and the password (g_b7778c) copied
// into its login (+0xE4) and password (+0xEE), the events reset,
// TXT_CONNECTING_SERVER (line 0x25E6) in the waiting dialog
// (Show_Wait_Message, bit 0x10, no modal wait) and RequestConnection
// (slot +0x14: timeout 0x14, MangleNick's low byte). Then the events are
// waited on (100 ms at a time, Pump between, 30 s per event): abort (0)
// or a timeout ends the wait, EventError (5) shows TXT_CANT_CONNECT (line
// 0x25F3) first; every other event counts down from 20 before it is
// looked at, the twenty-second (2 included) showing TXT_CANT_CONNECT (line
// 0x25FA); 2 before that is connected. Every way out closes
// the waiting dialog (0xC4) and focuses the top dialog's 0x540; a failure
// answers false. Connected: SetClientVersion(0x10010), AwaitingConnection
// cleared, the session's settings read; the profile (the file's for the
// nick when bit 1 of the online options is clear, else HeldProfile) gets
// the server's host for game kinds 4 and 5 (saved with bit 1 clear); the
// nick becomes the session's Handle, the profile's country and colour its
// side and colour (not random), the settings written, the nick the last
// valid persona, and the player's ladder asked of the net-util object (a
// ladder server set; no nick test). Then the player's own locale is asked
// (RequestUserLocale) and waited for (event 14; 0, 5 with TXT_WDT_NET_ERR
// at line 0x264F, and a timeout close the wait and go on). A locale in
// Locales for the lowered nick (not 0) is verified into an unset profile
// locale (state 2, saved), sent (RequestSetLocale), asked again and kept
// under the nick; without one the profile's locale, or (none) the locale
// question (dialog 0xFE, Locale_Query_Proc; a negative answer is 0)
// offered to the profile (state 3, saved), is sent and asked again, the
// table changed only when the nick is in it. True. Named by behavior.
bool Connect_Server(TServer & server);

// (?) The locale question's dialog procedure (0x796B90, a __stdcall
// DLGPROC outside the ledger): WM_INITDIALOG keeps the control as
// DWL_USER, UI::StandardWndProc's answer taken when not 0; WM_DRAWITEM
// and WM_ERASEBKGND 1; WM_PAINT painted, the fade-out run, validated, 0;
// WM_NCDESTROY the cached surface freed. 0x497: the list 0x3F0 emptied and
// filled with every locale the chat object counts, last first (0x4CC for
// 0 and 1, 0x4CD for the others, the locale as item data, each logged),
// none selected. WM_COMMAND: IDOK ends with the chosen row's locale (0
// for none), IDCANCEL with 0; a selection change in 0x3F0 enables OK
// while a row is chosen. 0 otherwise. Named by behavior.
std::intptr_t OPENYR_CALLBACK Locale_Query_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The log-in (0x787010, no arguments): LoginResult cleared and the
// online code started (Initialize; its answer when not 1); Channel and
// JoiningChannel cleared, LobbyChannels, Channels and Users emptied,
// ChannelJoinPending 0; TXT_FETCHING_SERVLIST (line 0x5EEC) in the
// waiting dialog (bit 0x10) and the server list asked for (SKU bits
// 0x2300 for game kind 3, else 0x2900): an abort or error answers -2, an
// event 8 -1 (the waiting dialog closed, AwaitingConnection set). With
// bit 0 of the online options clear the auto log-in persona is looked
// for among the stored nicks (ignoring case): found, it is the nick with
// its password (not mangled), its profile's server found from index 1
// (for game kinds 3, 1 and 2 ServerIndex when not found or without a
// profile; for the others ServerIndex for an empty server, -1 when not
// found or without a profile, nothing tried) becomes ServerIndex and is
// connected to (Connect_Server): 1. A failed connection shows the log-in
// error (Show_Login_Error); true from it answers 0 below. Then without a
// nick and with bit 1 clear the last valid persona is the nick; the auto
// log-in persona is cleared. The log-in dialog (0x10F with bit 1 clear,
// else 0x11D with the profile's fields; Login_Proc, a
// SimpleWonlineDialogControl) is opened over the dialog frame with the
// log-in art, the password field focused when there is a nick without a
// password (else the nick), and run until the control is done, the pump
// or UI::Updated answers true. Cancelled (2): the waiting dialog closed,
// AwaitingConnection set, 0. Otherwise AwaitingConnection is cleared,
// the profile (the file's for the nick with bit 1 clear, else
// HeldProfile)'s server found from index 1 becomes ServerIndex; one past
// the list is -1, -1 is 1 (none with one record), below 1 nothing; that
// server connected: with SaveNick and bit 1 clear the nick stored
// (Store_Nick with the mangle byte and the profile's locale) and the
// session's settings written; with bit 0 clear and Ask_Auto_Login the
// auto log-in question run (dialog 0x112, Auto_Login_Query_Proc); 1.
// Not connected: the waiting dialog closed, the log-in error shown,
// AwaitingConnection set, 0. Named by behavior.
int Log_In();

// (?) Set while the log-in dialog's procedure writes its own fields
// (0xB77EA0): the edit notifications that causes are not acted on. Named
// by behavior.
extern bool LoginFieldsBusy;

// (?) The log-in dialog's procedure (0x799EA0, a __stdcall DLGPROC outside
// the ledger): WM_INITDIALOG keeps the control as DWL_USER,
// UI::StandardWndProc's answer taken when not 0; WM_ERASEBKGND,
// WM_DRAWITEM and WM_PAINT (painted, the fade-out run, validated) 1.
// 0x497 sets the fields up: the nick combo box (0x628) and password field
// (0x72C) limited to 9 and 8 letters and the stored nicks of slots 1 to
// 31 listed (their slot as item data); the nick's stored password taken
// (else the nick kept with none), both shown, the save box (0x72D)
// checked when it was stored, forget (0x6EB) enabled with a nick and log
// in (0x539) with a nick and an eight-letter password; with bit 1 of the
// online options set the locale, side, colour and server combo boxes
// (0x62A, 0x6A1, 0x6A2, 0x629) filled, side and colour HeldProfile's.
// WM_COMMAND: 0x539 ends the control with 0x539, 0x686 with 2; the nick
// combo box's typed change (CBN_EDITCHANGE in 0x10F, EN_CHANGE in 0x11D)
// takes the stored nick's password or the text as the nick, a chosen row
// (0x10F only) its slot's password; the password field's EN_CHANGE takes
// its text (mangled); the save box sets SaveNick; forget drops the nick's
// row, empties its slot and clears the personas that were it; 0x6EA runs
// New_Nick, 0x6EC the account pages (Open_Browser_Dialog "Manage");
// in 0x11D the server, locale (state 3), side and colour (-2 for none)
// go to HeldProfile. 0x4DA clicks log in (PostMessage BM_CLICK) when the
// fields allow it; 0x4DB passes the focus on from the dialog's child
// holding lParam (Focus_Next_Tab_Item, wParam not 0 backwards); 0x4ED
// hides the dialog and asks for its control image. 0 otherwise. Named by
// behavior.
std::intptr_t OPENYR_CALLBACK Login_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The locale question run (0x796B30, outside the ledger): dialog 0xFE
// with Locale_Query_Proc and a SimpleWonlineDialogControl; its answer, 0
// for a negative one. Named by behavior.
int Ask_Locale();


// (?) The chosen server (ServerIndex, 1 to below Servers.Count) connected
// to with Connect_Server; false outside that range (0x786D90; no caller).
// Named by behavior.
bool Connect_Chosen_Server();

// (?) The stored nick equal to `nick` taken (0x786DC0, a __fastcall on the
// Wstring; no caller): the password (InitialValues::g_b7778c) released;
// the chat object's stored nicks 1 to 32 (GetNick) asked in turn, the
// first one that answers 0 with a name equal to `nick` without case
// becoming the nick (g_b73e40) with its password, MangleNick cleared:
// true; none: the nick released, false. Named by behavior.
bool Take_Stored_Login(Wstring const & nick);

} // namespace WOL
