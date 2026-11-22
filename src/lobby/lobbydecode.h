#pragma once

// The lobby's decoder of the option lines the other players send (wave
// 22a, lobby pass): the netshare.cpp function that reads them and the
// copies of the options it compares against. Named by behavior (YRpp
// names none of them).

namespace NetShare {

// (?) The game options as the decoder last applied them, compared with the
// new ones after each options line (a difference withdraws this player's
// acceptance) and taken again at its end: the game speed (0x8316EC), money
// (0x8316F0) and unit count (0x8316F4), all -1 at start, the campaign
// difficulty (0x8316F8, 1 at start) and the short game, super weapons,
// build off ally, MCV redeploy and crates switches (the bytes 0xAC11C3 to
// 0xAC11C7). Named by behavior.
extern int LastGameSpeed;      // 0x8316EC
extern int LastMoney;          // 0x8316F0
extern int LastUnitCount;      // 0x8316F4
extern int LastCampDifficulty; // 0x8316F8
extern bool LastShortGame;     // 0xAC11C3
extern bool LastSWAllowed;     // 0xAC11C4
extern bool LastBuildOffAlly;  // 0xAC11C5
extern bool LastMCVRedeploy;   // 0xAC11C6
extern bool LastCrates;        // 0xAC11C7

// (?) While not 0, TXT_COLOR_IN_USE is not shown when an options line gives
// this player (SessionClass::Handle) another colour (0xAC1178, a word): the
// decoder sets it before each player's entry, so the message never shows,
// and clears it after an entry of this player's; the online code (0x7A7110,
// not converted) sets it too. Named by behavior.
extern int QuietColorInUse; // 0xAC1178

// (?) A line of the lobby's game options from the player named `sender`
// (EDX; `text` in ECX, a __fastcall) decoded. The text is copied first
// (_strdup) and the copy cut with strtok. By its first character:
// 'Z' (any game mode): "Z1<state><name>" each row whose node is `sender`
//   registers the connection state from `sender` to <name> (WOL 0x793930);
//   "Z2<port>" the port `sender` asks for (0x793A10); "Z3" when this player
//   is not the channel's host, TXT_NAT_NO_PREVIEW shown on the Internet
//   lobby (0xC9: control 0x71F shown with the text, 0x468 hidden).
// Every other line is dropped in an Internet game (GameMode 4) while the
// chat is muted or the game channel's phase is not 0. Then:
// 'W' the random map's start: Width, Height, StartX, StartY,
//   NumberStartingPoints and eight starting points with their home cells
//   put into the scenario (only when the last of the 45 numbers is there),
//   the Internet lobby (or the LAN guest's, 0xBD) repainted;
// 'O' the observer row ('8' for none, else the digit) and its node's code
//   or name: a changed row is shown and its node put in, with the observer
//   or the player combos; then a row not this player's disabled;
// 'A' `sender`'s accept mark set (Set_Accepted, or the WOL list's);
// 'C' the co-operative campaign: "C0" a mode number, two values, eight
//   score numbers, up to ten map numbers and two words handed to every
//   game mode (slot 22, then on success slot 23); "C<digit>" the rest of
//   the line handed to every mode (slot 29);
// 'L' the host's rows text (Apply_Rows_Text); on the Internet lobby this
//   player's row found again (none: the channel is full, 0x791AA0) and,
//   when it moved, its combos made again and the rows enabled anew;
// 'G' the host asks for acceptance (the lobby's +0x2878 set);
// 'K' `sender`'s map status (K0 none, K1 has it, K2 transferring);
// 'P' "P??<name>,<ping>,..." the players' pings (Internet games only).
// Any other line is the full options line (NetShare::LAN_Options_Text's
// and WOL::Options_Text's format): the seed, speeds, money, units, the
// switches, the mode, the campaign difficulty, the map's description, most
// players, the flag that a missing map cannot be sent (+0x8D0), its size,
// file name and digest; then each player's name, country, colour, start,
// team and three hex words up to "@", then the eight computer slots. A new
// scenario is looked up among the session's maps (name, size and digest)
// and HaveScenario, the accept button and the answer K0, K1 or K2 follow;
// the preview is fetched again. Changed options or scenario withdraw this
// player's acceptance. Answers whether the scenario is not the one this
// computer had (most players, the +0x8D0 flag, size, file name, digest or
// mode changed, or no map description yet); false for every other kind of
// line and for an options line cut short before the campaign difficulty.
bool Decode_Game_Options(char const * text, char const * sender);

} // namespace NetShare
