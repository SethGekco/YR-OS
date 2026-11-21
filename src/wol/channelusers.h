#pragma once

#include "core/basicstructures.h"
#include "runtime/wstring.h"
#include "session/wol.h"

// The channel's users as the chat sink hears of them (wave 20b, upper
// range; User_Left and its helpers wave 21w).
namespace WOL {

// (?) The names of the eight quick lobbies (0xB73E1C..0xB73E38): the
// string table's texts of wonline.cpp lines 0xAC0..0xAC7, set by 0x780110
// (not converted); null before. User_Left names a lobby channel
// ("Lob_41_<n>") by them. Named by behavior.
extern WideChar const * LobbyNames[8]; // 0xB73E1C

// (?) The ping shown in each of the eight player rows of the lobby
// (milliseconds), -1 for none. Got_Ping sets a row's; User_Left clears the
// rows of no player. Named by behavior.
extern int RowPings[8]; // 0xB76440

// (?) Nonzero while a channel join is awaited (the joining code counts it
// up and waits up to 150 pumps for it to drop; User_Left zeroes it when
// the local user leaves). Named by behavior.
extern int ChannelJoinPending; // 0xB77DD0

// (?) Set when a guest leaves a channel in the quick-lobby mode (the
// session's unknown_0C 5): the executable's log calls it g_JoinLobbyNow.
extern int JoinLobbyNow; // 0xB77DD8

// (?) The number of the quick lobby joined or to try ("Lob_41_<n>"): set
// from the channel's name when one is chosen or joined (0x788180,
// 0x7A5890; not converted) and one more when the player is kicked from a
// chat channel (OnUserKick). Named by behavior.
extern int LobbyNumber; // 0xB77DD4

// (?) The name of the channel a user was last kicked from as OnUserKick
// makes it (narrow, 64 bytes, zeroed first): a quick lobby's shown name,
// with its number after it from the second lobby of a name on, or else
// the channel's name. No reader of it is converted. Named by behavior.
extern char KickedChannelName[64]; // 0xB785C0

// (?) A user leaving the channel or the service (a __fastcall, the user in
// ECX). The local user (flags bit 0x8000): the channel and the seats
// cleared, "TXT_YOULEFT" printed (outside the modes 1..3), the setup
// dialogs closed and the lobby shown again. Another user: its row's ping
// cleared, its entry, seat and node removed, the rows' pings refreshed
// and, when hosting, the slot list and the game options sent again. The
// chat sink's OnChannelLeave and OnLogout call it. Named by behavior.
void User_Left(TUser * user);

// (?) The host's slot list sent as public game options (Chat slot +0x3C):
// "L" and, for each of the eight rows, the row's player name (narrowed)
// or the slot's token (NetShare::PlaceholderCode: "@Open@", "@Closed@", ...),
// each followed by ",". Named by behavior.
void Send_Slot_List();

// (?) A ping heard for player `name` (a __fastcall: `name` in ECX, `ping`
// in EDX): kept for the row of that name (case-sensitive) and shown there
// in the lobby (GDlgSupp::ShowPing: -1 below 0, 0 below 300, 1 below 500,
// else 2). Named after the executable's log text.
void Got_Ping(char const * name, int ping);

// (?) Five integers and a name read from `text` (a __fastcall: `text` in
// ECX, `first` in EDX, the rest on the stack; ret 0x14), each the next
// comma-separated token (strtok, so `text` is cut up): atoi of it, 0 when
// none is left; `last` the token after them (empty for none). The channel
// list's code (0x781480) and the buddy list's (0x79AF10, 0x79BA60) read
// channel texts with it. Named by behavior.
void Read_Comma_Fields(char * text, int & first, int & second, int & third, int & fourth, int & fifth,
	Wstring & last);

// (?) The chat object asked for the channel list of `type` (a __fastcall:
// `type` in ECX, `ping` in DL), logged first: false when it fails, else
// `type` appended to ChannelListRequests and true. Named after the
// executable's log text.
bool Request_Channel_List(int type, bool ping);

// (?) Each lobby row's ping shown again (Got_Ping with the row's player
// name, a null name for an empty row), the ping first set to none (-1)
// for a row with no player (no node or not a player's: NetShare's
// IsPlayerNode). NetShare calls it when the rows change (0x5EA3E0).
// Named by behavior.
void Show_Row_Pings();

// (?) The user named `name` (ECX; narrowed) asked to be kicked from the
// channel (Chat slot +0x54, a copy of its entry): the first of Users
// whose name matches without case; nothing for no name or no match.
// NetShare's 0x5EC9F0 calls it. Named by behavior.
void Kick_User(WideChar const * name);

// (?) The lists of the current game dialog redrawn (0x783C80, 5,806 bytes,
// a __fastcall: `keep` in ECX, `flag` in DL; not converted): with the
// lobby open its rows (NetShare 0x5EA3E0), else the chat dialog's (0x6B)
// user list and counts. Named by behavior.
void Refresh_Lobby_Lists(int keep, bool flag);

// (?) The channel list of the lobby dialog (0x113, list 0x6EE) filled
// again (0x781480, 2,109 bytes; not converted). Named by behavior.
void Refresh_Channel_List();

// (?) The best quick lobby chosen (0x788180) and joined with the key
// "zotclot9" (0x788800); the focus to the lobby's input on success, the
// channel list refreshed either way; the lobby's index or -1 (0x788A30,
// 208 bytes; not converted). Named by behavior.
int Join_Best_Lobby();

} // namespace WOL
