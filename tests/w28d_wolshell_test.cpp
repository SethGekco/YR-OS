// The online code's KERNEL32, SHELL32 and USER32 shims on Windows (wave
// 28d): wol/channellist.h (WaitForMultipleObjects, ResetEvent) and
// wol/shell.h (tmpnam, FindExecutableA, WaitForInputIdle,
// GetExitCodeProcess, GetTopWindow, GetForegroundWindow, CreateEventA).
// On Windows each default is checked against what the API answers
// directly or the state it leaves (an event's signal); on the host the
// stand-ins' answers. The handlers answer first everywhere. Expected
// values by hand.
#include "wol/channellist.h"
#include "wol/shell.h"
#include "w28d_common.h"

#include <cstdio>
#include <cstring>
#include <string>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <shellapi.h>
#endif

using W28d::Check;
using W28d::Mutate;

namespace {

void TestHandlersFirst()
{
	WOL::WaitEventsHandler = [](void * const *, unsigned count, unsigned) { return count + 1; };
	WOL::ShellGetTopWindowHandler = [](void *) { return static_cast<void *>(&WOL::WaitEventsHandler); };
	Check("handler: first", WOL::Wait_Events(nullptr, 4, 0) == 5
		&& WOL::Shell_Get_Top_Window(nullptr) == static_cast<void *>(&WOL::WaitEventsHandler));
	WOL::WaitEventsHandler = nullptr;
	WOL::ShellGetTopWindowHandler = nullptr;
}

#ifdef _WIN32

void TestEvents()
{
	void * const events[2] = {WOL::Shell_Create_Event(), WOL::Shell_Create_Event()};
	Check("CreateEventA: two events", events[0] != nullptr && events[1] != nullptr && events[0] != events[1]);
	Check("wait: none signalled", WOL::Wait_Events(events, 2, 0) == WAIT_TIMEOUT);
	::SetEvent(events[1]);
	Check("wait: the second", WOL::Wait_Events(events, 2, 0) == WAIT_OBJECT_0 + 1 + Mutate);
	Check("wait: auto-reset", WOL::Wait_Events(events, 2, 0) == WAIT_TIMEOUT);
	::SetEvent(events[0]);
	Check("ResetEvent: cleared", WOL::Reset_Event(events[0]) && WOL::Wait_Events(events, 2, 0) == WAIT_TIMEOUT);
	::CloseHandle(events[0]);
	::CloseHandle(events[1]);
	Check("ResetEvent: a closed handle", !WOL::Reset_Event(events[0]));
}

void TestShell()
{
	unsigned code = 0;
	Check("GetExitCodeProcess: running", WOL::Shell_Get_Exit_Code(::GetCurrentProcess(), &code) != 0 && code == STILL_ACTIVE);
	Check("WaitForInputIdle: as the API", WOL::Shell_Wait_For_Input_Idle(::GetCurrentProcess(), 0)
		== ::WaitForInputIdle(::GetCurrentProcess(), 0));
	Check("GetTopWindow: as the API", WOL::Shell_Get_Top_Window(nullptr) == ::GetTopWindow(nullptr));
	Check("GetForegroundWindow: as the API", WOL::Shell_Get_Foreground_Window() == ::GetForegroundWindow());

	char first[260] = {};
	char second[260] = {};
	Check("tmpnam: names", WOL::Shell_Temporary_Name(first) == first && WOL::Shell_Temporary_Name(second) == second
		&& first[0] != '\0' && std::strcmp(first, second) != 0);
	char direct[260] = {};
	std::tmpnam(direct);
	char const * const slash = std::strrchr(first, '\\');
	Check("tmpnam: the runtime's form", slash != nullptr
		&& std::strncmp(first, direct, static_cast<std::size_t>(slash - first + 1)) == 0);

	char temp[MAX_PATH];
	::GetTempPathA(sizeof temp, temp);
	char page[MAX_PATH];
	std::snprintf(page, sizeof page, "%sopenyr-w28d-%lu.html", temp, ::GetCurrentProcessId());
	if (std::FILE * const file = std::fopen(page, "w")) {
		std::fputs("<title>Hi there.</title>", file);
		std::fclose(file);
	}
	char program[MAX_PATH] = {};
	char directProgram[MAX_PATH] = {};
	int const found = WOL::Shell_Find_Executable(page, nullptr, program);
	int const directFound = static_cast<int>(reinterpret_cast<INT_PTR>(::FindExecutableA(page, nullptr, directProgram)));
	Check("FindExecutableA: as the API", found == directFound && (found <= 32 || std::strcmp(program, directProgram) == 0));
	std::remove(page);
}

#else

void TestHost()
{
	void * const events[2] = {WOL::Shell_Create_Event(), WOL::Shell_Create_Event()};
	Check("host: events", events[0] != nullptr && events[0] != events[1]);
	Check("host: the wait fails", WOL::Wait_Events(events, 2, 0) == 0xFFFFFFFFu - Mutate && !WOL::Reset_Event(events[0]));
	unsigned code = 7;
	Check("host: the program ended", WOL::Shell_Get_Exit_Code(nullptr, &code) == 1 && code == 0);
	char program[260] = {};
	char name[260] = {};
	Check("host: no browser", WOL::Shell_Find_Executable("x.html", nullptr, program) == 31
		&& WOL::Shell_Wait_For_Input_Idle(nullptr, 5000) == 0 && WOL::Shell_Get_Top_Window(nullptr) == nullptr
		&& WOL::Shell_Get_Foreground_Window() == nullptr && WOL::Shell_Temporary_Name(name) == name && name[0] != '\0');
}

#endif

} // namespace

int main()
{
	TestHandlersFirst();
#ifdef _WIN32
	TestEvents();
	TestShell();
#else
	TestHost();
#endif
	return W28d::Result("w28d_wolshell_test");
}
