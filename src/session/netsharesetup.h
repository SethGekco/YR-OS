#pragma once

// The network's set-up for a game started from the lobbies (wave 21b,
// middle range): the internet game's network brought up again and the
// pregame set-up both lobbies end with. Named by behavior.
namespace NetShare {

// (?) The network brought up again for the internet game (0x52F3F0, 539
// bytes; "About to initialise the network code", compiled out): the old
// interface (WinsockInterfaceClass::Instance) deleted, every house type
// read again from the rules (HouseTypeClass slot 25, LoadFromINI with
// CCINIClass::INI_Rules), a new UDPInterfaceClass made (when the deletion
// left none; null when the allocation fails), CommProtocol 2, the socket
// opened on port 0 (slot 15), the IPX manager's timing set (retries every
// 30 ticks, without a limit, a 600-tick time-out, the global channel's),
// the network set up (Game::Network::Init) and the interface listening
// (slot 7). Then the session's route-server state cleared: Ports, the
// flags at +0x306C and +0x3078, RouteServer::OwnPort's low word, the words
// at +0x306E and +0x308C, +0x3094 and +0x30A8 -1, RouteResponse 20, the
// tables at +0x2A14 (0) and +0x2C14 (-1), +0x2E14, SendPorts and +0x2FF8.
// The port base (+0x2FF0) becomes the fixed one (+0x2FF4) when there is
// one; else, while +0x3018 is set, it moves seven on (back to 1250 at 1950
// or more) and +0x3018 is cleared. RA2MD.INI's [MultiPlayer] PortBase and
// PortPool (FirewallHelperClass::PortPool) are written, the route
// server's records cleared (OwnerTalkClass::Reset) and InLobby set. Game::
// Network::Init's answer. Named by behavior.
bool Init_Network();

// (?) The pregame set-up (0x5E7460, 126 bytes; "Pregame setup for %d
// players.", compiled out): the scenario's TechLevel (+0x1254) takes the
// session's ScenarioIndex, the frame is 0, MPlayerCount the lobby's node
// count, the game's speed (GameOptionsClass::GameSpeed) the session's,
// CommProtocol 2; EventClass::SpecialFlags gets bit 15 from
// BridgeDestruction and bit 11 from HarvesterTruce (their low bits) and
// bits 6 and 7 set, the rest kept, then ScenarioFlags::Nothing (a tail
// call). Named by behavior.
void Pregame_Setup();

} // namespace NetShare
