// Platform shim, not a conversion: the C runtime, SHELL32, KERNEL32 and
// USER32 calls of wol/shell.h, kept apart from the conversions so that
// only this file includes the SDK's headers (wave 28d).

#include "wol/shell.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <shellapi.h>
#endif

char * (*WOL::ShellTemporaryNameHandler)(char * buffer) = nullptr;
int (*WOL::ShellFindExecutableHandler)(char const * file, char const * directory, char * program) = nullptr;
unsigned (*WOL::ShellWaitForInputIdleHandler)(void * process, unsigned milliseconds) = nullptr;
int (*WOL::ShellGetExitCodeHandler)(void * process, unsigned * code) = nullptr;
void * (*WOL::ShellGetTopWindowHandler)(void * parent) = nullptr;
void * (*WOL::ShellGetForegroundWindowHandler)() = nullptr;
void * (*WOL::ShellCreateEventHandler)() = nullptr;

char * WOL::Shell_Temporary_Name(char * buffer)
{
	if (ShellTemporaryNameHandler != nullptr) {
		return ShellTemporaryNameHandler(buffer);
	}
#ifdef _WIN32
	// The C runtime's (MSVC's names, "\\s1c8.": relative to the current
	// drive's root).
	return std::tmpnam(buffer); // 0x7CD460
#endif
	static unsigned count = 0;
	char const * directory = std::getenv("TMPDIR");
	if (directory == nullptr || directory[0] == '\0') {
		directory = "/tmp";
	}
	std::snprintf(buffer, 260, "%s/wws%ld_%u", directory, static_cast<long>(getpid()), ++count);
	return buffer;
}

int WOL::Shell_Find_Executable(char const * file, char const * directory, char * program)
{
	if (ShellFindExecutableHandler != nullptr) {
		return ShellFindExecutableHandler(file, directory, program);
	}
#ifdef _WIN32
	return static_cast<int>(reinterpret_cast<std::intptr_t>(::FindExecutableA(file, directory, program))); // 0x7E138C
#endif
	return 31; // SE_ERR_NOASSOC
}

unsigned WOL::Shell_Wait_For_Input_Idle(void * process, unsigned milliseconds)
{
	if (ShellWaitForInputIdleHandler != nullptr) {
		return ShellWaitForInputIdleHandler(process, milliseconds);
	}
#ifdef _WIN32
	return ::WaitForInputIdle(process, milliseconds); // 0x7E1418
#else
	return 0;
#endif
}

int WOL::Shell_Get_Exit_Code(void * process, unsigned * code)
{
	if (ShellGetExitCodeHandler != nullptr) {
		return ShellGetExitCodeHandler(process, code);
	}
#ifdef _WIN32
	static_assert(sizeof(unsigned) == sizeof(DWORD), "the code is a DWORD");
	return ::GetExitCodeProcess(process, reinterpret_cast<DWORD *>(code)); // 0x7E1188
#endif
	*code = 0;
	return 1;
}

void * WOL::Shell_Get_Top_Window(void * parent)
{
	if (ShellGetTopWindowHandler != nullptr) {
		return ShellGetTopWindowHandler(parent);
	}
#ifdef _WIN32
	return ::GetTopWindow(static_cast<HWND>(parent)); // 0x7E141C
#else
	return nullptr;
#endif
}

void * WOL::Shell_Get_Foreground_Window()
{
	if (ShellGetForegroundWindowHandler != nullptr) {
		return ShellGetForegroundWindowHandler();
	}
#ifdef _WIN32
	return ::GetForegroundWindow(); // 0x7E1420
#else
	return nullptr;
#endif
}

void * WOL::Shell_Create_Event()
{
	if (ShellCreateEventHandler != nullptr) {
		return ShellCreateEventHandler();
	}
#ifdef _WIN32
	// No security attributes, auto-reset, not signalled, no name (0x786390).
	return ::CreateEventA(nullptr, FALSE, FALSE, nullptr); // 0x7E1168
#endif
	static unsigned char handles[256];
	static unsigned count = 0;
	return &handles[count++ % sizeof(handles)];
}
