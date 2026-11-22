#pragma once

// The internet lobby's player rows as the game options decoder and the
// accept button change them (wave 22w, WOL pass; the callers are the
// lobby pass's NetShare::Decode_Game_Options 0x5E3D10 and
// NetShare::Withdraw_Accept 0x5E3AB0).

class Wstring;

namespace WOL {

// (?) The player named `name` marked as having accepted the game options
// or not (a __fastcall: `name` in ECX, `accepted` in EDX); this player
// (InitialValues::g_b73e40) for an empty name:
//  - this player withdrawing (`accepted` 0): the guest's setup dialog's
//    (0xC9) own row enabled again (NetShare::EnableOwnRow with true);
//  - the first user of the name (Users, _strcmpi): his seat's Accepted
//    set and the lobby's lists refreshed (Refresh_Lobby_Lists 0, false);
//  - the first node of the name (NodeNameType::Array, the names narrowed
//    and compared lower-cased): its +0x77 mark set; when this player hosts
//    (HostingGame 1) a quick match (the session's unknown_0C 1, 2 or 3)
//    of two users and the node is the second, the game's start asked for
//    once (GameStartSent): the users as a linked list (the last first) to
//    Chat's RequestGameStart, the match state 9 with 90 seconds from now
//    (MatchResult 0). The lists refreshed again.
// Named by behavior.
void Set_User_Accepted(Wstring const * name, int accepted);

// (?) The row of the player named `name` (the eight PlayerRowNodes, the
// names narrowed and compared lower-cased) given the options a game
// options line sent (a __fastcall: `name` in ECX, `country` in EDX;
// `color`, `start` and `team` on the stack, ret 0xC): false without such
// a row. The node's start and team set when they differ; its country
// too, the row's controls in the setup dialog (0xC2, else 0xC9) switched
// between an observer's (the country -3: the observer combo, random start
// and colour, no team, name combo message 0x4F1 with 1, colour 8) and a
// player's (when it was an observer: the side, start, colour and team
// combos, 0x4F1 with 0, colour -2), and an observer node's +0x6B set to
// -1. Answers whether the start, team or country changed. The colour set
// when it differs (not counted as a change), this player's colour kept in
// the session (+0x15C) when the row is his; the lobby's lists refreshed
// (Refresh_Lobby_Lists 0, false). The LAN lobby's twin is
// NetShare::Set_Row_Options (0x5E7BF0's family, netsharerows.cpp). Named
// by behavior.
bool Apply_Player_Options(Wstring const * name, int country, int color, int start, int team);

} // namespace WOL
