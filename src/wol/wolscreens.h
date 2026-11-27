#pragma once

// The screens the online code's main loop (WOL::Main, wol/wolmain.h)
// runs, by the session's unknown_0C (wave 23b, upper range, fork W1):
// the online menu (0), the ladder and quick match screens (1 to 3), the
// chat lobby (4), the ladders (5) and the player's information (6), with
// the log-in they need. Dialog procedures outside the ledger that are not
// converted are pending seams of their own (runtime/pending.h).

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
// 0x7983E0 for 0x11C; __stdcall DLGPROCs outside the ledger, about 1,300
// and 1,250 bytes, not converted: pending seams). Named by behavior.
std::intptr_t Selection_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);
std::intptr_t Selection_Proc_Alt(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The information screen's procedure (0x799080 for the dialog 0x114;
// a __stdcall DLGPROC outside the ledger, about 3,000 bytes, not
// converted: a pending seam). Named by behavior.
std::intptr_t Information_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

} // namespace WOL
