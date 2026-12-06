// The crash report's shim (platform/crashprobe.h).

#include "platform/crashprobe.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>

#include <conio.h>
#include <cstring>
#include <map>
#include <mutex>
#endif

namespace Platform {

void * (*LoadLibraryHandler)(char const * name) = nullptr;
void * (*GetProcAddressHandler)(void * module, char const * name) = nullptr;
unsigned (*LastErrorHandler)() = nullptr;
unsigned (*FormatMessageHandler)(unsigned error, char * buffer, unsigned size) = nullptr;
bool (*ReadProcessMemoryHandler)(unsigned address, void * out, unsigned size) = nullptr;
bool (*IsCodeHandler)(unsigned address) = nullptr;
int (*AllocConsoleHandler)() = nullptr;
int (*FreeConsoleHandler)() = nullptr;
void (*ConsolePrintHandler)(char const * text) = nullptr;
int (*ConsoleGetKeyHandler)() = nullptr;
void (*ExitProcessHandler)(unsigned exitCode) = nullptr;
std::intptr_t (*DialogBoxIndirectHandler)(void * instance, void const * dialogTemplate, void * parent,
	DialogProc proc, std::intptr_t param) = nullptr;
std::intptr_t (*DialogBoxHandler)(void * instance, unsigned id, void * parent, DialogProc proc,
	std::intptr_t param) = nullptr;
int (*EndModalDialogHandler)(void * dialog, std::intptr_t result) = nullptr;
int (*SetDialogItemTextHandler)(void * dialog, int id, char const * text) = nullptr;
unsigned (*CurrentThreadIdHandler)() = nullptr;

#ifdef _WIN32

namespace {

void * Address(unsigned address)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(address));
}

// The dialog procedures the system calls back keep their converted
// signature: one __stdcall trampoline hands each message on. A dialog is
// bound to its procedure by its first message (WM_SETFONT or
// WM_INITDIALOG come before the dialog call returns a handle), from the
// procedure of the dialog this thread is making.
thread_local DialogProc Making = nullptr;

std::mutex & Dialogs_Lock()
{
	static std::mutex lock;
	return lock;
}

std::map<HWND, DialogProc> & Dialogs()
{
	static std::map<HWND, DialogProc> dialogs;
	return dialogs;
}

INT_PTR CALLBACK Dialog_Trampoline(HWND dialog, UINT message, WPARAM wParam, LPARAM lParam)
{
	DialogProc proc = nullptr;
	{
		std::lock_guard<std::mutex> const hold(Dialogs_Lock());
		auto const found = Dialogs().find(dialog);
		if (found != Dialogs().end()) {
			proc = found->second;
		} else if (Making != nullptr) {
			proc = Making;
			Dialogs()[dialog] = proc;
		}
	}
	if (proc == nullptr) {
		return FALSE;
	}
	INT_PTR const result = proc(dialog, message, wParam, lParam);
	if (message == WM_NCDESTROY) {
		std::lock_guard<std::mutex> const hold(Dialogs_Lock());
		Dialogs().erase(dialog);
	}
	return result;
}

// Making set for the length of one modal dialog (nested ones put back the
// outer procedure).
class Make_Dialog
{
public:
	explicit Make_Dialog(DialogProc proc) : Outer(Making) { Making = proc; }
	~Make_Dialog() { Making = Outer; }
	Make_Dialog(Make_Dialog const &) = delete;
	Make_Dialog & operator=(Make_Dialog const &) = delete;

private:
	DialogProc Outer;
};

} // namespace

#endif

void * Load_Library(char const * name)
{
	if (LoadLibraryHandler != nullptr) {
		return LoadLibraryHandler(name);
	}
#ifdef _WIN32
	return ::LoadLibraryA(name); // 0x7E1220
#else
	return nullptr;
#endif
}

void * Get_Proc_Address(void * module, char const * name)
{
	if (GetProcAddressHandler != nullptr) {
		return GetProcAddressHandler(module, name);
	}
#ifdef _WIN32
	return reinterpret_cast<void *>(::GetProcAddress(static_cast<HMODULE>(module), name)); // 0x7E1250
#else
	return nullptr;
#endif
}

void * Current_Process()
{
#ifdef _WIN32
	return ::GetCurrentProcess(); // 0x7E11A4
#else
	return reinterpret_cast<void *>(static_cast<std::intptr_t>(-1));
#endif
}

unsigned Last_Error()
{
	if (LastErrorHandler != nullptr) {
		return LastErrorHandler();
	}
#ifdef _WIN32
	return ::GetLastError(); // 0x7E1200
#else
	return 0;
#endif
}

unsigned Format_Message(unsigned error, char * buffer, unsigned size)
{
	if (FormatMessageHandler != nullptr) {
		return FormatMessageHandler(error, buffer, size);
	}
#ifdef _WIN32
	// FORMAT_MESSAGE_FROM_SYSTEM, no source, language 0, no arguments.
	return ::FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM, nullptr, error, 0, buffer, size, nullptr); // 0x7E1204
#else
	if (size != 0) {
		buffer[0] = '\0';
	}
	return 0;
#endif
}

bool Read_Process_Memory(unsigned address, void * out, unsigned size)
{
	if (ReadProcessMemoryHandler != nullptr) {
		return ReadProcessMemoryHandler(address, out, size);
	}
#ifdef _WIN32
	// The executable's own read (*p) of its own memory, after the probe.
	if (::IsBadReadPtr(Address(address), size)) {
		return false;
	}
	std::memcpy(out, Address(address), size);
	return true;
#else
	return false;
#endif
}

bool Is_Bad_Read_Ptr(unsigned address, unsigned size)
{
#ifdef _WIN32
	if (ReadProcessMemoryHandler == nullptr) {
		return ::IsBadReadPtr(Address(address), size) != 0; // 0x7E115C
	}
#endif
	unsigned char scratch[16];
	// The callers ask for 1 and 4 bytes; a larger probe is read in pieces.
	for (unsigned done = 0; done < size; done += sizeof(scratch)) {
		unsigned const piece = size - done < sizeof(scratch) ? size - done : static_cast<unsigned>(sizeof(scratch));
		if (!Read_Process_Memory(address + done, scratch, piece)) {
			return true;
		}
	}
	return false;
}

bool Is_Bad_Code_Ptr(unsigned address)
{
	if (IsCodeHandler != nullptr) {
		return !IsCodeHandler(address);
	}
#ifdef _WIN32
	return ::IsBadCodePtr(reinterpret_cast<FARPROC>(Address(address))) != 0; // 0x7E11B4
#else
	return true;
#endif
}

int Alloc_Console()
{
	if (AllocConsoleHandler != nullptr) {
		return AllocConsoleHandler();
	}
#ifdef _WIN32
	return ::AllocConsole(); // 0x7E1218
#else
	return 1;
#endif
}

int Free_Console()
{
	if (FreeConsoleHandler != nullptr) {
		return FreeConsoleHandler();
	}
#ifdef _WIN32
	return ::FreeConsole(); // 0x7E1210
#else
	return 1;
#endif
}

void Console_Print(char const * text)
{
	if (ConsolePrintHandler != nullptr) {
		ConsolePrintHandler(text);
		return;
	}
#ifdef _WIN32
	// The executable passes the text as the format; its texts hold no
	// '%', so it is printed as it is.
	::_cprintf("%s", text); // 0x7DD4F4
#else
	std::fputs(text, stderr);
#endif
}

int Console_Get_Key()
{
	if (ConsoleGetKeyHandler != nullptr) {
		return ConsoleGetKeyHandler();
	}
#ifdef _WIN32
	return ::_getch(); // 0x7DD1D7
#else
	return 0;
#endif
}

void Exit_Process(unsigned exitCode)
{
	if (ExitProcessHandler != nullptr) {
		ExitProcessHandler(exitCode);
		return;
	}
#ifdef _WIN32
	::ExitProcess(exitCode); // 0x7E1214
#else
	std::_Exit(static_cast<int>(exitCode));
#endif
}

std::intptr_t Dialog_Box_Indirect(void * instance, void const * dialogTemplate, void * parent, DialogProc proc,
	std::intptr_t param)
{
	if (DialogBoxIndirectHandler != nullptr) {
		return DialogBoxIndirectHandler(instance, dialogTemplate, parent, proc, param);
	}
#ifdef _WIN32
	Make_Dialog const making(proc);
	return ::DialogBoxIndirectParamA(static_cast<HINSTANCE>(instance),
		static_cast<DLGTEMPLATE const *>(dialogTemplate), static_cast<HWND>(parent), Dialog_Trampoline,
		param); // 0x7E13D8
#else
	return -1;
#endif
}

std::intptr_t Dialog_Box(void * instance, unsigned id, void * parent, DialogProc proc, std::intptr_t param)
{
	if (DialogBoxHandler != nullptr) {
		return DialogBoxHandler(instance, id, parent, proc, param);
	}
#ifdef _WIN32
	Make_Dialog const making(proc);
	return ::DialogBoxParamA(static_cast<HINSTANCE>(instance), MAKEINTRESOURCEA(id), static_cast<HWND>(parent),
		Dialog_Trampoline, param); // 0x7E13D4
#else
	return -1;
#endif
}

int End_Modal_Dialog(void * dialog, std::intptr_t result)
{
	if (EndModalDialogHandler != nullptr) {
		return EndModalDialogHandler(dialog, result);
	}
#ifdef _WIN32
	return ::EndDialog(static_cast<HWND>(dialog), result); // 0x7E13C8
#else
	return 1;
#endif
}

int Set_Dialog_Item_Text(void * dialog, int id, char const * text)
{
	if (SetDialogItemTextHandler != nullptr) {
		return SetDialogItemTextHandler(dialog, id, text);
	}
#ifdef _WIN32
	return ::SetDlgItemTextA(static_cast<HWND>(dialog), id, text); // 0x7E13D0
#else
	return 1;
#endif
}

unsigned Current_Thread_Id()
{
	if (CurrentThreadIdHandler != nullptr) {
		return CurrentThreadIdHandler();
	}
#ifdef _WIN32
	return ::GetCurrentThreadId(); // 0x7E11D0
#else
	return 1;
#endif
}

} // namespace Platform
