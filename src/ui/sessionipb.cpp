#include "ui/sessionipb.h"

#include "audio/audiobuffer.h"
#include "platform/sleep.h"
#include "platform/thread.h"
#include "ui/inputmanagerclass.h"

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
int SectionsMade = 0;                       // 0xAA0454
int ThreadRunning = 0;                      // 0xAA0458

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

// 0x53E470, not in the ledger (no marker).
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

// 0x53E4C0, not in the ledger (no marker).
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

// 0x53E5F0, not in the ledger (no marker).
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
