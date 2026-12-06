// A page shown in the system's own web browser (wol/shell.h), wave 23w
// (WOL pass, fork C1).

#include "wol/shell.h"

#include "game/globals.h"
#include "graphics/surface.h"
#include "lobby/lobby.h"
#include "platform/process.h"
#include "platform/sleep.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "session/wol.h"
#include "wol/gamestart.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unistd.h>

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
	return 31; // SE_ERR_NOASSOC
}

unsigned WOL::Shell_Wait_For_Input_Idle(void * process, unsigned milliseconds)
{
	return ShellWaitForInputIdleHandler != nullptr ? ShellWaitForInputIdleHandler(process, milliseconds) : 0;
}

int WOL::Shell_Get_Exit_Code(void * process, unsigned * code)
{
	if (ShellGetExitCodeHandler != nullptr) {
		return ShellGetExitCodeHandler(process, code);
	}
	*code = 0;
	return 1;
}

void * WOL::Shell_Get_Top_Window(void * parent)
{
	return ShellGetTopWindowHandler != nullptr ? ShellGetTopWindowHandler(parent) : nullptr;
}

void * WOL::Shell_Get_Foreground_Window()
{
	return ShellGetForegroundWindowHandler != nullptr ? ShellGetForegroundWindowHandler() : nullptr;
}

void * WOL::Shell_Create_Event()
{
	if (ShellCreateEventHandler != nullptr) {
		return ShellCreateEventHandler();
	}
	static unsigned char handles[256];
	static unsigned count = 0;
	return &handles[count++ % sizeof(handles)];
}

// gamemd 0x77DC90 WOL::Launch_Browser(char const *, bool) (?)
void WOL::Launch_Browser(char const * url, bool confirmed)
{
	char file[260] = {};
	Shell_Temporary_Name(file); // 0x7CD460
	std::strncat(file, ".html", sizeof(file) - std::strlen(file) - 1); // 0x82976C
	std::FILE * const stream = std::fopen(file, "w"); // 0x7CA845; 0x82AF10
	bool opened = true;
	if constexpr (Fixes::Enabled) {
		// FIX WOLBrowserFileNull: the executable writes and closes through
		// the null FILE when the file cannot be made; this writes nothing
		// then.
		opened = stream != nullptr;
	}
	if (opened) {
		std::fprintf(stream, "<title>Hi there.</title>"); // 0x7CA7D8; 0x84A4A8, used as the format
		std::fclose(stream); // 0x7CA75B
	}
	char program[264] = {};
	int const found = Shell_Find_Executable(file, nullptr, program); // 0x7E138C
	std::remove(file); // 0x7CD455
	if (found <= 0x20) {
		NetShare::Message_Box(Wonline_Text("TXT_NOBROWSER", 0x5BA), 0, &Service_Pump, false); // 0x84A484; 0x5E2CD0; 0x77D710
		return;
	}
	if (!confirmed
		&& NetShare::Message_Box(Wonline_Text("TXT_LAUNCHBROWSER", 0x576), 4, &Service_Pump, false) != 6) { // 0x84A494
		return;
	}
	char command[272];
	if constexpr (Fixes::Enabled) {
		// FIX WOLBrowserCommandBound: the executable's sprintf writes a long
		// address past the 272-byte command; this cuts it there.
		std::snprintf(command, sizeof(command), "[open] %s", url);
	} else {
		std::sprintf(command, "[open] %s", url); // 0x7C8EF4; 0x829748
	}
	// 0x7E10DC: no flags, the start-up info zeroed (cb 0x44); the thread's
	// handle is never closed.
	void * const process = Platform::Process_Create(program, command, 0, false, nullptr);
	if (process == nullptr) {
		return;
	}
	bool done = false;
	Pump(); // 0x77F900
	Shell_Wait_For_Input_Idle(process, 5000); // 0x7E1418
	do {
		Pump();
		Platform::Sleep_For(500); // 0x7E11F0
		unsigned code;
		if constexpr (Fixes::Enabled) {
			// FIX WOLBrowserExitCodeUnset: when GetExitCodeProcess fails the
			// executable reads the code's uninitialized stack word (garbage
			// C++ cannot reproduce); this reads 0 then.
			code = 0;
		}
		Shell_Get_Exit_Code(process, &code); // 0x7E1188
		if (code != 0x103) { // STILL_ACTIVE
			done = true;
		}
		if (DSurface::IsFocused || Shell_Get_Top_Window(nullptr) == Game::hWnd // 0xA8ED80; 0x7E141C; 0xB73550
			|| Shell_Get_Foreground_Window() == Game::hWnd) { // 0x7E1420
			done = true;
		}
		Pump();
	} while (!done);
	Pump();
	if (Shell_Get_Top_Window(nullptr) != Game::hWnd) {
		Pump();
		Platform::Set_Foreground_Window(Game::hWnd); // 0x7E14D0
		Platform::Show_Window(Game::hWnd, 9); // SW_RESTORE; 0x7E1498
		Pump();
	}
	for (int i = 10; i != 0; --i) {
		Platform::Sleep_For(100);
		Pump();
	}
}
