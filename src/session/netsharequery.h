#pragma once

struct GlobalPacketType;
class IPXAddressClass;

// The network dialogs' answers to the global channel's queries (wave 20b,
// middle range); the executable keeps them with the lobby's code
// (netdlg2.cpp). Named by behavior.
namespace NetShare {

// (?) The game's serial number, 22 digits (0x5DC170 reads it from the
// registry's Serial value when the lobby opens; "0000000000000000000000"
// when there is none), sent with the answer to a join query. Named by
// behavior.
extern char Serial[23]; // 0xABFF7C

// (?) How far the lobby dialog has got (its procedure 0x5DC350 sets 0, 1
// and 2); join queries are answered from 2 on. Named by behavior.
extern int LobbyState; // 0xAC0264

// (?) A global channel packet answered when it is a query of the network
// dialogs (a __fastcall: the packet in ECX, its sender in EDX): true when
// it was one and the caller is to pass it over. Command 0 (a game query,
// while the session's +0x23D4 is clear) is answered, when this computer
// has a network text (the game's name, Game::NetworkText), with command 1
// carrying that name and the lobby flag (SessionClass::InLobby, bit 0 of
// the dword at +0x2F); in the lobby only when the player's handle is that
// name, outside it when the handle is that name or a scenario has started.
// Command 2 (a join query) naming that game, with a network text, the
// session's +0x23D4 clear and LobbyState 2 or more, is answered with
// command 3: the player's handle (+0x04), Serial (+0x18), chosen side
// (+0x2F) and colour (+0x33), the network text's CRC (+0x37), the
// player's row (+0x53) and whether that row is the observers' (+0x57,
// cleared when the first node is not an observer); sent only when there
// are nodes. When the query came from the first node's name the game
// options are sent (Send_Game_Options(true, true)) and the game mode's
// slot 24 run. Any other packet: false. Every answer is 0x1C7 bytes, zero
// but for these fields, sent to `address` asking for an acknowledgement.
// CampaignScoreClass::Show (0x46FC00) asks it for every packet of product
// 0xAA04; Game::Service_Global_Channel (0x48D1E0) for every packet of that
// product whose command it does not handle itself.
bool Answer_Query(GlobalPacketType * packet, IPXAddressClass * address);

// (?) The lobby's game options sent when they changed (0x5E32D0, 715
// bytes, a __fastcall: `force` in CL, `now` in DL): pending. Named by
// behavior.
void Send_Game_Options(bool force, bool now);

} // namespace NetShare
