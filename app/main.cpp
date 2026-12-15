// Not a conversion: the entry point of the game executable (32-bit
// Windows, built with the mingw toolchain in cmake/). The executable's own
// entry is the C runtime's, which runs the static initializers and calls
// System::WinMain (0x6BB9A0); here the C++ runtime runs them (the library
// is linked whole) and this hands on to the converted WinMain.
//
// It also plays the launcher's part (Ra2md.exe, a program of its own that
// starts gamemd), which the game's copy protection asks for:
// - the launcher holds the mutex "48BC11BD-C4D7-466b-8A31-C6ABBAD47B3E"
//   while the game runs; CopyProtection::IsLauncherRunning (0x49F5C0)
//   ends the game unless it already exists;
// - the launcher makes the event "D6E7FC97-64F9-4d28-B52C-754EDF721C6F"
//   and waits on it; CopyProtection::NotifyLauncher (0x49F620) opens it
//   (for up to 60 seconds), sets it, then waits up to 10 seconds for
//   message 0xBEEF on its thread, whose lParam is a file mapping holding
//   "UIDATA,3DDATA,MAPS" (CopyProtection::CheckProtectedData, 0x49F7A0,
//   checks it at the end of a mission and every 1024 frames).
// Here the mapping and event are this process's, and a thread posts the
// message to the game's thread once the event is set.
//
// OPENYR_RECORD=folder starts the freeze recorder (recorder.h), which
// writes a summary line a second and a dump when the picture stops while
// the game goes on, or on Ctrl+Shift+F12 (tools/play.sh sets it).
//
// OPENYR_SEED=n (decimal or 0x hexadecimal, not 0) sets Game::FixedSeed,
// the seed a skirmish or campaign then takes instead of the tick count;
// tools/reflaunch.c writes the same word (0xA8ED98) into the original, so
// two runs with no input play the same game (tools/lockstep.sh).
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "game/game.h"
#include "game/winmain.h"
#include "recorder.h"
#include "runtime/debuglog.h"
#include "runtime/fpu.h"

namespace {

// OPENYR_LOG=file: the game's own debug prints (Debug::Log, compiled out
// of the executable) appended to that file, flushed each line.
std::FILE * LogFile = nullptr;

void Write_Log(char const * text)
{
	std::fputs(text, LogFile);
	std::fflush(LogFile);
}

struct Launcher
{
	HANDLE Event = nullptr;
	HANDLE Section = nullptr;
	DWORD GameThread = 0;
};

DWORD WINAPI Answer_Game(void * parameter)
{
	Launcher const & launcher = *static_cast<Launcher const *>(parameter);
	if (::WaitForSingleObject(launcher.Event, INFINITE) == WAIT_OBJECT_0) {
		::PostThreadMessageA(launcher.GameThread, 0xBEEF, 0, reinterpret_cast<LPARAM>(launcher.Section));
	}
	return 0;
}

} // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR commandLine, int show)
{
	if (char const * const log = std::getenv("OPENYR_LOG")) {
		LogFile = std::fopen(log, "a");
		if (LogFile != nullptr) {
			Debug::LogSink = Write_Log;
		}
	}
	Recorder::Start(std::getenv("OPENYR_RECORD"));
	if (char const * const seed = std::getenv("OPENYR_SEED")) {
		Game::FixedSeed = static_cast<unsigned>(std::strtoul(seed, nullptr, 0));
	}
	HANDLE const mutex = ::CreateMutexA(nullptr, FALSE, "48BC11BD-C4D7-466b-8A31-C6ABBAD47B3E"); // 0x81F3E0

	static char const Data[] = "UIDATA,3DDATA,MAPS"; // 0x81F560
	Launcher launcher;
	launcher.GameThread = ::GetCurrentThreadId();
	launcher.Event = ::CreateEventA(nullptr, FALSE, FALSE, "D6E7FC97-64F9-4d28-B52C-754EDF721C6F"); // 0x81F498
	launcher.Section = ::CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof Data, nullptr);
	HANDLE answer = nullptr;
	if (launcher.Event != nullptr && launcher.Section != nullptr) {
		if (void * const view = ::MapViewOfFile(launcher.Section, FILE_MAP_WRITE, 0, 0, sizeof Data)) {
			std::memcpy(view, Data, sizeof Data);
			::UnmapViewOfFile(view);
			answer = ::CreateThread(nullptr, 0, Answer_Game, &launcher, 0, nullptr);
		}
	}

	// The executable's main thread computes chopped from _cinit on
	// (runtime/fpu.h); the static initializers here hold its values.
	FPU::Set_Chop_Mode();
	int const result = System::WinMain(instance, previous, commandLine, show);

	if (answer != nullptr) {
		::SetEvent(launcher.Event); // the thread ends if the game never set it
		::WaitForSingleObject(answer, INFINITE);
		::CloseHandle(answer);
	}
	if (launcher.Section != nullptr) {
		::CloseHandle(launcher.Section);
	}
	if (launcher.Event != nullptr) {
		::CloseHandle(launcher.Event);
	}
	if (mutex != nullptr) {
		::CloseHandle(mutex);
	}
	return result;
}
