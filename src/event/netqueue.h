#pragma once

#include "runtime/timer.h"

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
extern WaitTimes const Waits[6]; // 0x837340

// Not game functions: the slots of the connection manager the code is
// handed (the executable calls through its table). Neither manager is
// polymorphic here; the call goes to IPXManagerClass::Instance when that is
// the object, else to NullModemClass::Instance.
void Manager_Service(void * manager);                                                 // slot 1
int Manager_Send(void * manager, void const * buf, int buflen, int ack_req, int id);  // slot 2
int Manager_Num_Connections(void * manager);                                          // slot 4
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

// (?) The wait for the other players' packets of the frame (5,519 bytes,
// not converted): 0 when they came, else the reason (2 the scenarios
// differ, 3 the queue is full, 7 a player does not answer, 8 the game was
// left, 9 the abort box ended it). A __fastcall: whether it is the wait of
// a new queue (1) or between frames (0) in ECX, the manager in EDX; then
// the FrameSync interval, the timeout, the abort box's delay, the packet
// buffer, MySent and the records.
int Wait_For_Players(int first, void * manager, int syncInterval, int timeout, int abortDelay, char * buffer, int mySent,
	PlayerTiming * timings);

// (?) In an internet game (GameMode 4) the global channel's route turned
// off (IPXManagerClass::Global_Route_Off); nothing in any other. Game::
// Service_Global_Channel calls it before its port probes. Named by
// behavior.
void Route_Off_Online();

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
