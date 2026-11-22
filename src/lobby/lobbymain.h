#pragma once

#include <cstdint>

// The LAN lobby itself (wave 23a, dialog pass): the loop that runs the LAN
// lobby dialog (0xBB), the host's game lobby (0xBC) and a guest's (0xBD)
// until a game starts or the lobby is left, and its helpers (netdlg2.cpp in
// the executable). Named by behavior (YRpp names none of them).

namespace NetShare {

// (?) The AI INI's CRC (AI_INI_CRC) as LAN_Lobby took it when it opened;
// the join request this computer sends (Send_Join_Request) carries it at
// +0x47. Named by behavior; the rules' and the art's are LobbyRulesCRC and
// LobbyArtCRC (lobby/lobbypackets.h).
extern unsigned LobbyAICRC; // 0xAC0274

// (?) Whether the host takes part as an observer: LAN_Lobby makes the
// host's node an observer (and the observer row 0) when it is set. A byte
// next to LobbyLaunched that the LAN dialog's procedure (0x5DDBD0, pending)
// keeps; nothing converted sets it. Named by behavior.
extern bool HostAsObserver; // 0xAC0269

// (?) The game's serial number read into `serial` (ECX; 23 bytes, the
// lobby's is NetShare::Serial): first "0000000000000000000000" (22
// zeros); then the Serial value of the key "SOFTWARE\Westwood\Yuri's
// Revenge" of HKEY_LOCAL_MACHINE (registry shim lobby/registrykeys; up to 0x80 bytes, cut
// to 22 characters; nothing when the key or value is missing, or the value
// does not fit: an empty serial). Then woldata.key (opened "r", a text
// mode read: CR LF is one LF, Ctrl-Z ends it): none, false (the serial as
// read). Each of its bytes `c` turns one digit of the serial: digit i
// becomes ((digit - '0') % 10 - c + 1000) % 10 + '0' (C remainders, the
// digit's char signed), i going round over the serial's length as it is
// after the change (an empty serial thus grows one digit); true, the
// changed serial copied out. Named by behavior.
bool Read_Serial(char * serial);

// (?) The lobby's lists aged on the tick stopwatch (TickStopwatch): a game
// of the game list (from entry 1; not the one named Game::NetworkText,
// wcscmp) last heard of more than 300 ticks ago (compared unsigned) is
// logged ("Game '%ls' has timed out"), deleted and taken out (the
// game list redrawn: Refresh_Game_List; at or before PlayerListMode the
// player list too, Refresh_Player_List(false), and a join query sent at
// once, Broadcast_Lobby_Packets(false, true, false, false)). A player of
// the player list (from entry 1) without a time gets the time now; one
// heard of 361 ticks ago or more is deleted and taken out (the player list
// redrawn); one of 301 to 360 not yet asked (+0x38) is asked whether it is
// there (command 5 with the Handle, no acknowledgement; the idle work
// after it) and marked. Quirk kept: the entry moved into a removed one's
// place is passed over until the next call. Named by behavior.
void Age_Lobby_Lists();

// (?) The join request for the game at `game` (ECX; an index into the
// game list) as a player or, with `observer` (EDX), an observer: refused
// with a chat line in the lobby's colour (-1) and the SystemError sound
// when there is no game chosen (game below 1: TXT_MUST_SELECT_GAME), no
// game to join (fewer than two entries or `game` past them:
// TXT_NOTHING_TO_JOIN), no Handle (TXT_NAME_ERROR), a Handle that is one
// of the seven placeholder names (PlaceholderNames, narrowed, strcmp) or a
// placeholder code (IsPlaceholderCode: ERROR:NameIsReservedWord), or a
// game that is not open (+0x34 clear: TXT_GAME_IS_CLOSED): false.
// Otherwise command 6 to the game's address with an acknowledgement: the
// Handle (+0x04), Serial (+0x18), GetChosenSide (+0x2F), GetChosenColor
// (+0x33), VersionClass::Min_Version (+0x3B) and Max_Version (+0x3F), the
// lobby's rules, AI and art CRCs (+0x43, +0x47, +0x4B), BuildInfo::
// Number_Value (+0x4F) and the observer flag (+0x57); JoinTimer started
// with 600 ticks; true. Named by behavior.
bool Send_Join_Request(int game, bool observer);

// (?) A guest's scenario once the host starts (the callers pass 0 or 1 in
// ECX, which is not read): the global timing set (SetTiming: the response
// time + 2, at least 30; -1; 1,000; global). The session's map found here
// (Find_Scenario_File with its digest, size and flag): logged, READY_TO_GO
// (0x13) sent to the router address with an acknowledgement and its sends
// waited for (while the channel serves). Not found: logged; unless the
// session's +0x8D0 flag is set for a map that is not random, the map is
// fetched from the host (RMG::ClearStarts, Get_Scenario_From_Host, and
// for a random map its picture too). Had: the file name copied into the
// scenario (ScenarioClass +0x125C), the timing set again (the response
// time, at least 20 (logged when lower); -1; eight times it, at least
// 120; global) and the global timing (60, -1, 600): true. Not had: the
// scenario index -1, TXT_UNABLE_PLAY_WAAUGH in a message box (TXT_OK),
// command 0x0A with the Handle to each player of the player list (from
// entry 1, acknowledged, the idle work after each), broadcast and to the
// destination network when there is one, the sends waited for: false.
// Named by behavior.
bool Fetch_Scenario();

// (?) The LAN lobby (dialog 0xBB) run until a game starts (true) or it is
// left (false). See lobby/lobbymain.cpp for the steps; LobbyResult carries
// the dialogs' requests: 0x5C0 or 2 leave (the lobby, or the game's lobby
// back to it), 0x6CC host a game, 0x6CD and 0x6CE join the chosen game (as
// a player as Game::ObserverMode says, or as an observer), 0x588 start the
// hosted game, 1 the host started the guest's game. Named by behavior.
bool LAN_Lobby();

// (?) The LAN lobby dialog's procedure (0x5DDBD0) and the host's game
// lobby's (0x5DE520): not in the ledger, pending (no marker), as the
// guest's (Guest_Lobby_Proc) was before wave 22b.
std::intptr_t LAN_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);
std::intptr_t Host_Lobby_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

} // namespace NetShare
