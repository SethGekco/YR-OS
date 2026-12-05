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

// (?) Kick_User of a narrow name (0x7A2830, a __fastcall: `name` in ECX):
// the first of Users whose name matches without case (_stricmp with the
// name's non-const PeekBuffer) asked to be kicked (Chat slot +0x54, the
// copy of its entry); nothing for no match. The copy is not zeroed (only
// its first word); Users' count is read each round. No caller in the
// executable. Wave 26 (w26b14); named by behavior.
void Kick_User(Wstring & name);

// (?) The users' pings asked (0x7A0D10; nothing once GamePhase is not 0):
// for each of Users (the count read once; a row past the live count
// keeps the last copy, the copy first zeroed) "Requesting ping for %s at
// %s" logged with the name and the address (inet_ntoa) and NetUtil asked
// (RequestPing of the address, 1,000 ms, one handle word for all). No
// caller in the executable (the online code has the loop in line). Wave
// 26 (w26b14); named by behavior.
void Request_User_Pings();

// (?) The lobby row of `user` (0x7A0DD0, a __fastcall: `user` in ECX;
// nothing for none) shown with no ping: the first player row whose
// node's name (narrowed by WideToCharRing) is the user's (strcmp in line,
// case-sensitive) gets GDlgSupp::ShowPing -1 when the lobby dialog is up
// (NetShare::Lobby_Dialog). No caller in the executable (User_Left has
// the steps in line). Wave 26 (w26b14); named by behavior.
void Clear_User_Ping(TUser const * user);

// (?) `user` (ECX, a __fastcall; `ascending` in DL) copied into Users at
// its place by name: the operators (flags bit 0) first, each group in
// name order without case (_strcmpi), ascending or descending; a user
// goes before the first of his group whose name is at or after his
// (ascending) or at or before it (descending), or at the group's end.
// Into an empty list at 0. The chat sink's user and join handlers call it
// (0x7A3100, 0x7A4EC0, 0x7A5890, 0x7A7110, 0x7AB440; descending under
// the user sort 1, ascending under 0 and above 5; the sorts 2 and 3 go to
// Add_User_By_Rung, 4 and 5 to Add_User_By_Clan). Named by behavior.
void Add_User_Sorted(TUser const * user, bool ascending);

// (?) `user` copied into Users at its place by ladder rung (0x782320, a
// __fastcall like Add_User_Sorted; the user sort 2 ascending, 3
// descending): the operators first; in each group the users with a rung
// (ActiveLadders' record of the lowered name, +0x1C; 1 or more) by rung,
// then those without, each rung's users by name without case (_strcmpi,
// ascending in both orders). A user goes before the first of his group
// with no rung or whose rung is at or past his (at or above it
// ascending, at or below it descending; a user with no record passes
// every ranked entry), then past those of his rung whose names are
// before his. Into an empty list at 0. Named by behavior.
void Add_User_By_Rung(TUser const * user, bool ascending);

// (?) `user` copied into Users at its place by clan (0x782BB0, a
// __fastcall like Add_User_Sorted; the user sort 4 ascending, 5
// descending): the operators first; in each group the users with a clan
// abbreviation (+0x57) in that order without case (_strcmpi), then those
// with none, each clan's users by name without case (ascending in both
// orders). Into an empty list at 0. Named by behavior.
void Add_User_By_Clan(TUser const * user, bool ascending);

// (?) The lists of the current game dialog redrawn (0x783C80, 5,806 bytes,
// a __fastcall: `keep` in ECX, `flag` in DL; wol/lobbylist.cpp): with the
// LAN lobby open its rows (NetShare::RefreshRows with `flag`); nothing
// while the dialog 0x6B is up; else the user list 0x53E of the buddy
// dialog (0x116, whose own list is redrawn first) or of the chat dialog
// (0x113) made again from Users, the selection kept by name (put back
// unless `keep`), the top row kept and the counts written to control
// 0x60B. In a chat channel each row is the user's name (his team's colour
// in a quick match; the locale and ladder rank the tooltip), clan, ladder
// rung, operator or voice mark and, with a high-score record, the rank's
// digits, insignia and co-operative mark; in a game channel the lowered
// name with the seat's colour, the clan or rung, the side, the acceptance
// mark and the ping. Named by behavior.
void Refresh_Lobby_Lists(int keep, bool flag);

// (?) The channel list's order (0xB77E44): 0 as Channels lists them, 1
// reversed, 15 by ping highest first, any other by ping lowest first with
// no ping (-1) last; 2 to 13 also show the channels in two groups (see
// Channel_Hidden). Set to 0 when the sort's block cannot be had. Named by
// behavior.
extern int ChannelSortMode; // 0xB77E44

// (?) Set (a byte) when Refresh_Channel_List empties the list; no
// converted code clears it. Named by behavior.
extern bool ChannelListRefreshed; // 0xB77E74

// (?) The columns of the channel list (the owner-draw cell message 0x4A8's
// low word): the name with its player count, the game's kind (clan,
// tournament or plain), the password lock, the resource lock or open
// observer seat, and the ping. Set where the dialog is made (not
// converted). Named by behavior.
extern int ChannelNameColumn;     // 0xB77A8C
extern int ChannelKindColumn;     // 0xB778D0
extern int ChannelPasswordColumn; // 0xB778CC
extern int ChannelLockColumn;     // 0xB76AF4
extern int ChannelPingColumn;     // 0xB7643C

// (?) Whether `channel` stays out of `group` (0 or 1) of the channel list
// (a __fastcall: `channel` in ECX, `group` in EDX, the observer flags its
// ExInfo gives on the stack; ret 8). The sort modes pair up on one test:
// 2 and 3 the channel's flags bit 0x100 (a password), 4 and 5 an observer
// seat open or taken, 6 and 7 the reserved bits 0x600 (a resource lock),
// 8 and 9 a tournament, 10 and 11 the reserved bit 0x100 (a clan game) in
// an internet session (GameMode 4), 12 and 13 a tournament or a clan game
// there. From 2 to 11 the even mode shows the channels that pass the
// test in group 0 and the others in group 1, the odd mode the other way
// round; 12 and 13 are the other way round again (12 shows the ones that
// fail first). Any other mode or group: false. Named by behavior.
bool Channel_Hidden(TChannel const * channel, int group, int observerOpen, int observerTaken);

// (?) The channel list of the lobby dialog (0x113, list 0x6EE) filled
// again from Channels: nothing without the dialog or the list. The texts
// of the selected and the top items are kept (Get_List_Item_Text), the
// list's drawing held (0x49D, 1), ChannelListRefreshed set and the list
// emptied. The channels are taken in ChannelSortMode's order (a sort of
// their places by ping, CRT qsort) in two rounds: first the ones not full
// (users, the ExInfo's computers added and a taken observer seat taken
// off, below the limit, one less with an observer seat), in observer mode
// the ones with an observer seat open and not taken; then the others.
// Each round runs once, or for modes 2 to 13 twice (groups 0 and 1,
// Channel_Hidden). Internet channels with the reserved bits 0x800 or
// 0x1000 are left out. A row ("%hs %d/%d": the name, the users, the
// limit; its item data the channel's place) gets five cells (0x4A8):
// the name greyed (0x808080) when full (in observer mode: unless an
// observer seat is open); the kind's picture (wolclan.pcx with
// TXT_BATTLECLAN_GAME, woltrny.pcx with TXT_TOURNAMENT_GAME on the
// internet, else gt18.pcx); wolpriv.pcx with TXT_GAME_PASSWORD for a
// password; wolreslk.pcx (wolrslkob.pcx with an observer seat open) for a
// resource lock, else wolob.pcx with an observer seat open; the ping in
// WOL:GamePing's format ("???" as the cell's other text without a ping).
// Then the kept items found again (0x4C5): the selected one selected
// (LB_SETCURSEL, also -1), the top one at the top when found, the drawing
// let go (0x49D, 0), the list repainted and, when the dialog is on top,
// the focus to its control 0x540. Named by behavior.
void Refresh_Channel_List();

// A channel's place and ping as Refresh_Channel_List sorts them (8 bytes).
struct ChannelOrder
{
	int Index;   // +0x00
	int Latency; // +0x04
};

// (?) The channel list's qsort comparators over ChannelOrder (cdecl):
// the lower ping first with no ping (-1) after every other (0x781380),
// and mode 15's, the higher ping first (0x7813B0). Named by behavior.
int Ping_Ascending(void const * left, void const * right);
int Ping_Descending(void const * left, void const * right);

// (?) `order` filled with Channels' places and pings and sorted, the
// lower ping first when `ascending` (0x7813E0, a __fastcall: `order` in
// ECX, `ascending` in DL; no caller: Refresh_Channel_List makes the same
// table in line). `order` holds at least Channels.Count entries. Named by
// behavior.
void Sort_Channel_Order(ChannelOrder * order, bool ascending);

// (?) `user` (ECX) added to Users as UserSortMode (0xB77E48) sorts it
// (0x783070; no caller: the chat sink's handlers make the same switch in
// line): 1 Add_User_Sorted descending, 2 and 3 Add_User_By_Rung ascending
// and descending, 4 and 5 Add_User_By_Clan, any other Add_User_Sorted
// ascending. Named by behavior.
void Add_User_By_Sort_Mode(TUser const * user);

// (?) The channel left while a join is pending (0x788710, a __fastcall:
// `waitBits` in ECX, `modal` in DL; no caller, Join_Channel makes the
// same steps in line): with ChannelJoinPending set, "Leave_Channel ..."
// logged, RequestChannelLeave, WOL:LeavingChannel shown
// (Show_Wait_Message with `waitBits` and `modal`), up to 150 pumps 100 ms
// apart while the join is pending, bit 0x40 of AwaitedAnswers cleared
// (the waiting dialog 0xC4 closed when none is left) and the top dialog's
// 0x540 focused. Whether no join is pending. Named by behavior.
bool Leave_Joining_Channel(unsigned waitBits, bool modal);

// (?) The channel last asked to be joined (0xB73BE8, 0x10C bytes):
// Join_Channel copies its channel there before asking. Named by behavior.
extern TChannel JoiningChannel; // 0xB73BE8

// (?) The place in LobbyChannels of the quick lobby to join, or -1
// (`full` in CL): the lobby tried last (LobbyNumber) when it has room,
// else the first quick lobby with room (its number then LobbyNumber),
// else with `full` the least crowded of the full ones. In the World
// Domination Tour's quick lobby the territory's name (WDTMAPMD.INI of
// WDT.MIX) picks the lobbies instead and is kept in WDTTerritoryName.
// Named by behavior.
int Choose_Best_Lobby(bool full);

// (?) The waiting dialog (0xC4) told `text` (its control 0x5B2, message
// 0x4B2) with `bit` added to AwaitedAnswers, opened first when it is not
// up and `bit` is not 0; with `wait` a modal wait while answers are
// awaited (Run_Modal_Dialog with the online pump as its service, to the
// front, not shown: the dialog shows itself after WaitDialogDelay). A
// __fastcall: `bit` in ECX, `text` in EDX, `wait` on the stack. Named by
// behavior.
void Show_Wait_Message(unsigned bit, WideWstring const & text, bool wait);

// (?) `channel` joined with `key` (a __fastcall: `channel` in ECX, `key`
// in EDX, `text` by value on the stack, destroyed here; ret 4). Nothing
// (0) for the channel the player is in (Channel) or last asked to join
// (JoiningChannel), compared by name. While a join is awaited
// (ChannelJoinPending) the channel left first ("Leave_Channel ..." logged,
// Chat slot +0x24) with WOL:LeavingChannel shown (Show_Wait_Message bit
// 0x40, waiting), then up to 150 pumps of 100 ms (Sleep, WOL::Pump) for
// the answer; bit 0x40 of AwaitedAnswers cleared with the waiting dialog
// (0xC4) up, that dialog closed (0) when none is left; the focus to the
// top dialog's input (0x540) when it has one; still awaited: 1. Then
// `key` copied into the channel's key, the channel into JoiningChannel,
// `text` shown (bit 2, not waiting), "Requesting channel join" logged and
// the chat object asked (slot +0x20): its answer. Named by behavior.
int Join_Channel(TChannel * channel, Wstring const & key, WideWstring text);

// (?) The best quick lobby (Choose_Best_Lobby with `full`: the
// executable passes its CL on untouched, so `full` is the caller's CL;
// Chat_Lobby_Screen's first join leaves a flag there, the other callers
// zero it) joined with the key "zotclot9" and TXT_JOINLOB
// shown (Join_Channel; a place outside LobbyChannels joins a zeroed
// channel); on success (0) the focus to the lobby dialog's (0x113) input
// and the place answered; the channel list refreshed either way; -1 when
// none was chosen or the join failed (0x788A30, 208 bytes). Named by
// behavior.
int Join_Best_Lobby(bool full);

// (?) Refresh_Lobby_Lists(0, false): the form the dialog code keeps as a
// callback (0x785360, 9 bytes). Named by behavior.
void Refresh_Lobby_Lists_Plain();

// (?) With a chat server (Chat), the game channel's user limit sent as
// the raw message "mode #<channel> +l <n>\r\n" (RequestRawMessage), its
// ExInfo (Build_ExInfo, cut to 40 characters) set and its player count
// told (+0xFC, 1 and the count). The rows counted: below the map's
// MaxPlayers (one more in observer mode) the open and open-observer rows,
// the players and the computers; from there to row 7 the open-observer
// rows and the players. The limit is the open rows, the players and the
// host (row 0, not counted); the count adds the computers. Named by
// behavior.
void Update_Channel_Limit();

// (?) A word set to 1 by Reset_Channel_State and by the chat lobby's
// first join (Chat_Lobby_Screen, its low byte), its low byte cleared by
// the buddy list screen (Buddy_List_Screen, when going back to the chat
// lobby); Chat_Lobby_Screen reads its low byte for the first join's
// `full` (0x84A210, 1 at start). Named after its address.
extern int unknown_84A210; // 0x84A210

// (?) The channel state forgotten (0x799CD0): Channel and JoiningChannel
// zeroed (0x10C bytes each), unknown_84A210 1, the counts of
// LobbyChannels, Channels and Users 0 (their blocks kept), no join
// pending. Its caller is the online code's shutdown (0x77B2A0, not
// converted). Named by behavior.
void Reset_Channel_State();

// (?) Every dialog closed (0x799D10): while there is a top dialog
// (UI::GetTopDialog) it is closed with 0 (UI::CloseDialog). Its caller is
// the online code's shutdown (0x77B2A0). Named by behavior.
void Close_All_Dialogs();

} // namespace WOL
