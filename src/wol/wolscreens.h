#pragma once

// The screens the online code's main loop (WOL::Main, wol/wolmain.h)
// runs, by the session's unknown_0C (wave 23b, upper range, fork W1):
// the online menu (0), the ladder and quick match screens (1 to 3), the
// chat lobby (4), the ladders (5) and the player's information (6), with
// the log-in they need. Dialog procedures outside the ledger that are not
// converted are pending seams of their own (runtime/pending.h).

#include "platform/systemcall.h"
#include <cstdint>

namespace WOL {

// (?) The player's own ladder entry asked for (inline in 0x798DE0,
// 0x799D30 and 0x7864C0): with a net-util object, a ladder server
// (LadderHost not empty) and a nick (InitialValues::g_b73e40 not empty),
// a ladder list request (+0x14: the nick, ProductSKU masked with
// 0xFFFF00, team -1, condition 0, sort 0) and a high score request
// (+0x38) to LadderHost and LadderPort. Not a game function.
void Ask_Own_Ladder();

// (?) The online menu (unknown_0C 0): WOLAPIOptions read, the dialog
// frame drawn (Draw_Dialog_Frame, no surface, true), the player's own
// ladder asked for (Ask_Own_Ladder), the multiplayer selection art loaded
// and the menu run with a SimpleWonlineDialogControl: the dialog 0x10E
// (Selection_Proc) while bit 1 of the options is clear, else 0x11C
// (Selection_Proc_Alt); the art unloaded. Whether unknown_0C is not 0
// after (another screen was chosen). Named by behavior.
bool Run_Online_Menu();

// (?) The player's information screen (unknown_0C 6): the online code
// started (Initialize: its answer when that is not 1);
// TXT_FETCHING_SERVLIST in the waiting dialog (Show_Wait_Message, bit
// 0x10, no modal wait) and the server list asked for (Request_Server_List
// with 0x2300 for a quick match tournament, unknown_0C 3, else 0x2900): 1
// answers -2, 2 answers -1. Then the player's own ladder asked for, the
// information art loaded, the dialog 0x114 (Information_Proc) run with a
// SimpleWonlineDialogControl and the art unloaded: whether unknown_0C is
// not 0 after (1 or 0). Named by behavior.
int Run_Information();

// (?) The online menu's procedures (0x7988C0 for the dialog 0x10E,
// 0x7983E0 for 0x11C; __stdcall DLGPROCs outside the ledger, wave 24w).
// WM_INITDIALOG keeps the control (the init block's +4) in DWL_USER;
// UI::StandardWndProc next, its answer when not 0; the control read back
// from DWL_USER. WM_PAINT: the owner-draw paint, the pending fade-out, the
// window validated, 1. WM_ERASEBKGND 1. WM_DRAWITEM OwnerDraw::DrawItem,
// 1. 0x497 (the dialog's start): Selection_Proc first shows the player's
// profile when there is a nick (g_b73e40; PlayerProfile::Load, then
// Show_Profile with the nick shown when one was loaded); both then put
// the pictures (PCX::GetSurface) in their controls (SetStaticPCX, each
// when both are had): 0x746 gt18, 0x748 wolclan, 0x749 wolreslk, 0x74A
// wolob, 0x752 wolpriv, 0x75C pingg, 0x75D pingy, 0x75E pingr, 0x79E
// number1, 0x79F and 0x7A0 number0, 0x7A1 cooperat, 0x7A2 comchief
// (.pcx). WM_COMMAND: the screen chosen in the session's unknown_0C and
// the control ended with the button: 0x686 (back) 0, 0x6E0 1, 0x771 2,
// 0x6E1 4, 0x6E2 5 (unknown_10 0 too); 0x6E4 6 (Selection_Proc) or 0x6E3
// 3 (Selection_Proc_Alt); 0x55F the community page: the URL under HKLM
// "Software\Westwood\Yuri's Revenge\URL", value "Community" (up to
// 0x200 bytes), opened (Launch_Browser, not confirmed) when it is read.
// Everything else 0. Named by behavior.
std::intptr_t OPENYR_CALLBACK Selection_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);
std::intptr_t OPENYR_CALLBACK Selection_Proc_Alt(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The information screen's procedure (0x799080 for the dialog 0x114;
// a __stdcall DLGPROC outside the ledger, 2,770 bytes of code and its
// switch tables to 0x799CD0; wol/informationproc.cpp, wave 24w). As the
// menu's: WM_INITDIALOG keeps the control (the init block's +4) in
// DWL_USER, UI::StandardWndProc's answer when not 0, the control read
// back; WM_PAINT painted, faded, validated, 1; WM_ERASEBKGND 1;
// WM_DRAWITEM drawn, 1. 0x497 (the start): the nick combo 0x628 emptied
// (UI::ClearComboBox), limited to 9 characters, GUI:Default first (data
// -1, selected), then each nick slot 1 to 32 the chat object has
// (GetNick 0, a name not empty) widened with its slot as data; the locale
// (0x62A), side (0x6A1), colour (0x6A2) and server (0x629) lists filled;
// the nick's profile shown (Show_Profile, the nick shown) when it loads;
// the delete (0x6EB), buddy (0x687) and auto-login (0x6FF) buttons enabled
// when the selected nick has a slot (data not -1), the auto-login box
// checked when the auto-login persona is the nick (g_b73e40). 0x4ED: the
// dialog hidden, SetNeedsControlImage(1). WM_COMMAND, 0 always: 0x628
// with CBN_SELCHANGE: the box 0x6FF hidden (0x49D with 1), the nick
// emptied and taken from the selected slot (GetNick), the profile loaded,
// the box enabled with a slot, checked as at the start, shown (0x49D with
// 0, invalidated), the profile shown (the nick not shown), 0x6EB and
// 0x687 enabled when there is a slot and a nick. 0x629 / 0x62A / 0x6A1 /
// 0x6A2 with CBN_SELCHANGE and 0x773: the nick's profile loaded and, when
// it is, its server (the combo's text), locale (the item data, 0 when
// nothing is selected, state 3), country or colour (-2 when none), match
// by resolution (the box checked) set and the profile saved. 0x686: the
// menu (unknown_0C 0), 0x687: the buddy list (unknown_0C 5, unknown_10 6),
// each ending the control with its id. 0x688 / 0x6EC / 0x7A3: the
// browser's Battleclans, Manage and Ladder pages (Open_Browser_Dialog).
// 0x6EA: New_Nick. 0x6EB: the selected nick (lower-cased) taken off the
// auto-login and last valid personas when it is theirs, its slot emptied
// (SetNick with "", "", 1) and its row deleted when it has one, nothing
// selected; then the fields cleared (Clear_Profile_Fields), 0x6EB
// disabled, the first row selected and the default profile shown with no
// nick, the box 0x6FF disabled and unchecked. 0x6FF: checked, the nick is
// the auto-login persona; unchecked, the persona emptied when it is the
// nick (lower-cased). Anything else 0. Named by behavior.
std::intptr_t OPENYR_CALLBACK Information_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);


// (?) TXT_FETCHING_SERVLIST in the waiting dialog (Show_Wait_Message, bit
// 0x10, no modal wait) and the server list asked for (Request_Server_List,
// 0x2300 for unknown_0C 3, else 0x2900), its answer answered (0x7975E0, a
// function of the gap run after 0x7970D0's jump table; no caller: the
// screens make the same steps in line). Named by behavior.
int Fetch_Server_List();

} // namespace WOL
