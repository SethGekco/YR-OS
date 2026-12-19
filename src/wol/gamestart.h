#pragma once

// The internet game's start (wave 21w, WOL pass): the host's map preview
// packet, the players moved into the session, the verification dialog and
// Start_Game_Now itself. Names by behavior unless said; the logs name
// Start_Game_Now, Negotiate_Scenario_Transfer and
// User_List_To_Session_Players.
#include "platform/systemcall.h"
#include <cstdint>

class Wstring;

namespace WOL {

// (?) Which nodes the verification reached (0xB75F54, a byte each): the
// dialog's start message clears them, Mark_Node_Connected sets one.
extern unsigned char NodeConnected[8]; // 0xB75F54

// (?) The verification dialog's check box of each node (0x84A1F0).
extern int const NodeCheckIds[8]; // 0x84A1F0

// (?) Node `node` (ECX; 0 to NodeNameType::Array.Count - 1, else nothing)
// marked reached: with the verification dialog (template 0x130) open, its
// byte in NodeConnected set, its check box checked (BM_SETCHECK 1) and
// the dialog repainted (PostMessage WM_PAINT). Named by behavior.
void Mark_Node_Connected(int node);

// (?) The verification dialog's procedure (0x793280, not in the ledger:
// converted without a marker). Messages: WM_PAINT (OwnerDraw::Paint,
// ValidateRect: 0), WM_ERASEBKGND (1), WM_DRAWITEM (OwnerDraw::DrawItem:
// 1), WM_COMMAND from a node's check box (each but 0x763) keeps it in the
// state of its byte (quirk: the byte at 0xB757EB + id, NodeConnected only
// for 0x769; see the body), WM_CTLCOLOR* (the black brush) and the start
// message 0x497: NodeConnected cleared (two words), the check boxes of
// missing nodes destroyed, each node's name to its box (0x4B2) and the
// box unchecked, 0x4A9 (1) to the dialog, the dialog marked
// (OwnerDraw::MarkDialog) and shown (SW_SHOW). 0 otherwise.
std::intptr_t OPENYR_CALLBACK Verify_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The players of the channel moved into the session (0x792F10; ECX, a
// copy of the first user, is not read): SessionClass MPlayerCount 1, then
// for each user the node of his name gets his squad (NodeNameType Clan)
// when it is a player's; each other user (_stricmp against the player's
// nickname) becomes the next player: the host (flags bit 0) gives the
// route server's address (RouterAddress, port 0) from his node, and his
// average ping (NetUtil GetAvgPing; negative: 0) goes into PingTimes at
// MPlayerCount, which then counts him. Then the network interface forgets
// its broadcast addresses (slot 12) and is given each other node's
// address (slot 11, port 0). Named by behavior (its log says
// User_List_To_Session_Players).
void User_List_To_Session_Players();

// (?) The host's map preview packet looked for (0x796710): only in a
// channel of at least two users with a host (flags bit 0) that is not this
// player (else false; no host: on), while GamePhase is 0 and a global
// packet waits. The game's callback runs, the first waiting packet is
// peeked (0x1C7 bytes): a preview (command 0x19) shows control 0x468 of
// dialog 0xC9, moves the users into the session
// (User_List_To_Session_Players) and takes the packet; when it is a
// preview from the route server's node (product 0xAA04) named by the host,
// the timing goes to 50 / -1 / 5000 (global), the preview downloads
// (NetShare::Download_Preview; PreviewDownloading set meanwhile), the
// timing goes back to 30 / -1 / 600: true. False otherwise. Named by
// behavior.
bool Check_Preview_Mode();

// (?) The connections the start could not make told on the chat output
// (0x793490): with a host user, each node's ConnectResults entry: 0
// TXT_TALK_REPORTED_PROBLEM, 1 TXT_TALK_LOCAL_PROBLEM (both with the
// node's name), 2 TXT_TALK_FORWARDER_PROBLEM_GUES for the host's node,
// else TXT_TALK_FORWARDER_PROBLEM_HOST with the node's name, 3
// TXT_TALK_HOST_ABORTED; without any of them TXT_FAILED_TO_TALK. Colour -1
// each, the formatted text used as the format again. Named by behavior.
void Report_Connection_Failures();

// (?) The connection paths between the players checked (0x7947B0): the
// keepalives and the session's eight pair words (+0x2F4C) cleared,
// ChatHeld 0; false at once without connection pairs (+0x2E14). The ports
// allocated (SessionClass::Allocate_Ports 0x69BD60); this player's box on the
// verification dialog (0x130) ticked. Then each pair (+0x2A14, two rows;
// results +0x2C14, two words): a pair with this player (by nickname,
// without case) marks its own result 0x0B and talks to the other row
// (Start_Talking_To, with the larger firewall retries; false when it
// fails); any other pair is waited for (Sleep 5, the online pump and the
// keepalives each round) until both results are 0x0B or 0, 960 ticks, 840
// again whenever a side reports a later try (1 to 10). Each pair must end
// with both results 0x0B, else false. True. Named by behavior (Start_Game_Now's
// log).
bool Verify_Connection_Paths();

// (?) The keepalives (0x793BB0): each of the Keepalive_Count entries whose
// session countdown (+0x2F8C, 0xC apart) ran out sends NET_PING (0x0D,
// this player's nickname, 0x2F bytes, no acknowledgement) to the player of
// its row (Keepalive_Rows) and restarts the countdown at 1,200 ticks.
// Named by behavior (its log).
void Send_Keepalives();

// (?) The connection to the player of lobby row `other` set up (0x793D20,
// 2,699 bytes, a __fastcall: `other` in ECX, the result slot of the other
// side (+0x2C14 index) in EDX, `retries` on the stack; wave 22u). The
// row's node (the last of its name) found, or "Z10" sent with the public
// game options and false. Port mangling is off behind the same NAT
// (SameNatNames) or when both firewalls are of no kind or of the plain kind
// (bit 0). Each try: the keepalives sent; without mangling the other
// side's send port (+0x2E18) is its node's port (+0x307A); with it, this
// side's port (an earlier connection's to the same address unless the
// firewall has a port delta, bit 0x40, else Next_Mangled_Port of its own)
// is told privately as "Z4<port>" to the listed users of that name. Then
// the other side's port is awaited (360 ticks, 240 from the second try);
// once known both nodes take it and NET_PORT_PROBE (0x29) is sent every 30
// ticks until the other's probe arrives (product 0xAA04, the same node and
// name: "Z1;<name>" sent, the dialog box ticked, a keepalive set up, the
// pair word set), the other side's result (`slot`) is 0x0B, it reports a
// later try (results 1 to 10), or 360 ticks pass. True once the probe got
// through and the result is 0x0B; after `retries` tries what was got;
// otherwise "Z1<'1' + try><name>" announces the next. Named after
// Verify_Connection_Paths' log.
bool Start_Talking_To(int other, int slot, int retries);

// (?) Whether this player is the game channel's host (0x7930A0): the
// first user with flags bit 0 (First_Flagged_User, inline) found and its
// name this player's nickname, without case. The lobby's option decoder
// (0x5E3D10) asks it for "Z3". Named by behavior.
bool Is_Channel_Host();

// (?) The connection pairs built into `pairs` (0x7937B0, a thiscall with
// `pairs` in ECX; its caller 0x7A7B60 passes the session's +0x2A14): the
// rows of the players (NetShare::IsPlayerNode) taken in order, bubble
// sorted by their firewall's reach cost (FirewallHelperClass::Reach_Cost),
// the larger first, then every two of the first node-count rows paired in
// order, two words a pair; the number of pairs. The sort and the pairing
// count by NodeNameType::Array's count, not by the players found (the
// eight words start zeroed). Logs the order and the pairs. Named by
// behavior.
int Build_Connection_Pairs(int * pairs);

// (?) A connection state reported by the player `from` about `to`
// (0x793930, a __fastcall: `from` in ECX, `to` in EDX, `state` on the
// stack): the last rows of the two names (without case) found, then the
// first pair of those rows gets `state` as the result of the side of
// `from` (the pair's first result when `from` is its first row, else the
// second); nothing when no pair matches. The lobby's option decoder
// (0x5E3D10, "Z1") calls it. Named by behavior (its log).
void Register_Connection_State(char const * from, char const * to, int state);

// (?) The port to send to the player `name` (0x793A10, a __fastcall:
// `name` in ECX, `port` in DX): the first row of that name (without
// case) gets it in the session's word per row at +0x2E18 (0xA8E050);
// nothing for an unknown name. The lobby's option decoder (0x5E3D10,
// "Z2") calls it. Named by behavior (its log).
void Set_Player_Send_Port(char const * name, unsigned short port);

// Not game functions: the word of row `row` at the session's +0x2E18
// (SessionClass::SendPorts, 0xA8E050).
unsigned short Row_Send_Port(int row);
void Set_Row_Send_Port(int row, unsigned short port);

// Not game functions: the session words the connection set-up keeps (wave
// 22u declared them): the eight pair words +0x2F4C (0xA8E184), the
// keepalives' rows +0x2F6C (0xA8E1A4, eight) and their count +0x2FEC
// (0xA8E224).
int * Session_Pair_Words();
int * Keepalive_Rows();
int & Keepalive_Count();

// (?) The scenario agreed with the other players (0x795CD0, 2618 bytes, a
// __fastcall: `verified` in CL), with the global channel's routing off.
// The host (the first flagged user is this player) waits for each other
// node's REQ_SCENARIO, READY_TO_GO, DONT_GO or NO_SCENARIO, sends the
// scenario to those that asked, then GO or DONT_GO to every node. A
// player finds the scenario (or fetches it from the host), answers
// READY_TO_GO, DONT_GO or NO_SCENARIO, and waits for the host's GO. 0 when
// it went well, 2 when a scenario was missing or did not travel, 1 for any
// other failure. Named by its log.
int Negotiate_Scenario_Transfer(bool verified);

// (?) The internet game started (0x794BA0, 2684 bytes; named by its log):
// StartingGame set. With no users: GamePhase 0, the match reset, the
// network brought up again (NetShare::Init_Network), the flags cleared.
// Otherwise the interface's buffers discarded, ConnectResults -1, the
// verification dialog (template 0x130) opened, the game's callback run
// 100 times, old global packets dropped (300), the paths verified and the
// scenario negotiated; a failure reports itself (TXT_SCENARIOS_DO_NOT_MATCH
// in a message box for result 2), closes the dialog, resets the match,
// reports the connections, brings the network up again, signals EV_EXIT,
// leaves the channel and sets the away state (TXT_AWAY_QUICKMATCH in a
// quick match, else cleared). Success: missing ports become 1234, this
// player's port the host's, the dialog closed, the timing from the game
// speed and the worst ping (the session's MaxAhead, FrameSendRate,
// PrecalcMaxAhead, PrecalcDesiredFrameRate, LatencyFudge), the statistics
// cleared, the squads written (Squad1, Squad2), EV_STARTGAME signalled,
// the match reset, the channel left and the pregame setup run
// (NetShare::Pregame_Setup). The flags cleared last.
void Start_Game_Now();

// Not a game function: the online pump as a message box's service (the
// thunk 0x77D710, not in the ledger, jumps to Pump; NetShare's message
// box calls it while it waits).
bool Service_Pump();

// ---- Wave 25b: out-of-line copies no caller reaches (wol/gamestart.cpp).

// (?) Whether the first operator in Users (First_Flagged_User) is the
// user `name` (0x793120, a __fastcall on the Wstring; Is_Channel_Host with
// a name of its own). Named by behavior.
bool Is_User_Channel_Host(Wstring const & name);

// (?) The verification dialog (0x130, Verify_Dialog_Proc) opened and,
// when it opened, registered (0x793250). Named by behavior.
void Open_Verify_Dialog();

// (?) ConnectResults[`node`] lowered to `value` when it is below its
// limit, for a node below NodeNameType::Array.Count (0x793460, a
// __fastcall: `node` in ECX, `value` in EDX; a negative node passes the
// test, as the executable's). Named by behavior.
void Lower_Node_Connect_Result(int node, int value);

// (?) "Z4" and `port` (decimal) sent privately to every user in Users
// named `name` (0x793A70, a __fastcall: `name` in ECX, `port` in DX;
// RequestPrivateGameOptions, logged first). Named by behavior.
void Send_Port_To_User(char const * name, unsigned short port);

// (?) "Z1", the digit '0' + `result` and `name` (nothing for null) sent as
// the public game options (0x793B30, a __fastcall: `result` in CL, `name`
// in EDX). Named by behavior.
void Send_Result_Text(int result, char const * name);

// (?) The keepalive row `row` added (0x793CD0, a __fastcall on the row):
// the next of Keepalive_Rows set (unchecked), its countdown started at
// 1,200 ticks (0x4B0), Keepalive_Count one more. Named by behavior.
void Add_Keepalive(int row);


// (?) The connections dialog (0x130, UI::FindDialog) ended with 0 when it
// is open (0x793440, no caller; the game start closes it in line). Named
// by behavior.
void Close_Verify_Dialog();

// (?) The port a peer behind a port-mangling firewall is reached on
// (0x793710, a __fastcall: `sendPort` in ECX, `mangledPort` in EDX, two
// stack words of which only the second, `portSpread`, is read; no caller):
// for a spread of 1 the sum of the two ports, 2 the mangled port plus
// twice the send port, above 1 the mangled port plus the send port's half
// (toward zero) times the spread plus its C remainder by 2, -100 the
// mangled port plus 100 times the send port, below 0 that remainder less
// the half times the spread plus the mangled port, 0 the sum (32-bit
// arithmetic, wrapping). Logged as "Get_Port_Blitz_Port_Number - send port
// = %d, mangled_port = %d, port_spread = %d, port = %d"; the low 16 bits
// answered, 0x400 for any below 0x400. Its name from that log line.
unsigned short Get_Port_Blitz_Port_Number(int sendPort, int mangledPort, int unused, int portSpread);


// (?) The developer game start's test nodes (0x796DE0, 0x796ED0, 0x796FC0;
// their only caller is Start_Developer_Game, 0x7970D0). Each appends a node to
// NodeNameType::Array (Clan -1, network 0, port 0) and sets the next of
// PingTimes to 100, one player more (MPlayerCount): "Ol Cruddy" at
// 10.2.81.82 (Country 0, Color 3), "Potato" at 10.2.20.97 (0, 0),
// "PotatoToo" at 10.2.80.250 (1, 2), whose address also becomes the
// session's RouterAddress. Named by their nodes.
void Add_Ol_Cruddy_Node();
void Add_Potato_Node();
void Add_PotatoToo_Node();

// (?) The developer game start (0x7970D0, no caller: a start for the test
// machines named STEVE-T3 and STEVE-T2 without the chat server). WOLGameID
// and Tournament 0, ResultsSKU ProductSKU, PlayerName the nick; the nodes
// emptied (NetShare::DeleteNodes) and the three test nodes appended
// (GetComputerNameA: STEVE-T3 PotatoToo, Ol Cruddy, Potato; STEVE-T2
// Potato, Ol Cruddy, PotatoToo; any other Ol Cruddy, Potato, PotatoToo);
// the Winsock interface's broadcast addresses forgotten (slot 12) and
// "xxx.xxx.xxx.xxx" port 0 added (slot 11) once per node after the first;
// GamePhase 2; the host PotatoToo (MasterPlayerName, MasterPlayerID -1);
// side 0, seed 1, tech level 10, 10 units, 10000 credits, no fog, bridges,
// crates, MCV redeploy, allies, no truce, bases, no capture the flag, no
// computer players, short game, super weapons, no building off allies,
// multi-engineer, scenario 1 chosen (NetShare::Choose_Scenario), game
// speed 2 (also the options' and, after the scenario's TechLevel is set to
// the scenario index, the timing switch's: MaxAhead 30, frame rate 30,
// FrameSendRate 5). PrecalcMaxAhead 0; the frame rate 0 unless STEVE-T3 or
// when the worst node ping is 0 or 1000 ("Ping times not available");
// otherwise the timing set from the worst ping as Start_Game_Now does
// (signed here) and, on STEVE-T3, the secondary timing (5, -1, 0x78) and
// PrecalcMaxAhead from LatencyFudge. Then MaxMaxAhead, the statistics
// cleared, the route server port 1237, the options' game speed, frame 0,
// the squads emptied and NetShare::Pregame_Setup. Named by behavior.
void Start_Developer_Game();

} // namespace WOL
