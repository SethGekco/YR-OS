#include "platform/systemcall.h"
#include "ui/sessionipb.h"

#include "audio/audiobuffer.h"
#include "game/game.h"
#include "game/globals.h"
#include "platform/sleep.h"
#include "platform/thread.h"
#include "ui/inputmanagerclass.h"

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <new>

// The critical sections the executable takes around the file (0xAA0418,
// taken twice where Stop runs the flush inside it) are left out: there is
// one thread here.

namespace SessionIpb {

RecordHeader NextRecord;                    // 0xAA0368
int WindowCount = 0;                        // 0xAA0374
int CursorX = 0;                            // 0xAA0434
int CursorY = 0;                            // 0xAA0438
int LastCursorX = 0;                        // 0xAA043C
int LastCursorY = 0;                        // 0xAA0440
int Active = 0;                             // 0xAA0448
void ** Windows = nullptr;                  // 0xAA044C
int RegisteredCount = 0;                    // 0xAA0450
AudioBufferTag * Buffer = nullptr;          // 0xAA045C
AudioBufferCursorTag * WriteCursor = nullptr; // 0xAA0460
AudioBufferCursorTag * ReadCursor = nullptr;  // 0xAA0464
std::FILE * File = nullptr;                 // 0xAA0468
int EndOfFile = 0;                          // 0xAA046C
void * LastWindow = nullptr;                // 0xAA0470
int LastWindowIndex = 0;                    // 0xAA0474
int RecordPending = 0;                      // 0xAA0478
StreamerBlock Streamer;                     // 0xAA0378
void * StreamerThread = nullptr;            // 0xAA03F8
unsigned StreamerThreadID = 0;              // 0xAA03FC
int SectionsMade = 0;                       // 0xAA0454
int ThreadRunning = 0;                      // 0xAA0458

// gamemd 0x403820 ThreadTimingType::Init() (?)
void ThreadTimingType::Init()
{
	Expected = 0;
	Threshold = 0;
	Delta = 0;
	Peak = 0;
	Last = 0;
	Rounds = 0;
	Unknown50 = 0;
	Unknown40 = 5000;
	Longest = 0;
	Unknown38 = 0;
	Unknown54 = 0;
	Overruns = 0;
	// PeakLimit (+0x20) is not touched.
}

// gamemd 0x403870 ThreadTimingType::Set_Interval(unsigned long long) (?)
void ThreadTimingType::Set_Interval(unsigned long long interval)
{
	Expected = interval;
	Threshold = interval;
	PeakLimit = Expected * 10; // __allmul
}

// gamemd 0x4038A0 ThreadTimingType::Set_Threshold(unsigned long long) (?)
void ThreadTimingType::Set_Threshold(unsigned long long threshold)
{
	Threshold = threshold;
}

// gamemd 0x4038C0 ThreadTimingType::Set_Peak_Limit(unsigned long long) (?)
void ThreadTimingType::Set_Peak_Limit(unsigned long long limit)
{
	PeakLimit = limit;
}

// gamemd 0x403920 ThreadTimingType::Update(unsigned long long) (?)
void ThreadTimingType::Update(unsigned long long time)
{
	unsigned long long const delta = time - Last;
	Delta = delta;
	++Rounds;
	if (Peak > PeakLimit) {
		Peak = 0;
	}
	if (delta > Peak) {
		Peak = delta;
	}
	if (delta > Threshold) {
		++Overruns;
	}
	if (delta > Longest) {
		Longest = delta;
	}
	Last = time;
}

// gamemd 0x4038E0 ThreadTimingType::IsDue(unsigned long long) const (?)
bool ThreadTimingType::IsDue(unsigned long long time) const
{
	return time - Last >= Expected; // +0x28, +0x00
}

char const * ThreadTimingType::Spinner = "|/-\\"; // 0x815E9C -> 0x815EA0

// gamemd 0x4039C0 ThreadTimingType::Describe(char *) (?)
void ThreadTimingType::Describe(char * buffer)
{
	unsigned long long const now = Game::AudioGetTime(); // 0x4093B0
	if (Rounds != Unknown50) { // +0x48, +0x50
		unsigned const next = static_cast<unsigned>(Unknown54) + 1; // +0x54
		Unknown54 = static_cast<int>(next);
		if (next >= std::strlen(Spinner)) { // repnz scasb, unsigned
			Unknown54 = 0;
		}
		Unknown50 = Rounds;
	}
	if (Unknown40 + Unknown38 < now) { // +0x40, +0x38
		Longest = Expected; // +0x30
		Unknown38 = now;
	}
	std::sprintf(buffer, "%05dms (%04d,%04d,%04d,~%2d) %c \n", // 0x7C8EF4; 0x815EA8
		static_cast<int>(Expected), static_cast<int>(Delta), static_cast<int>(Longest), static_cast<int>(Peak),
		Overruns, static_cast<int>(static_cast<signed char>(Spinner[Unknown54])));
}

// gamemd 0x53DE00 SessionIpb::Set_Up(int, int) (?)
int Set_Up(int windows, int bufferSize)
{
	// InitializeCriticalSection of 0xAA0418 and 0xAA0400: left out, one
	// thread here.
	SectionsMade = 1; // 0xAA0454
	if (windows > 0) {
		int const size = bufferSize < 0x2800 ? 0x2800 : bufferSize;
		// operator new of four bytes a slot in the executable (not checked
		// there for the null its test then sees).
		Windows = static_cast<void **>(::operator new(sizeof(void *) * static_cast<std::size_t>(windows))); // 0xAA044C
		for (int i = 0; i < windows; ++i) {
			Windows[i] = nullptr;
		}
		RegisteredCount = 0;    // 0xAA0450
		Streamer.StopRequest = 0; // 0xAA0378
		Streamer.Stopped = 0;   // 0xAA0380
		Streamer.Started = 0;   // 0xAA0390
		Streamer.Interval = 100; // 0xAA0388
		Streamer.Unknown14 = 0; // 0xAA038C
		Streamer.Rounds = 0;    // 0xAA037C
		WindowCount = windows;  // 0xAA0374
		unsigned long long const interval =
			static_cast<unsigned long long>(static_cast<unsigned>(Streamer.Interval))
			| (static_cast<unsigned long long>(static_cast<unsigned>(Streamer.Unknown14)) << 32);
		Streamer.Timing.Init();                  // 0x403820
		Streamer.Timing.Set_Interval(interval);  // 0x403870
		Streamer.Timing.Set_Threshold(interval * 4); // 0x4038A0
		Streamer.Timing.Set_Peak_Limit(interval * 4); // 0x4038C0
		StreamerThread = Platform::Thread_Create(0x1000, Streamer_Thread, &Streamer, 0, &StreamerThreadID); // 0x7E11F8
		if (StreamerThread != nullptr) {
			ThreadRunning = 1; // 0xAA0458
			if (Platform::Thread_SetPriority(StreamerThread, 2) == 0) { // 0x7E11FC
				// GetLastError and FormatMessageA into 1,024 bytes for "Unable
				// to change the priority of the streamer thread" (0x81628C),
				// compiled out.
			} else {
				Buffer = AudioBufferTag::Create(); // 0x4087F0
				if (Buffer != nullptr && Buffer->AddItems(1, size, 0) != 0) { // 0x408B40: one item of `size` bytes
					Buffer->Rewind(); // 0x408A70
					WriteCursor = Buffer->Open(0); // 0x408C30
					ReadCursor = Buffer->Open(1);
					if (WriteCursor != nullptr && ReadCursor != nullptr) {
						Active = 1; // 0xAA0448
						for (short & state : RecordedKeyStates) { // 0xAA0168, 0x200 bytes
							state = 0;
						}
						RegisterHwnd(Game::hWnd); // its body inline (0xB73550), the same quirk
						return 1;
					}
				}
			}
		}
	}
	Take_Down(); // 0x53E1D0
	return 0;
}

// gamemd 0x53E070 SessionIpb::Streamer_Thread(void *) (?)
unsigned OPENYR_CALLBACK Streamer_Thread(void * parameter)
{
	StreamerBlock * const block = static_cast<StreamerBlock *>(parameter);
	int done = 1;
	block->Started = 1; // +0x18
	block->Stopped = 0; // +0x08
	if (block->StopRequest == 0) {
		do {
			block->Timing.Update(Game::AudioGetTime()); // 0x4093B0, 0x403920
			AudioBufferTag * const buffer = Buffer; // 0xAA045C
			if (buffer != nullptr && KeyStateMode != 0 && File != nullptr) { // 0xAA0444, 0xAA0468
				// EnterCriticalSection (0xAA0418): left out.
				if (KeyStateMode == 2) {
					int const half = static_cast<int>(static_cast<unsigned>(buffer->GetTotalSize()) >> 1); // 0x408D50, unsigned shift
					if (static_cast<unsigned>(buffer->Readable()) < static_cast<unsigned>(half) && WriteCursor != nullptr) { // 0x408D30
						int moved = 0; // the executable lends the parameter's stack slot
						if (WriteCursor->TransferFile(File, buffer->Writable(), &moved) != 1) { // 0x408D40, 0x409030
							EndOfFile = 1; // 0xAA046C
						}
					}
				} else if (KeyStateMode == 1) {
					int const half = static_cast<int>(static_cast<unsigned>(buffer->GetTotalSize()) >> 1);
					if (static_cast<unsigned>(buffer->Writable()) < static_cast<unsigned>(half) && ReadCursor != nullptr) {
						ReadCursor->TransferFile(File, half, nullptr);
						std::fflush(File); // 0x7CB19C
					}
				}
				// LeaveCriticalSection: left out.
				done = 1;
			}
			Platform::Sleep_For(static_cast<unsigned>(block->Interval)); // 0x7E11F0; the low word of +0x10
			++block->Rounds; // +0x04
		} while (block->StopRequest == 0);
	}
	block->Stopped = done; // +0x08
	return 0;
}

// gamemd 0x53E3C0 SessionIpb::RegisterHwnd(HWND)
void RegisterHwnd(void * window)
{
	if (Active == 0 || window == nullptr) { // 0xAA0448
		return;
	}
	// The counter runs from 1 while the slots are read from 0 (a quirk:
	// the last slot is never looked at).
	void ** free = nullptr;
	void ** slot = Windows; // 0xAA044C
	for (int counted = 1; counted < WindowCount; ++counted, ++slot) { // 0xAA0374
		if (*slot == nullptr) {
			if (free == nullptr) {
				free = slot;
			}
		} else if (*slot == window) {
			return;
		}
	}
	if (free != nullptr) {
		*free = window;
		++RegisteredCount; // 0xAA0450
	}
}

// gamemd 0x53E420 SessionIpb::UnregisterHwnd(HWND)
void UnregisterHwnd(void * window)
{
	if (Active == 0 || window == nullptr) {
		return;
	}
	void ** slot = Windows;
	for (int counted = 1; counted < WindowCount; ++counted, ++slot) { // the quirk of RegisterHwnd
		if (*slot == window) {
			*slot = nullptr;
			--RegisteredCount;
			return;
		}
	}
}

// gamemd 0x53E470 SessionIpb::Window_Index(void *) (?)
int Window_Index(void * window)
{
	if (Active == 0) {
		return -1;
	}
	if (window == LastWindow) { // 0xAA0470
		return LastWindowIndex; // 0xAA0474
	}
	for (int index = 0; index < WindowCount; ++index) {
		if (Windows[index] == window) {
			LastWindow = window;
			LastWindowIndex = index;
			return index;
		}
	}
	return -1;
}

// gamemd 0x53E4C0 SessionIpb::Index_Window(int) (?)
void * Index_Window(int index)
{
	if (Active == 0 || index < 0 || index >= WindowCount) {
		return nullptr;
	}
	return Windows[index];
}

// gamemd 0x53E4F0 SessionIpb::Start_Recording(char const *) (?)
bool Start_Recording(char const * filename)
{
	if (Active == 0 || File != nullptr) { // 0xAA0468
		return false;
	}
	File = std::fopen(filename, "wb"); // 0x7CA845; "wb" at 0x828138
	if (File != nullptr) {
		KeyStateMode = 1; // 0xAA0444
	}
	return File != nullptr;
}

// gamemd 0x53E550 SessionIpb::Start_Playback(char const *) (?)
bool Start_Playback(char const * filename)
{
	if (Active == 0 || File != nullptr) {
		return false;
	}
	File = std::fopen(filename, "rb"); // "rb" at 0x82813C
	EndOfFile = 0; // 0xAA046C
	if (File != nullptr) {
		KeyStateMode = 2;
		if (WriteCursor->TransferFile(File, WriteCursor->Left(), nullptr) != 1) { // 0xAA0460; 0x409320, 0x409030
			EndOfFile = 1;
		}
	}
	return File != nullptr;
}

// The critical section 0xAA0418 is entered round the whole (and again
// round the flush): left out.
// gamemd 0x53E5F0 SessionIpb::Stop() (?)
void Stop()
{
	if (Active == 0) {
		return;
	}
	Game::StreamerThreadFlush(); // its block, inline in the executable
	KeyStateMode = 0;
	if (File != nullptr) {
		std::fclose(File); // 0x7CA75B
		File = nullptr;
	}
}

// gamemd 0x53E1D0 SessionIpb::Take_Down() (?)
void Take_Down()
{
	if (Active != 0) { // 0xAA0448
		// StreamerThreadFlush's block, then Stop's (which flushes again),
		// both inline in the executable.
		Game::StreamerThreadFlush();
		Stop();
	}
	if (Windows != nullptr) { // 0xAA044C
		::operator delete(static_cast<void *>(Windows)); // 0x7C8B3D
		Windows = nullptr;
	}
	RegisteredCount = 0; // 0xAA0450
	if (ThreadRunning != 0) { // 0xAA0458
		Streamer.StopRequest = 1; // 0xAA0378
		while (Streamer.Stopped == 0) { // 0xAA0380, read anew each time round
			Platform::Sleep_For(0); // 0x7E11F0
		}
		Platform::Thread_Wait(StreamerThread, 5000); // 0x7E11DC; 0xAA03F8
		Platform::Thread_Close(StreamerThread);      // 0x7E11E0
		ThreadRunning = 0;
	}
	if (WriteCursor != nullptr) { // 0xAA0460
		WriteCursor->Close(); // 0x408E70
		WriteCursor = nullptr;
	}
	if (ReadCursor != nullptr) { // 0xAA0464
		ReadCursor->Close();
		ReadCursor = nullptr;
	}
	if (Buffer != nullptr) { // 0xAA045C
		Buffer->Destroy(); // 0x408840
		Buffer = nullptr;
	}
	if (SectionsMade != 0) { // 0xAA0454
		// DeleteCriticalSection (0x7E11E4) of 0xAA0418 and 0xAA0400.
		SectionsMade = 0;
	}
	Active = 0;
}

// gamemd 0x53E720 SessionIpb::Get_Mode() (?)
int Get_Mode()
{
	return KeyStateMode;
}

// gamemd 0x53EC00 SessionIpb::Get_Cursor(int *, int *) (?)
void Get_Cursor(int * x, int * y)
{
	if (Active != 0 && KeyStateMode != 0) { // 0xAA0448, 0xAA0444
		// EnterCriticalSection (0xAA0400): left out (one thread here).
		*x = CursorX; // 0xAA0434
		*y = CursorY; // 0xAA0438
		// LeaveCriticalSection: left out.
	}
}

} // namespace SessionIpb

// gamemd 0x53E6B0 Game::StreamerThreadFlush()
void Game::StreamerThreadFlush()
{
	using namespace SessionIpb;
	if (Active == 0) {
		return;
	}
	if (File != nullptr && Buffer != nullptr && KeyStateMode == 1 && ReadCursor != nullptr) { // 0xAA045C, 0xAA0464
		ReadCursor->TransferFile(File, ReadCursor->Left(), nullptr); // 0x409320, 0x409030
		std::fflush(File); // 0x7CB19C
	}
}
