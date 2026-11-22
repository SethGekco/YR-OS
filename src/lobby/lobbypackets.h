#pragma once

#include <cstdint>

// The LAN lobby's packet loop (wave 22a, lobby pass): the global channel's
// packets read and answered while the LAN lobby, a game's lobby or one of
// their message boxes is up, and the words of the lobby it keeps. Named by
// behavior (YRpp names none of them).

namespace NetShare {

// (?) How the LAN lobby ends (0xAC025C): 0 while it runs. The packet loop
// sets 1 when the host starts the game (commands 0x0B and 0x0E) and 2
// when this computer's game went away (the host left or refused it); the
// lobby's procedure (0x5DC350, not converted) puts the id of a pressed
// button there too (0x588, 0x5C0, 0x6CC to 0x6CE). The packet loop does
// nothing while it is not 0. Named by behavior.
extern int LobbyResult; // 0xAC025C

// (?) Set once the game the lobby set up is starting (by the lobby's
// procedure, 0x5DC350): the packet loop then leaves the options lines
// (0x17) and the players' choices (0x18) alone, and the game options'
// procedure (Options_Dialog_Proc, 0x5DF180) ignores every message. Named by behavior.
extern bool LobbyLaunched; // 0xAC0268

// (?) The rules' and the art INI's CRCs (Rules_INI_CRC, Art_INI_CRC) as
// the lobby's procedure (0x5DC350) took them when it opened: a join
// request (0x06) carrying others is refused (TXT_MISMATCH), and the join
// request this computer sends (0x5DF410) carries them. Named by behavior.
extern unsigned LobbyRulesCRC; // 0xAC026C
extern unsigned LobbyArtCRC;   // 0xAC0270

// (?) A byte the packet loop clears when this computer is taken into a
// game's lobby (0x07) and sets again when it leaves it (0x08); the
// lobby's procedure (0x5DC350) sets it as it opens. Nothing converted
// reads it. Named by behavior; 1 at start.
extern bool OutsideGameLobby; // 0x831274

// (?) The global channel's packets of the LAN lobby handled, one after
// the other, while LobbyResult is 0 (nothing at all when it is not 0 on
// entry). Each round: the idle work (Game::CallBack), then the next packet
// (IPXManagerClass::Get_Global_Message into the session's
// GlobalReceivePacket, its length, sender address and product id); none
// left ends the loop. A packet of another product than 0xAA04, or one
// Answer_Query takes, is passed over; otherwise by its command:
// 0x01 a game announced: a known game (by name, the game list from entry
//    1) has its time taken and its open flag (bit 0 of +0x2F) compared:
//    a change is kept (the address too for an open game), the game list
//    redrawn and, before a game's lobby (LobbyState below 2), told in the
//    chat output (TXT_S_FORMED_NEW_GAME, GameForming; TXT_GAME_NOW_IN_
//    PROGRESS, GameClosed). A new game is added to the game list, taken
//    out of the player list, announced the same way when it is open.
// 0x03 a player of the game this computer looks at: unless it is this
//    computer's player, already known (by address) or of another game (its
//    network text CRC at +0x37), a node (name, serial, side, colour, the
//    observer flag at +0x57) added and put in row +0x53, the sender taken
//    out of the player list, the marks reset, this computer's row enabled
//    (dialog 0xBD); PlayerJoined in a game's lobby.
// 0x04 a player present (not this one: UniqueID at +0x2F): its player list
//    entry (by address) renamed or added, its time, 0 and colour (+0x33)
//    kept at +0x34, +0x38 and +0x39; the list redrawn when it is shown.
// 0x05 asked for: this computer's presence (0x04) sent back, outside a
//    game's lobby (LobbyState neither 1 nor 2).
// 0x06 a join request (the host's side): refused with 0x08 and a reason at
//    +0x2F (0 the name is taken, 1 no room or no observer room, 2 and 3 the
//    versions do not meet, 5 no game, 6 the CRCs or build differ, 7 the
//    serial is in use) or taken: the version clipped (GameVersion), the
//    protocol chosen, a node made (side through the game mode's slots 7
//    and 10, colour unless taken, an observer for +0x57 1), placed in a
//    row, the marks reset; the answer 0x07 (side, colour, row and the
//    observer row), PlayerJoined, the most players from the mode's slot
//    38, the game options and the rows' text (0x16) sent, the mode's slot
//    37 run. A repeated request of a player already in is not answered.
// 0x07 taken into the host's game: the host's name kept as the network
//    text, the side and colour asked for, the host's address as the
//    router, LobbyState 2; the nodes made again (this computer's player
//    first), the lobby dialog closed and the game's lobby (0xBD) opened.
// 0x08 refused or the game gone: TXT_REQUEST_DENIED and the reason's box
//    (Message_Box with this loop as its service); in a game's lobby the
//    game is left first (0x0A to every node and broadcast).
// 0x0A a player or game gone: its game list entry, node and player list
//    entry removed (the game selected dropped with its nodes, the lobby
//    left), the row freed, PlayerLeft; the mode's slot 36 run.
// 0x0B, 0x0E the host starts the game (in a game's lobby only): MaxAhead
//    from +0x2F, the host's address as the router, MPlayerCount, LobbyState
//    3 or 4, LobbyResult 1: the loop ends.
// 0x0C a chat line, "[name] text", in the sender's colour (in a game's
//    lobby only from the same game: Game::NetworkText's CRC at +0x114).
// 0x16 the rows' text (Apply_Rows_Text), 0x17 an options line
//    (Decode_Game_Options), 0x18 a player's choices (country, colour,
//    start and team, a comma list at +0x30), 0x19 the preview download
//    (dialog 0xBD on top), 0x1B the preview sent (dialog 0xBC on top),
//    0x28 the host asks for acceptance.
// Any other command is passed over. The round ends early once LobbyResult
// is not 0. After the loop the player list is refreshed (Refresh_Player_
// List(true)) when a command asked for it and the game list (Refresh_
// Game_List) when a game came, changed or went. The details are at each
// command's code.
void Process_Lobby_Packets();

// (?) The lobby's idle work while one of its message boxes is up (0x5DAF20,
// not in the ledger; read from the disassembly): Game::CallBack and the
// packet loop, then false (the box stays). Named by behavior.
bool Lobby_Packets_Service();

// (?) The procedure of the game lobby's dialog of a guest (0xBD; 0x5E1CA0,
// about 1.7 KB, not in the ledger; wave 22b, lobby/lobbyguest.cpp): the
// packet loop opens the dialog with it. WM_DESTROY the progress window
// cleared and the map's preview deleted; WM_PAINT the owner-draw paint,
// the preview's start points, the progress window and the pending
// fade-out; WM_ERASEBKGND and WM_DRAWITEM 1; WM_NCHITTEST the tooltip
// (0x695) given the text of the control under the mouse (its string
// table label); WM_COMMAND: IDCANCEL leaves the lobby (LobbyResult 2)
// unless it was launched, the chat box (0x540) fits its text and sends an
// entered line (0x501), the accept button (0x59F) marks this computer's
// player, sends "A1" and disables the own row and the button, and a row
// combo's change (CBN_SELCHANGE) is handled and sent to the host
// privately as "Rside,colour,start,team"; 0x497 the dialog set up (the
// combos filled, the own row usable, the accept button off, the options
// shown, no scenario, 8 players at most); 0x4E9 a combo item's tooltip
// text (a row's player, a side's or a colour's name); 0x4EC the
// transition completed. Everything else 0. Named by behavior.
std::intptr_t Guest_Lobby_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

} // namespace NetShare
