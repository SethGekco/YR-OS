#pragma once

#include "platform/systemcall.h"
#include "runtime/structures.h"
#include "runtime/timer.h"

#include <cstdint>

struct GlobalPacketType;

// (?) The network side of the event queue (the executable's Queue.CPP, by
// the path its message boxes name): the packets of this computer's events
// sent to the other players and the per-player records the wait for them
// keeps. Game::Process_Network_Events (game/mainloop.cpp) runs it each
// frame. Wave 19a (network pass). Named by behavior.
namespace NetQueue {

// (?) One other player's record (0x18 bytes; seven at 0xAFA358, by
// connection slot), kept by Wait_For_Players and the packet code (not
// converted) and reset with the queue. Fields after their offsets where
// nothing converted reads them. Named by behavior.
struct PlayerTiming
{
	int unknown_00 = 0;    // +0x00  -1 when the queue starts over, 0 after a wait that ended well
	int unknown_04 = 0;    // +0x04  0 when the queue starts over
	int unknown_08 = 0;    // +0x08  0 when the queue starts over
	int RoundTrip = 0;     // +0x0C  (?) the system clock's ticks a FrameSync took to come back (0x64A0C0)
	unsigned Response = 0; // +0x10  (?) the player's response time: 20 when the queue starts over
	unsigned LastTime = 0; // +0x14  (?) timeGetTime() when the player was last heard (0x646DF0); 0 when the queue starts over

	// (?) The record's constructor (0x646D00, a __thiscall; the
	// initializers of Timings and WaitTimings have it in line):
	// unknown_00 -1, the other five 0. Named by behavior.
	void Construct();
};
static_assert(sizeof(PlayerTiming) == 0x18);

// The seven records (the player at this computer has none).
extern PlayerTiming Timings[7]; // 0xAFA358

// (?) "my sent": the commands this computer has sent since the queue
// started over (the low word of the dword at 0xAFA400; nothing converted
// reads the high word). Send_Packets' count is added (wrapping at 16 bits).
extern unsigned short MySent; // 0xAFA400

// (?) The countdown before which the FrameInfo events' check values are
// not compared (Process_Network_Events' static local: StartTime the frame
// the queue started over, TimeLeft that frame plus 256, quirk kept; its
// Clock word gets a stack word, no data). EventClass::Execute_DoList reads
// it.
extern CDTimerClass CrcWait; // 0xAFA450

// (?) Whether CrcWait was made (bit 0 of the static locals' guard word
// 0xAFA268): the first call sets StartTime to the frame and TimeLeft to 0
// and registers its destructor (atexit 0x648340, nothing to undo here).
extern bool CrcWaitMade;

// (?) The value this computer's FrameSync packets carry (+0x07) and the
// others' must match (0x64A0C0): when the queue starts over for a game
// being loaded (SessionClass::LoadGame) the frame's check value, or 0 when
// SaveGame is set as well; 0x686B20 clears it as a scenario starts. Named
// by behavior.
extern unsigned SyncKey; // 0xA8E7A8

// (?) The sending side's MegaMission run cache (Run_Cache): per slot the
// frame it was last saved (0 for a free slot), the orders of its run and
// the five-byte Whoms of the run (the first order's, then the others').
// The receiving side's counts are EventClass::MegaMissionTargetNum. The
// frames and counts are 0 when the queue starts over.
extern int RunFrames[8];                     // 0xAFA42C
extern int RunCounts[8];                     // 0xAFA338
extern unsigned char RunCache[8][0x280];     // 0xAC5230

// (?) The data bytes each kind of event carries after its header of
// seven (the table at 0x8208EC, by EventType; read from the executable's
// data). Named by behavior.
extern unsigned char const EventSizes[47];

// (?) The wait's stall bookkeeping (0x64AE50): two stall counters, their
// once-per-wait marks and the flag set when either passed its limit; 0
// when the queue starts over. Named after their addresses.
extern int unknown_B04884;  // 0xB04884
extern int unknown_B04888;  // 0xB04888
extern bool unknown_B0488C; // 0xB0488C
extern bool unknown_B0488D; // 0xB0488D
extern bool unknown_B04878; // 0xB04878

// (?) The waits of a game mode (the table at 0x837340, 16 bytes a mode,
// GameMode 0 .. 5): the FrameSync interval, the timeout, the timeout of a
// wait between frames and the time before the abort box (system clock
// ticks). Named by behavior.
struct WaitTimes
{
	int SyncInterval; // +0x00
	int Timeout;      // +0x04
	int FrameTimeout; // +0x08
	int AbortDelay;   // +0x0C
};
// In the executable's .data (writable): tests shorten a mode's waits.
extern WaitTimes Waits[6]; // 0x837340

// Not game functions: the slots of the connection manager the code is
// handed (the executable calls through its table). Neither manager is
// polymorphic here; the call goes to IPXManagerClass::Instance when that is
// the object, else to NullModemClass::Instance.
void Manager_Service(void * manager);                                                 // slot 1
int Manager_Send(void * manager, void const * buf, int buflen, int ack_req, int id);  // slot 2
int Manager_Get_Private_Message(void * manager, void * buf, int * buflen, int * id);  // slot 3
int Manager_Num_Connections(void * manager);                                          // slot 4
int Manager_Connection_ID(void * manager, int index);                                 // slot 5
int Manager_Connection_Index(void * manager, int id);                                 // slot 6
void Manager_Reset_Response_Time(void * manager, bool reset);                         // slot 11
unsigned Manager_Response_Time(void * manager);                                       // slot 12
void Manager_Set_Timing(void * manager, int retrydelta, int maxretries, int timeout, bool global); // slot 13

// (?) A FrameSync event sent to every player (a __fastcall: the manager
// in ECX, `mySent` in EDX): an event of kind FrameSync (0x6F bytes, zero
// but for its fields) whose Frame is the frame MaxAhead on (under
// CommProtocol 2 rounded up to a multiple of FrameSendRate, unsigned), the
// player's house index, SyncKey at +0x07, `mySent` (a word) at +0x0B and
// MaxAhead (a byte) at +0x0D; its first 14 bytes through the manager's
// slot 2 (no acknowledgement, every player: id -1). FrameSyncCount one
// more. Named by behavior.
void Send_FrameSync(void * manager, int mySent);

// (?) The events of OutList sent (__fastcall: the manager in ECX, the
// packet buffer in EDX; then `maxlen`, `maxAhead` and `mySent`, the
// callee pops them): the count of commands added. Named by behavior; see
// netqueue.cpp.
int Send_Packets(void * manager, char * buffer, int maxlen, int maxAhead, int mySent);

// (?) Events of OutList added to the packet at `offset`, compressed:
// CommProtocol 1 and 2. A __fastcall: the buffer in ECX, its length in
// EDX; then the frames ahead, the offset, the most events to take and
// where their count goes; the offset after them. Named by behavior; see
// netqueue.cpp.
int Build_Send_Packet(char * buffer, int maxlen, int maxAhead, int offset, int budget, int * count);

// (?) A MegaMission run of the packet against the run cache (a
// __fastcall: the run's count in ECX, the packet's offset in EDX; then
// the first order's data in the packet, the Whoms after it, and whether
// to save). Only runs of two or more: a slot holding a run of as many
// orders with the same first Whom (5 bytes) and the same other Whoms
// (count less one times 5 bytes) is found, the first such slot; then,
// when saving, the run's other Whoms leave the packet (the offset less
// their bytes), the count becomes 0 and the slot's number goes in the
// first order's byte +6 (the MegaMission's spare byte +0x0D); found
// answers true. Not found and saving: the slot not saved longest ago
// (the first free one, RunFrames 0; by CurrentFrame less its frame,
// signed, the first of the largest; slot 0 when every one is ahead of
// the frame) takes the run, its frame the current one, and its number
// goes in byte +6; false. Named by behavior.
bool Run_Cache(unsigned char * run, int * offset, unsigned char * first, unsigned char const * rest, bool save);

// (?) The wait for the other players' packets of the frame: 0 when they
// came, else the reason (2 the scenarios differ, 3 the queue is full, 7 a
// player does not answer, 8 the game was left, 9 the abort box ended it).
// A __fastcall: whether it is the wait of a new queue (1) or between
// frames (0) in ECX, the manager in EDX; then the FrameSync interval, the
// timeout, the abort box's delay, the packet buffer, MySent and the
// records. Named by behavior; see netqueue.cpp for the steps.
int Wait_For_Players(int first, void * manager, int syncInterval, int timeout, int abortDelay, char * buffer, int mySent,
	PlayerTiming * timings);

// (?) The frames player `slot` (in EDX) is reckoned behind, into
// Game::Network::PlayerFrames: 0 outside an Internet game; else the frame
// less the frames of half its response time (the record's Response
// halved, less half of -60 / (RequestedFPS / FrameSendRate) truncated,
// plus half of RouteResponse, through a route server; otherwise half of
// the connection's response, IPXManagerClass::Connection_Response) at
// the current frame rate (FPSCounter::CurrentFrameRate times it over 60,
// unsigned), less the record's unknown_00. A __fastcall (the records in
// ECX). Named by behavior.
void Update_Player_Frame(PlayerTiming * timings, int slot);

// (?) In an Internet game (nothing in any other): the global channel's
// route turned off, a NET_PORT_UNREACHABLE packet (command 0x2F, this
// computer's player's name narrowed at +4; 0x2F bytes, acknowledged) sent
// to every OwnerTalkClass record whose name is not that player's (compared
// without case), to its address and port; then up to 300 system clock
// ticks the game's callback while the channel holds more packets to send
// than it did before; the route turned on again. Named by behavior.
void Send_Port_Unreachable();

// (?) The compressed events of the packet `packet` (ECX) of `length`
// bytes (EDX) appended to DoList: the number added, -1 when DoList was
// full (an AddPlayer event's data freed then), 0 for a packet shorter
// than 14 bytes. Named by behavior; see netqueue.cpp.
int Unpack_Packet(unsigned char * packet, int length);

// (?) One packet another player sent (`packet`, `length` bytes, from
// connection `id`) taken in: 0, 1 when it showed the player ready (the
// first frame heard from it), 2 when its FrameSync's key is not SyncKey,
// 3 when DoList was full. A __fastcall (the manager in ECX, the packet in
// EDX; then the id, the length, the records and the round-trip clock, a
// timer whose StartTime the wait set). Named by behavior; see
// netqueue.cpp.
int Process_Receive_Packet(void * manager, char * packet, int id, int length, PlayerTiming * timings,
	CDTimerClass const * roundTrip);

// (?) A packet of the null-modem link looked at before the events in it
// (a __fastcall: the packet in ECX, whether it is the first wait in EDX):
// 5 when the other side left (packet 0x66, and 0x69 or 0x6A between
// frames: SessionClass::Destroy_Null_Connection with its +0x1D, error
// 0); 4 for a chat (0x68: shown in the message list, LastMessage),
// a taunt (0x78: played when that kind's taunts are on) or another
// link packet (100 .. 108, 110 .. 116), or when nothing is to be taken
// from it (MPlayerCount 1, a first byte of 0 or 0x2F and more); else 6
// when its house (+2) is this computer's player's, 0 when not. Named by
// behavior.
int Process_Serial(char * packet, int first);

// (?) `voter` (ECX) votes to kick `target` (EDX): a vote not cast before
// is recorded (SessionClass::unknown_908 counts them, unknown_928 the
// voters, eight a target); in a LAN or Internet game the abort box's
// list (item 0x651 of the top dialog) shows TXT_RECONNECT_KICK_RECEIVED
// with the two names (the voter's connection name, else the first
// node's; the target's), at most 50 lines kept, scrolled to the last.
// Named by behavior.
void Vote_Kick(int voter, int target);

// (?) Player slot `slot` (EDX) kicked from the game (a __fastcall with
// the manager in ECX; the records and `flag` behind, the callee pops
// them). See netqueue.cpp. Named by behavior.
void Kick_Player(void * manager, int slot, PlayerTiming * timings, int flag);

// (?) Whether the game can go on when a player does not answer (a
// __fastcall: the manager in ECX, the records in EDX): a modem game asks
// the link to reconnect (only with connections; Suspended one more during
// it) and answers what it got; a LAN or Internet game kicks the player
// slot heard from least recently (the first of the least unknown_00;
// Kick_Player, flag 1) and goes on; true in any other mode. Named by
// behavior.
bool Can_Continue(void * manager, PlayerTiming * timings);

// (?) The abort box's dialog procedure (a DLGPROC; event/netabortbox.cpp,
// wave 20b). The dialog's DWL_USER (Get_Window_Long 8, asked first for
// every message) points at the value the wait reads (AbortDialogResult).
//   2 (WM_DESTROY): the box leaves the modeless list; 0.
//   0xF (WM_PAINT): the owner-drawn frame (OwnerDraw::Paint), the response
//     bars (Paint_Bars), the whole client area validated; 0.
//   0x14 (WM_ERASEBKGND): 1. 0x2B (WM_DRAWITEM): OwnerDraw::DrawItem; 1.
//   0x111 (WM_COMMAND): the kick buttons 0x640 .. 0x647 propose to kick
//     node 0, 2, 1, 3, 4, 5, 6, 7 (Propose_Kick); Abort (2) sets the value
//     to 2; 0.
//   0x132 .. 0x138 (WM_CTLCOLOR*): the black brush (Get_Stock_Object 4).
//   0x113 (WM_TIMER), timer 1 in an Internet game with the NetUtil object:
//     a ping of the results server asked while fewer than five were
//     (RequestPing, 1,000 ms), StallTicks one more; in a tournament the
//     first stall past 5 ticks with no ping answered counts once in
//     unknown_B04884, else the first past 10 once in unknown_B04888; when
//     either passes its limit (5, 2) unknown_B04878 is set and the value
//     becomes 2 (0, the timer not set again), else the timer is set again
//     (1,000 ms); 0.
//   0x497 (the box's own start message): the box joins the modeless list;
//     the eight name buttons and bars are disabled, then each with a node
//     is handed its node (message 0x4B2) and enabled, the rest destroyed;
//     an Internet game zeroes the pings and stall bookkeeping and starts
//     timer 1 (1,000 ms); the mouse is shown (WWMouseClass slot 4); 0.
//   Anything else: 0.
std::intptr_t OPENYR_CALLBACK Abort_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The abort box's kick button for node `slot` (a __fastcall: the box
// in ECX, the slot in EDX). Nothing for a slot outside the nodes. The
// player's own row (0), or any row in an Internet tournament, adds
// TXT_RECONNECT_KICK_SELF or TXT_CANT_KICK to the box's list (item 0x651:
// at most 50 lines kept, scrolled to the last). Otherwise a kick proposal
// (global packet 0x1C: the player's name narrowed, the target's house
// +0x2F, the player's own +0x33; 0x1C7 bytes, acknowledged) goes to every
// other node's address, and the player votes for it (Vote_Kick). Named
// by behavior.
void Propose_Kick(void * dialog, int slot);

// (?) The abort box's response bars (a __fastcall, the box in ECX): per
// node (its bar control 0x648 + row, at most eight; the display rectangle
// UI::GetDisplayRect) the time since its FrameSync came back (the wait's
// ticks less WaitTimings[connection].RoundTrip; 0 for the player's own
// row; connection 0 in a modem or serial game) picks the colour: green, past
// 240 yellow, past 480 red, unless the player was heard (LastTime) less
// than 420 sixtieths of a second ago: blue, the time those sixtieths. The
// bar is 100 - time / 12 percent of the control's width (at least 0; at
// least 6 pixels), framed in BarFrameColor over the whole control on
// DSurface::Alternate, filled 2 pixels in. Named by behavior.
void Paint_Bars(void * dialog);

// (?) The abort box's timer ticks in an Internet game (zeroed as it
// starts; Abort_Dialog_Proc). Named by behavior.
extern int StallTicks; // 0xB04890

// (?) The colour Paint_Bars frames the bars in (three bytes, red, green,
// blue; its initializer 0x4E8180 stores pure red). Named by behavior.
extern ColorStruct BarFrameColor; // 0xA8EAE4

// (?) The wait's state kept in globals (named by behavior): the abort box
// (template 0xEA) while it is up; the value its procedure sets (the
// dialog's DWL_USER points at it; -1 as the box opens, 2 for Abort);
// whether the mouse was captured and the battlefield active when it
// opened; the seconds left it last showed; the time of the last kick
// (time(), seconds); the clock ticks of the wait when the box was last
// updated and a copy of the records then (for its paint).
extern void * AbortDialog;          // 0xAC6658
extern int AbortDialogResult;       // 0xB04468
extern bool MouseWasCaptured;       // 0xB04470
extern bool TacticalWasActive;      // 0xB04894
extern int SecondsShown;            // 0xB04898
extern int LastKickTime;            // 0xB0489C
extern int WaitTicks;               // 0xAFA418
extern PlayerTiming WaitTimings[7]; // 0xAFA278

// (?) In an internet game (GameMode 4) the global channel's route turned
// off (IPXManagerClass::Global_Route_Off); nothing in any other. Game::
// Service_Global_Channel calls it before its port probes. Named by
// behavior.
void Route_Off_Online();

// (?) In an internet game (GameMode 4) the global channel's route turned
// on (IPXManagerClass::Global_Route_On); nothing in any other (0x646D50).
// No caller in the executable. Named by behavior.
void Route_On_Online();

// (?) The wait's stall bookkeeping cleared (0x64AE30): unknown_B04884,
// unknown_B04888, unknown_B0488C, unknown_B0488D and unknown_B04878 all 0.
// No caller in the executable. Named by behavior.
void Reset_Stalls();

// (?) A list box's new last line kept in view (0x64AAA0, a __fastcall with
// the list in ECX; the abort box has it in line): at most 50 lines (the
// first deleted, LB_DELETESTRING, past that), scrolled so the last shows
// (LB_SETTOPINDEX to the count less 1). Named by behavior.
void Scroll_List(void * list);

// (?) The record of connection slot `slot` (in ECX) marked heard:
// LastTime becomes timeGetTime(). Game::Service_Global_Channel calls it
// for a NET_IM_STILL_HERE packet. Named by behavior.
void Mark_Heard(int slot);

// (?) A copy of the global packet at `packet` (in ECX; the sender's
// address in EDX is not read) kept on the session's packet list
// (SessionClass::unknown_vector_8F0): 0x1C7 bytes in a new block
// (operator new 0x7C8E17) added as DynamicVectorClass::AddItem does in
// line; a copy the list cannot take (full and unable to grow) is lost
// in the original and freed here. Game::Service_Global_Channel keeps command 0x1C's
// packets with it. Named by behavior.
void Keep_Packet(GlobalPacketType const * packet);

} // namespace NetQueue
