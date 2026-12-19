#pragma once

#include "platform/systemcall.h"
#include <cstdint>
#include <cstdio>

struct AudioBufferTag;
struct AudioBufferCursorTag;

// (?) The session's input recorder (YRpp's namespace SessionIpb): while
// KeyStateMode (0xAA0444) is 1 the message queue's reader (Peek_Message,
// 0x53E770) writes the cursor's moves and the messages of the registered
// windows into a stream buffer that a streamer thread empties into a file;
// while it is 2 the file is played back, the streamer thread filling the
// buffer and the reader handing the recorded messages out at the message
// pump count they were recorded at. The set-up (Set_Up) starts the
// streamer thread; the take-down (Take_Down) ends it. Named by behavior.
namespace SessionIpb {

// (?) The timing of a thread's rounds (0x58 bytes; the streamer thread's
// at +0x20 of its block, the audio thread's too: 0x402C70, 0x407550,
// 0x40A090 and 0x4095B0 call these functions). Times are the audio clock's
// (Game::AudioGetTime), 64-bit, compared unsigned. Named by behavior.
struct ThreadTimingType
{
	// Everything 0, Unknown40 5000.
	void Init();
	// Expected and Threshold `interval`, PeakLimit ten times it.
	void Set_Interval(unsigned long long interval);
	void Set_Threshold(unsigned long long threshold);
	void Set_Peak_Limit(unsigned long long limit);
	// One round at `time`: Delta is the time since the last round (from
	// 0 the first time); Peak is cleared when over PeakLimit, then raised
	// to Delta; Overruns counts a Delta over Threshold; Longest the
	// largest Delta; Rounds one more.
	void Update(unsigned long long time);

	// (?) Whether a round is due at `time`: Expected or more since Last
	// (unsigned). Nothing calls it (0x4038E0). Named by behavior.
	bool IsDue(unsigned long long time) const;

	// (?) The timing in one line of text written into `buffer` (in EDX;
	// a fastcall): "%05dms (%04d,%04d,%04d,~%2d) %c \n" with the low words
	// of Expected, Delta, Longest and Peak, Overruns, and a turning
	// character of Spinner, which moves on when Rounds changed since the
	// last call (Unknown50; back to the first at the string's end). When
	// more than Unknown40 has passed since Unknown38 (the audio clock,
	// 64-bit unsigned), Longest is set back to Expected and Unknown38 to
	// now. The device's Dump (0x403A80) calls it. Named by behavior.
	void OPENYR_FASTCALL Describe(char * buffer);

	// (?) The characters Describe turns through: the pointer at 0x815E9C
	// to "|/-\\" (0x815EA0).
	static char const * Spinner;

	unsigned long long Expected = 0;   // +0x00
	unsigned long long Threshold = 0;  // +0x08
	unsigned long long Delta = 0;      // +0x10
	unsigned long long Peak = 0;       // +0x18
	unsigned long long PeakLimit = 0;  // +0x20
	unsigned long long Last = 0;       // +0x28
	unsigned long long Longest = 0;    // +0x30
	unsigned long long Unknown38 = 0;  // +0x38
	unsigned long long Unknown40 = 0;  // +0x40  (Init: 5000)
	int Rounds = 0;                    // +0x48
	int Overruns = 0;                  // +0x4C
	int Unknown50 = 0;                 // +0x50
	int Unknown54 = 0;                 // +0x54
};

// (?) The streamer thread's block (its parameter): the take-down asks the
// thread to end and waits for it to say it has. Named by behavior.
struct StreamerBlock
{
	int StopRequest = 0; // +0x00  set by the take-down
	int Rounds = 0;      // +0x04  the thread's rounds
	int Stopped = 0;     // +0x08  set by the thread as it ends
	int Unknown0C = 0;   // +0x0C
	int Interval = 0;    // +0x10  the thread's sleep each round, in milliseconds (the set-up: 100)
	int Unknown14 = 0;   // +0x14  its high word as a 64-bit time (the set-up: 0)
	int Started = 0;     // +0x18  set by the thread as it starts
	ThreadTimingType Timing; // +0x20  0xAA0398
};

extern StreamerBlock Streamer; // 0xAA0378
extern void * StreamerThread;  // 0xAA03F8  the thread's handle
extern unsigned StreamerThreadID; // 0xAA03FC
extern int SectionsMade;       // 0xAA0454  the two critical sections made (0xAA0418, 0xAA0400)
extern int ThreadRunning;      // 0xAA0458  the thread started

// (?) Sets the recorder up for `windows` window slots (nothing for none)
// and a stream buffer of `bufferSize` bytes (at least 0x2800): the
// window table (zeroed), the streamer block (a 100 ms round, its timing
// expecting that, a threshold and peak limit of four rounds) and the
// streamer thread (Streamer_Thread on Streamer, 0x1000 bytes of stack,
// priority 2); the buffer (one item of that size) and both cursors; then
// Active, RecordedKeyStates cleared and the game's window registered when
// there is one. 1 when it is set up; anything failing takes it down
// (Take_Down) and answers 0 (a failed SetThreadPriority after its debug
// text). The critical sections (0xAA0418, 0xAA0400) are left out (one
// thread here). A __fastcall. Named by behavior.
int Set_Up(int windows, int bufferSize);

// (?) The streamer thread (0x53E070, not in the ledger; a stdcall
// thread routine): Started set, Stopped cleared; until StopRequest, each
// round updates the timing with the audio clock and, while a mode, the
// buffer and the file are set: playing back, when less than half the
// buffer is readable, fills it from the file (cursor 0; EndOfFile unless
// that answers 1); recording, when less than half is writable, writes half
// the buffer's size to the file and flushes it; then sleeps Interval ms
// and counts the round. Stopped is set as it ends; answers 0.
unsigned OPENYR_CALLBACK Streamer_Thread(void * parameter);

// (?) While Active and a mode is set (KeyStateMode), the cursor recorded
// (CursorX, CursorY) is given in `*x` and `*y` (the critical section
// 0xAA0400 is left out: one thread here); otherwise both are left alone.
// A __fastcall. No caller in the executable reaches it. Named by
// behavior.
void Get_Cursor(int * x, int * y);

// (?) Takes the recorder down: while Active, what is recorded is written
// out (Game::StreamerThreadFlush) and recording or playing back stops
// (Stop's body, which writes it out again); the window table is deleted
// (no window registered); a running streamer thread is asked to stop,
// waited for (Sleep(0) until it says it has stopped, then up to five
// seconds for the thread) and its handle closed; both cursors are closed
// and the buffer destroyed; the critical sections go and Active is
// cleared. The critical sections themselves are left out (one thread
// here, as in Peek_Message). 0x53E1D0, named by behavior.
void Take_Down();

// The first three words of each record: the frame, the message pump's
// count and the kind (1: the cursor moved, its x and y follow; 0: a
// message, the window's index in Windows and the six other words of the
// MSG follow).
struct RecordHeader
{
	std::int32_t Frame = 0;     // +0x00  Unsorted::CurrentFrame
	std::int32_t PumpCount = 0; // +0x04  MessagePumpCount
	std::int32_t Kind = 0;      // +0x08
};

extern RecordHeader NextRecord;            // 0xAA0368  playback: the header read last
extern int WindowCount;                    // 0xAA0374  Windows' slots
extern int CursorX;                        // 0xAA0434  the cursor, in the window
extern int CursorY;                        // 0xAA0438
extern int LastCursorX;                    // 0xAA043C  the cursor last recorded
extern int LastCursorY;                    // 0xAA0440
extern int Active;                         // 0xAA0448  set up: the buffer and both cursors made
extern void ** Windows;                    // 0xAA044C  the registered windows (HWND)
extern int RegisteredCount;                // 0xAA0450
extern AudioBufferTag * Buffer;            // 0xAA045C
extern AudioBufferCursorTag * WriteCursor; // 0xAA0460  the buffer's cursor 0 (put in)
extern AudioBufferCursorTag * ReadCursor;  // 0xAA0464  the buffer's cursor 1 (taken out)
extern std::FILE * File;                   // 0xAA0468
extern int EndOfFile;                      // 0xAA046C  playback: the file gave everything
extern void * LastWindow;                  // 0xAA0470  the window last looked up
extern int LastWindowIndex;                // 0xAA0474  and its index
extern int RecordPending;                  // 0xAA0478  playback: NextRecord read, not handed out

// Puts `window` in the first free slot of Windows (one more registered)
// unless it is there already; nothing while not Active or for null. A
// quirk: the loop counts from 1 to WindowCount - 1 while it looks at the
// slots from 0, so the last slot is never looked at. A __fastcall.
void RegisterHwnd(void * window);

// Frees the slot of Windows holding `window` (one registered less);
// nothing while not Active, for null or a window not there (the last slot
// is not looked at, as in RegisterHwnd). A __fastcall.
void UnregisterHwnd(void * window);

// (?) The index of `window` in Windows, -1 while not Active or when it is
// not there; the last answer is kept (LastWindow, LastWindowIndex) and
// answered again for the same window. All the slots are looked at. A
// __fastcall (no caller: Peek_Message carries it inline). Named by
// behavior.
int Window_Index(void * window);

// (?) The window in slot `index` of Windows; null while not Active or for
// an index outside the table. A __fastcall (no caller: Peek_Message
// carries it inline). Named by behavior.
void * Index_Window(int index);

// (?) Starts recording into the file `filename` (opened "wb"): only while
// Active and no file is open; KeyStateMode becomes 1 when the file opens.
// True when it did. A __fastcall. Named by behavior.
bool Start_Recording(char const * filename);

// (?) Starts playing back the file `filename` (opened "rb"): only while
// Active and no file is open. EndOfFile is cleared; with the file open
// KeyStateMode becomes 2 and the buffer is filled from the file (cursor 0,
// as much as it takes): unless that answers 1 the file is at its end.
// True when the file opened. A __fastcall. Named by behavior.
bool Start_Playback(char const * filename);

// (?) Stops recording or playing back (while Active): what is recorded is
// written out first (Game::StreamerThreadFlush), then KeyStateMode is 0
// and the file is closed. Peek_Message carries it inline twice. Named by
// behavior.
void Stop();

// (?) KeyStateMode: 0, recording 1, playing back 2.
int Get_Mode();

} // namespace SessionIpb

namespace Game {

// While SessionIpb::Active and recording into a file (KeyStateMode 1)
// with the buffer and its cursor 1: everything recorded (ReadCursor's
// Left) is written to the file and the file flushed.
void StreamerThreadFlush();

} // namespace Game
