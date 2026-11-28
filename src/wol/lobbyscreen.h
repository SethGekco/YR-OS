#pragma once

// The chat lobby screen (wave 24w, WOL pass, fork L1): the eight lists of
// tour battle names it reads, filled once, the by-value list release it
// calls, the screen and its dialog's procedure.

#include <cstdint>

#include "runtime/wstring.h"
#include "wol/lists.h"

namespace WOL {

// (?) Eight lists of the tour's battle names (each zeroed by its start-up
// initializer, 0x77C5E0 to 0x77C880; their atexit destructors not
// converted), filled by Fill_Battle_Lists and read by the chat lobby
// screen (0x787770). Named by address: what tells them apart is not
// known yet.
extern List<Wstring> BattlesB73BD8; // 0xB73BD8  01-W028, 01-W026, 01-W024 (V01)
extern List<Wstring> BattlesB736F8; // 0xB736F8  00-W026, 00-W024, 00-W022 (V00)
extern List<Wstring> BattlesB76B00; // 0xB76B00  01-W022, 01-W020, 01-W018 (V01)
extern List<Wstring> BattlesB76510; // 0xB76510  00-W020, 00-W018, 00-W017 (V00)
extern List<Wstring> BattlesB73AE8; // 0xB73AE8  01-W032.V01
extern List<Wstring> BattlesB77820; // 0xB77820  00-W031.V00
extern List<Wstring> BattlesB73708; // 0xB73708  01-W030.V01
extern List<Wstring> BattlesB76188; // 0xB76188  00-W029.V00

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
// outside the ledger, 9,488 bytes, not converted: a pending seam for
// Chat_Lobby_Screen). Named by behavior.
std::intptr_t Lobby_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) A List<Wstring> passed by value released (0x7982A0, __stdcall with
// the list's three words, ret 0xC): its `count` names destroyed, then the
// block freed (operator delete, also for null). Named by behavior.
void Free_Name_List(int count, int capacity, Wstring * items);

} // namespace WOL
