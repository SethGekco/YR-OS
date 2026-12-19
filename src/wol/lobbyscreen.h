#pragma once

// The chat lobby screen (wave 24w, WOL pass, fork L1): the eight lists of
// tour battle names it reads, filled once, the by-value list release it
// calls, the screen and its dialog's procedure.

#include "platform/systemcall.h"
#include <cstdint>

#include "runtime/wstring.h"
#include "wol/lists.h"

namespace WOL {

// (?) Eight lists of the tour's battle names (each zeroed by its start-up
// initializer, 0x77C5E0 to 0x77C880; their atexit destructors not
// converted), filled by Fill_Battle_Lists and read by the chat lobby
// screen (0x787770). Named by address: what tells them apart is not
// known yet.
extern GlobalList<Wstring> BattlesB73BD8; // 0xB73BD8  01-W028, 01-W026, 01-W024 (V01)
extern GlobalList<Wstring> BattlesB736F8; // 0xB736F8  00-W026, 00-W024, 00-W022 (V00)
extern GlobalList<Wstring> BattlesB76B00; // 0xB76B00  01-W022, 01-W020, 01-W018 (V01)
extern GlobalList<Wstring> BattlesB76510; // 0xB76510  00-W020, 00-W018, 00-W017 (V00)
extern GlobalList<Wstring> BattlesB73AE8; // 0xB73AE8  01-W032.V01
extern GlobalList<Wstring> BattlesB77820; // 0xB77820  00-W031.V00
extern GlobalList<Wstring> BattlesB73708; // 0xB73708  01-W030.V01
extern GlobalList<Wstring> BattlesB76188; // 0xB76188  00-W029.V00

// (?) The eight battle lists emptied (their names destroyed, Count 0) and
// BattlesFilled cleared (0x798140; no caller). Named by behavior.
void Clear_Battle_Lists();

// (?) Whether Fill_Battle_Lists ran (0xB77E10). Named by behavior.
extern bool BattlesFilled; // 0xB77E10

// (?) The battle lists filled (0x797C20), once (BattlesFilled): the
// function's sixteen static names (0xB76914, made on the first call, bit
// 0 of 0xB76954, their atexit destructor 0x798120) set to the battle
// files, the eight lists emptied (each name destroyed, Count 0), then
// each name inserted at the front of its list: three into BattlesB73BD8,
// BattlesB76B00, BattlesB736F8 and BattlesB76510 (so the last first), one
// into BattlesB73AE8, BattlesB73708, BattlesB77820 and BattlesB76188 (the
// last three inline). Named by behavior.
void Fill_Battle_Lists();

// (?) The chat lobby screen (0x787770, __fastcall: the dialog in ECX,
// `resumed` in DL). Back from a tour game (ChatMuted at mode 4, game
// kind 3, a surviving score line): the battle list of the player's side
// (won: side 0 BattlesB736F8, side 1 BattlesB73BD8; lost: side 0
// BattlesB76510) copied and released. ChatMuted and GamePhase cleared;
// at mode 4 with kind 3 the side sent as the team (RequestSetTeam) and
// the battle lists filled once. The network brought up (Init_Network);
// while PumpHeld the log-in (Log_In), its answer when not 1. The events
// reset; without `dialog` the lobby dialog (0x113, Lobby_Proc) is begun
// over the dialog frame with the lobby art, the message of the day put
// line by line into the chat output (each line the format) and released,
// GUI:LoginComplete shown. The squad asked for (SquadRequests counted),
// the buddy lists and tables emptied and the buddy list asked for, the
// next buddy looked for (not in a quick match), the buddies' ladders
// queued; TXT_REQ_CHANLIST and, once the channel list came
// (Request_Channel_List(0, false, true)), TXT_JOINLOB on the waiting
// dialog's status line, and the best lobby joined (unknown_84A210's low
// byte then 1). Joined (any event but abort and error): the waiting
// dialog closed, the lobby dialog shown and focused (its 0x540), the
// lobby's times reset, and the events waited on 20 ms at a time with the
// pump between, another lobby joined when JoinLobbyNow is set (eleven
// controls disabled; none: cancel 0x686 enabled again and the error
// event set; else message 0x593 posted): abort and error end the screen,
// 6 (2 for 15) leaves the lobby (the error text emptied), 7 (a game)
// leaves the channel with 1. Leaving closes the dialog, pumps and leaves
// the channel. Every way out (the failed joins too): the waiting dialog
// closed, the error text shown (NetShare's box), the dialog and every
// other closed, the lobby art released, ChatMuted set for 1, Teams
// cleared at mode 4 with kind 3; the answer (0, 1 or 2). Named by
// behavior.
int Chat_Lobby_Screen(void * dialog, bool resumed);

// (?) The lobby dialog's procedure (0x78AC10, a __stdcall DLGPROC
// outside the ledger, 9,488 bytes; converted without a marker in
// wol/lobbyproc.cpp, wave 25a). UI::StandardWndProc first, its answer when
// not 0. WM_DESTROY stops the timers 0 and 0x55D and saves the observer
// mode; WM_SETFOCUS focuses the chat box (0x540); WM_PAINT paints;
// WM_ERASEBKGND 1; WM_DRAWITEM the owner-draw item, 1. WM_COMMAND: the
// action button (0x3ED) and the chat box (0x540: the page, reply, buddy
// and clan filter and online commands, else the line sent); another quick
// lobby (0x53D: JoinLobbyNow, LobbyNumber, event 9); 0x547, 0x5C0, 0x686
// end the lobby (EventExit), 0x689 too with the session's 5 and 4; the
// refresh button (0x55D, off for 3 s); the find page (0x5C2); the squad
// message (0x608); the options (0x61F); create (0x62B) and join (0x62D);
// the browser pages (0x688 Battleclans, 0x7A3 Ladder, 0x7A6 News); the game
// list (0x6EE, a double click joins); the observer choices (0x75F, 0x760);
// the game list's sort headers (0x765..0x769) and the user list's
// (0x76A..0x76C). WM_TIMER: 0 (30 s) and 1 (53 s) ask for the games and
// the lobbies while the lobby is on top, 0x55D gives the refresh button
// back. 0x497 sets the dialog up (pictures, column stops, the lists, the
// timers); 0x4E9 answers the user and game lists' tooltips; 0x4ED hides
// the dialog; 0x593 asks for the lobbies (waited for) and the games with
// the quick lobby list off. Everything else 0. Named by behavior.
std::intptr_t OPENYR_CALLBACK Lobby_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) A List<Wstring> passed by value released (0x7982A0, __stdcall with
// the list's three words, ret 0xC): its `count` names destroyed, then the
// block freed (operator delete, also for null). Named by behavior.
void Free_Name_List(int count, int capacity, Wstring * items);

} // namespace WOL
