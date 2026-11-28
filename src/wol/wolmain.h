#pragma once

// The online code's main loop (WOL::Main, 0x77B2A0) and the pieces it
// runs: the [WOnline] options, the log-out and the shutdown, the match
// buddy offer (wave 23b, upper range, fork W1). The screens it runs are
// declared in wol/wolscreens.h.

#include <cstdint>

namespace WOL {

struct SinkModule;

// (?) The [WOnline] options of the settings INI (Read_Options): pages and
// finds allowed (AllowPage, AllowFind), the chat object's language filter
// (LangFilter), the lobby's own music (LobbyMusic) and ShowAll, read with
// 1 as the default (DisplayAsian, DisplayLatin, DisplayBuddies and
// DisplayClan are wol/chatfilter.h's). Named after the INI keys.
extern int AllowPage;  // 0xB76234
extern int AllowFind;  // 0xB779F0
extern int LangFilter; // 0xB779BC
extern int LobbyMusic; // 0xB7690C
extern int ShowAll;    // 0xB77784

// (?) What the player is logged in for (0xB73678): 0 not logged in, 1 the
// chat and the ladder matches (the session's unknown_0C 1, 2, 4 or 5), 2
// a quick match tournament (unknown_0C 3). Main logs in when the screen
// asked for needs it and out when the screen asked for needs another
// kind. Named by behavior.
extern int LoginKind; // 0xB73678

// (?) The [WOnline] options read from the settings INI (CCINIClass::
// INI_RA2MD): AllowPage, AllowFind, LangFilter, LobMusic, ShowAll,
// DisplayAsian and DisplayLatin (ReadInteger, default 1), DisplayBuddies
// and DisplayClan (ReadBool, default false); then the observer mode
// (NetShare::ReadObserverMode, a tail call). Named by behavior.
void Read_Options();

// (?) The options put to use: with a chat object its language filter set
// (SetLangFilter, +0x7C: LangFilter) and finds and pages allowed
// (SetFindPage, +0x68: AllowFind, AllowPage); the observer choices shown
// (NetShare::ShowObserverChoices with no dialog). Without LobbyMusic the
// theme queued is -3 (ThemeClass::Queue). With it, a theme that does not
// play, or plays the INTRO theme (LastTheme, QueuedTheme when that is -1),
// is stopped at once and -2 queued. Named by behavior.
void Apply_Options();

// (?) The log-out: AwaitingConnection set; in a quick match tournament
// (SessionClass GameMode 4, unknown_0C 3) the Teams table emptied (each
// node's key destroyed and the node freed, every bucket null, Count 0,
// then halved through Shrink_Table while above its minimum unless
// KeepSize). With a chat object: the eighteen events reset, the online
// pump run and the chat object asked to log out (RequestLogout, +0x34);
// when that answers 0, TXT_WOL_LOGGING_OUT in the waiting dialog
// (Show_Wait_Message, bit 0x20, no modal wait) and the events waited on
// 100 ms at a time (the pump run after each time-out) until the abort (0)
// or the disconnection (9) came or five other events did (each reset).
// Then the dialog of value 0x11E closed (0), bit 0x20 taken from
// AwaitedAnswers with the waiting dialog (0xC4) closed when none is left,
// and the top dialog's input field (0x540) focused. AwaitingConnection is
// left set. Named by behavior.
void Log_Out();

// (?) The online code shut down: the lobby's preview picture deleted
// (ModemLobby::Preview, null after); the dialog of value 0x11E closed.
// When it was started (InternetStarted): NetShare's placeholders deleted,
// then for the chat, net-util and download objects that are there their
// sinks unadvised (the object's IConnectionPointContainer asked for, the
// point of IChatEvent, INetUtilEvent or IDownloadEvent found, Unadvise
// with ChatCookie, NetUtilCookie or DownloadCookie; the point and the
// container released) and the object released; the three null, the
// eighteen events closed (CloseHandle), the sinks' module ended
// (Term_Sink_Module) and InternetStarted cleared. Named by behavior.
void Shut_Down();

// (?) The sinks' module ended (0x7AC500, ATL's AtlModuleTerm, a
// __stdcall): for a null module E_INVALIDARG (0x80070057). Otherwise each
// entry of its object map (0x24-byte entries, 0x1C-byte with a module
// size of 100) released (its object +0x10, Release, then the word zeroed)
// and its class's termination (+0x20) called with 0, until a null class
// id; the three locks deleted (left out: no threads); each node of the
// termination list (+0x80: the function, its argument, the next node)
// called and freed; the module's heaps destroyed when it has one (+0x18)
// and owns them (+0x6C). 0. Named by behavior.
long Term_Sink_Module(SinkModule * module);

// (?) [Ask] AutoLogin of wolinfoMD.ini written as `ask` (WriteBool) and
// the file saved, the file made first when it is not there (as
// Set_Auto_Login_Persona makes it: still open for reading, so a file
// just made gets nothing, quirk kept). A __fastcall (`ask` in CL). Named
// by behavior.
void Set_Ask_Auto_Login(bool ask);

// (?) Whether the player is offered to add the match opponent as a buddy
// ([Ask] AddMatchBuddies of wolinfoMD.ini, ReadBool with true as the
// default); false when the file is not there (it is not made). Named by
// behavior.
bool Ask_Add_Match_Buddies();

// (?) [Ask] AddMatchBuddies of wolinfoMD.ini written as `ask` (WriteBool)
// and the file saved, the file made first when it is not there (a copy of
// Set_Ask_Auto_Login with the other key, the same quirk: a file just made
// gets nothing). The executable's 0x779A40, a __fastcall (`ask` in CL)
// outside the ledger, so no marker; wave 24w. Named by behavior.
void Set_Ask_Add_Match_Buddies(bool ask);

// (?) After a match: ChatMuted cleared; unless PumpHeld, when the player
// is to be asked (Ask_Add_Match_Buddies) and the opponent (the name at
// 0xB76AC4) may be added (Can_Add_Buddy), the match buddy dialog (0x122,
// Match_Buddy_Proc) run with a SimpleWonlineDialogControl. Named by
// behavior.
void Offer_Match_Buddy();

// (?) The match buddy dialog's procedure (0x7A29E0, a __stdcall DLGPROC
// outside the ledger, so no marker; 1,168 bytes, converted in wave 24w).
// Offer_Match_Buddy runs the dialog 0x122 with it. At WM_INITDIALOG the
// control (the init data's +4) kept as DWL_USER, before
// UI::StandardWndProc, whose answer is taken when not 0. WM_ERASEBKGND 1;
// WM_PAINT the owner-draw paint, the pending fade-out and the window
// validated, 1; WM_DRAWITEM OwnerDraw::DrawItem, 1. 0x497: the question
// (WOL:AddBuddyQuery, line 0x726B, with the opponent's name at 0xB76AC4
// through "%hs" style formatting) sent to control 0x71B as 0x4B2, 0.
// WM_COMMAND, both buttons: the player asked again unless 0x6F9 is
// checked (Set_Ask_Add_Match_Buddies). IDCANCEL (2) then ends the control
// with 2. IDOK (1), when the opponent may be added (Can_Add_Buddy): a
// zeroed TUser with the name (strncpy, 9) asked of the chat object
// (RequestBuddyAdd, no null check); when he still may be added, the name
// appended to Buddies, BuddyFinds and LadderQueries, then, unless a find
// asked under 5 seconds ago is pending, the first of BuddyFinds moved
// into BuddyFindName and looked for (RequestFind) with LastFindTime the
// clock; whenever the first Can_Add_Buddy passed, the ladder queries
// sent (Send_Ladder_Queries). Then the control ended with 1. Other
// commands and messages: 0. Named by behavior.
std::intptr_t Match_Buddy_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The auto-login question's dialog procedure (0x79AE00): at
// WM_INITDIALOG the control (the init data's +4) kept as DWL_USER before
// UI::StandardWndProc, whose answer is taken when not 0. WM_DRAWITEM:
// OwnerDraw::DrawItem, 1. WM_PAINT: the owner-draw paint, the pending
// fade-out, the window validated, 1. WM_ERASEBKGND: 1. WM_COMMAND from
// IDOK: the nick (InitialValues::g_b73e40) kept as the auto-login persona
// (Set_Auto_Login_Persona) and the dialog ended with 1; from IDCANCEL:
// [Ask] AutoLogin written as whether the check box 0x6F9 is not checked
// (IsDlgButtonChecked) and the dialog ended with 2. 0 otherwise. Named
// by behavior.
std::intptr_t Auto_Login_Query_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The online code's main loop (0x77B2A0, a __fastcall: `resumed` in
// CL, true when the start-up comes back to it from an online game): 1 a
// game is to start, else 0 (or Log_In's or Run_Information's failure).
// The mouse shown (WWMouseClass slot 4 while its count, slot 10, is
// below 0); the channel state reset (Reset_Channel_State); the INTRO
// theme (the last theme, or the queued one when that is -1) queued off
// (ThemeClass::Queue of -3); the [WOnline] options read; the theme
// player's shuffle (+0x12) kept and set; the options applied. Without a
// nick (g_b73e40) the auto-login persona taken, and still without one
// the last valid persona while bit 1 of the online options is clear.
// Then until it ends: the screen asked for (the session's unknown_0C)
// needing a log-in (LoginKind 1 for 1, 2, 4 and 5, 2 for 3) while not
// logged in: Log_In; 0 ends at unknown_0C 0 (GameMode 0, Shut_Down, the
// shuffle restored, Close_All_Dialogs: 0), else unknown_0C and
// unknown_10 0; 1 LoginKind that kind; other answers end (GameMode,
// unknown_0C and unknown_10 0, Shut_Down, the shuffle restored,
// Close_All_Dialogs: the answer). The options applied, then by
// unknown_0C: 0 the online menu (`resumed` cleared; ends unless it
// answers 1); 1 and 2 the quick match screen (0 back to unknown_0C 0,
// else the end), when resumed only the match buddy offer and unknown_0C
// 0; 3 the tour (WDT_Screen of `resumed`, the match buddy offer first
// when resumed; false back to 0, else the end); 4 the chat lobby
// (Chat_Lobby_Screen of no dialog and `resumed`: not 0 the end, else
// unknown_0C 4 back to 0); 5 the buddy list (not 0 the end, else
// unknown_0C 5 takes unknown_10, unknown_10 0); 6 the information screen
// (-2 and -1 end as a failed log-in does, 0 back to 0). `resumed` is
// cleared by each but the resumed quick match. Unless the answer is 1,
// when logged in for another kind than the next screen's, or at the end,
// Log_Out and LoginKind 0. At the end: 1 Close_All_Dialogs and 1; else
// Shut_Down, GameMode, unknown_0C and unknown_10 0, the shuffle restored,
// Close_All_Dialogs and 0. Named by behavior.
int Main(bool resumed);

// (IsDlgButtonChecked 0x7E1410: WOL::Is_Dlg_Button_Checked, wol/setupprocs.h.)

} // namespace WOL
