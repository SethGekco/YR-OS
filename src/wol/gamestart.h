#pragma once

// The internet game's start (wave 21w, WOL pass): the host's map preview
// packet, the players moved into the session, the verification dialog and
// Start_Game_Now itself. Names by behavior unless said; the logs name
// Start_Game_Now, Negotiate_Scenario_Transfer and
// User_List_To_Session_Players.
#include <cstdint>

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
// (Seam::OwnerDraw_Mark_Dialog) and shown (SW_SHOW). 0 otherwise.
std::intptr_t Verify_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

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
// (Seam::NetShare_Download_Preview; PreviewDownloading set meanwhile), the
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

// (?) The connection paths between the players checked (0x7947B0, 996
// bytes): pending. Named by behavior (Start_Game_Now's log).
bool Verify_Connection_Paths();

// (?) The scenario agreed with the other players (0x795CD0, 2618 bytes, a
// __fastcall: `verified` in CL): 0 when it went well, 2 when the
// scenarios do not match. Pending. Named by its log.
int Negotiate_Scenario_Transfer(bool verified);

// (?) The internet game started (0x794BA0, 2684 bytes; named by its log):
// StartingGame set. With no users: GamePhase 0, the match reset, the
// network brought up again (Seam::Init_Network), the flags cleared.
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
// (Seam::NetShare_Pregame_Setup). The flags cleared last.
void Start_Game_Now();

// Not a game function: the online pump as a message box's service (the
// thunk 0x77D710, not in the ledger, jumps to Pump; NetShare's message
// box calls it while it waits).
bool Service_Pump();

} // namespace WOL
