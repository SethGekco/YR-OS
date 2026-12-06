// Not a conversion: the entry point of the game executable (32-bit
// Windows, built with the mingw toolchain in cmake/). The executable's own
// entry is the C runtime's, which runs the static initializers and calls
// System::WinMain (0x6BB9A0); here the C++ runtime runs them (the library
// is linked whole) and this hands on to the converted WinMain.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "game/winmain.h"

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR commandLine, int show)
{
	// The launcher's part (Ra2md.exe holds this mutex while gamemd runs):
	// CopyProtection::IsLauncherRunning (0x49F5C0) ends the game unless it
	// already exists.
	HANDLE const launcher = ::CreateMutexA(nullptr, FALSE, "48BC11BD-C4D7-466b-8A31-C6ABBAD47B3E"); // 0x81F3E0
	int const result = System::WinMain(instance, previous, commandLine, show);
	if (launcher != nullptr) {
		::CloseHandle(launcher);
	}
	return result;
}
