#pragma once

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
// pump count they were recorded at. The set-up (0x53DE00), which starts
// the streamer thread, is not converted (it needs the lower range's timing
// block functions 0x403820 .. 0x4038C0); the take-down (Take_Down) is.
// Named by behavior.
namespace SessionIpb {

// (?) The streamer thread's block (its parameter): the take-down asks the
// thread to end and waits for it to say it has. Named by behavior.
struct StreamerBlock
{
	int StopRequest = 0; // +0x00  set by the take-down
	int Rounds = 0;      // +0x04  the thread's rounds
	int Stopped = 0;     // +0x08  set by the thread as it ends
	int Unknown0C = 0;   // +0x0C
	int Interval = 0;    // +0x10  the thread's sleep each round, in milliseconds (the set-up: 100)
	int Unknown14 = 0;   // +0x14  (the set-up: 0)
	int Started = 0;     // +0x18  set by the thread as it starts
	// +0x20: a timing block the set-up fills (the lower range's FUN_00403820
	// .. FUN_004038C0; not declared yet).
};

extern StreamerBlock Streamer; // 0xAA0378
extern void * StreamerThread;  // 0xAA03F8  the thread's handle
extern int SectionsMade;       // 0xAA0454  the two critical sections made (0xAA0418, 0xAA0400)
extern int ThreadRunning;      // 0xAA0458  the thread started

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
// __fastcall (0x53E470, not in the ledger; Peek_Message carries it inline).
int Window_Index(void * window);

// (?) The window in slot `index` of Windows; null while not Active or for
// an index outside the table. A __fastcall (0x53E4C0, not in the ledger;
// Peek_Message carries it inline).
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
// and the file is closed. 0x53E5F0, not in the ledger; Peek_Message
// carries it inline twice.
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
