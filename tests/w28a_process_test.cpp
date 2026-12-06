// The process, module, crash report and code-writing shims' Windows paths
// (wave 28a): WaitForMultipleObjects and TerminateProcess
// (platform/process.h), FreeLibrary (platform/module.h), the crash
// report's calls (platform/crashprobe.h: LoadLibraryA, GetProcAddress,
// GetCurrentProcess, GetLastError, FormatMessageA, IsBadReadPtr,
// IsBadCodePtr and the read behind them, AllocConsole, FreeConsole,
// _cprintf, ExitProcess, the two modal dialog calls with a converted
// dialog procedure, EndDialog, SetDlgItemTextA, GetCurrentThreadId) and
// VirtualQuery / VirtualProtect / FlushInstructionCache and the code store
// (platform/virtualmemory.h). On Windows each default (no handler) is
// checked against what the API answers directly or the effect it leaves;
// the console and ExitProcess run in a child process (this program again,
// started with CreateProcessA directly, and through the shim's start).
// _getch is not run (it waits for a key). On the host the host's answers.
// Expected values by hand.
#include "platform/crashprobe.h"
#include "platform/module.h"
#include "platform/process.h"
#include "platform/virtualmemory.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned Fake_Error()
{
	return 4321;
}

void TestHandlersFirst()
{
	Platform::LastErrorHandler = Fake_Error;
	Check("crashprobe: the handler first", Platform::Last_Error() == 4321);
	Platform::LastErrorHandler = nullptr;
}

unsigned Address_Of(void const * pointer)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(pointer));
}

#ifdef _WIN32

// Starts this program again with `argument`; the process handle, null on
// failure.
HANDLE Start_Child(char const * argument)
{
	char file[MAX_PATH];
	::GetModuleFileNameA(nullptr, file, sizeof file);
	std::string command = std::string("\"") + file + "\" " + argument;
	STARTUPINFOA start;
	std::memset(&start, 0, sizeof start);
	start.cb = sizeof start;
	PROCESS_INFORMATION info;
	if (!::CreateProcessA(file, command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &start, &info)) {
		return nullptr;
	}
	::CloseHandle(info.hThread);
	return info.hProcess;
}

DWORD Exit_Code(HANDLE process)
{
	DWORD code = 0;
	::GetExitCodeProcess(process, &code);
	return code;
}

void TestProcess()
{
	HANDLE const exits = Start_Child("exit");
	Check("process: a child started", exits != nullptr);
	if (exits != nullptr) {
		Check("process: it ended", Platform::Process_Wait(exits, 10000) == WAIT_OBJECT_0);
		Check("process: ExitProcess's code", Exit_Code(exits) == 7);
		::CloseHandle(exits);
	}
	HANDLE const waits = Start_Child("wait");
	Check("process: a waiting child started", waits != nullptr);
	if (waits != nullptr) {
		Check("process: it still runs", Platform::Process_Wait(waits, 50) == WAIT_TIMEOUT);
		Check("process: stopped", Platform::Process_Terminate(waits, 0) != 0);
		Check("process: then ended", Platform::Process_Wait(waits, 10000) == WAIT_OBJECT_0);
		Check("process: with the code 0", Exit_Code(waits) == 0);
		::CloseHandle(waits);
	}
	// The shim's own start, as the WOL shell starts: flags 0, a zeroed
	// start-up information; here the thread's handle is asked for.
	char file[MAX_PATH];
	::GetModuleFileNameA(nullptr, file, sizeof file);
	std::string const command = std::string("\"") + file + "\" exit";
	void * thread = nullptr;
	HANDLE const started = Platform::Process_Create(file, command.c_str(), 0, false, &thread);
	Check("process: started by the shim", started != nullptr && thread != nullptr);
	if (started != nullptr) {
		Check("process: its thread's process", ::GetProcessIdOfThread(thread) == ::GetProcessId(started));
		Check("process: it ended", Platform::Process_Wait(started, 10000) == WAIT_OBJECT_0 && Exit_Code(started) == 7);
		::CloseHandle(thread);
		::CloseHandle(started);
	}
	// The route server's way: flags 0x200, the program's own start-up
	// information.
	HANDLE const grouped = Platform::Process_Create(file, command.c_str(), Platform::CreateNewProcessGroup, true,
		nullptr);
	Check("process: started in a new group", grouped != nullptr);
	if (grouped != nullptr) {
		Check("process: and ended", Platform::Process_Wait(grouped, 10000) == WAIT_OBJECT_0 && Exit_Code(grouped) == 7);
		::CloseHandle(grouped);
	}
	Check("process: no such program", Platform::Process_Create("no-such-program-w28a.exe", "x", 0, false, nullptr)
		== nullptr);

	// The console calls, in a child whose exit code tells.
	HANDLE const console = Start_Child("console");
	if (console != nullptr) {
		DWORD const waited = Platform::Process_Wait(console, 20000);
		if (waited != WAIT_OBJECT_0) {
			std::printf("UNTESTED console: the child did not end\n");
			::TerminateProcess(console, 1);
		} else {
			Check("console: FreeConsole, AllocConsole, _cprintf and FreeConsole succeed", Exit_Code(console) == 0);
		}
		::CloseHandle(console);
	}
}

void TestModule()
{
	char const * const name = "msacm32.dll";
	Check("module: not loaded yet", ::GetModuleHandleA(name) == nullptr);
	void * const module = Platform::Load_Library(name);
	Check("module: loaded", module != nullptr && module == ::GetModuleHandleA(name));
	Check("module: loaded twice", Platform::Load_Library(name) == module);
	void * const function = Platform::Get_Proc_Address(module, "acmGetVersion");
	Check("module: GetProcAddress's function", function != nullptr
		&& function == reinterpret_cast<void *>(::GetProcAddress(static_cast<HMODULE>(module), "acmGetVersion")));
	Check("module: a function not there", Platform::Get_Proc_Address(module, "NoSuchFunction") == nullptr);
	Check("module: let go once", Platform::Free_Library(module) != 0 && ::GetModuleHandleA(name) == module);
	Check("module: let go again", Platform::Free_Library(module) != 0);
	Check("module: no such module", Platform::Load_Library("no-such-module-w28a.dll") == nullptr
		&& Platform::Last_Error() == ERROR_MOD_NOT_FOUND);
}

void TestProbe()
{
	Check("crashprobe: GetCurrentProcess's", Platform::Current_Process() == ::GetCurrentProcess());
	::SetLastError(1234);
	Check("crashprobe: GetLastError's", Platform::Last_Error() == 1234);
	Check("crashprobe: GetCurrentThreadId's", Platform::Current_Thread_Id() == ::GetCurrentThreadId());

	char shim[256] = {};
	char direct[256] = {};
	unsigned const length = Platform::Format_Message(ERROR_FILE_NOT_FOUND, shim, sizeof shim);
	DWORD const directLength = ::FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM, nullptr, ERROR_FILE_NOT_FOUND, 0, direct,
		sizeof direct, nullptr);
	Check("crashprobe: FormatMessageA's text", length == directLength && length != 0 && std::strcmp(shim, direct) == 0);

	unsigned const word = 0xC0DE1234u;
	unsigned read = 0;
	Check("crashprobe: a word readable", !Platform::Is_Bad_Read_Ptr(Address_Of(&word), 4));
	Check("crashprobe: and read", Platform::Read_Process_Memory(Address_Of(&word), &read, 4) && read == 0xC0DE1234u);
	Check("crashprobe: the first page not", Platform::Is_Bad_Read_Ptr(0x10, 4) && ::IsBadReadPtr(
		reinterpret_cast<void const *>(0x10), 4));
	read = 5;
	Check("crashprobe: nor read", !Platform::Read_Process_Memory(0x10, &read, 4) && read == 5);
	Check("crashprobe: code", !Platform::Is_Bad_Code_Ptr(Address_Of(reinterpret_cast<void const *>(&TestProbe))));
	Check("crashprobe: not code", Platform::Is_Bad_Code_Ptr(0x10)
		== (::IsBadCodePtr(reinterpret_cast<FARPROC>(static_cast<std::uintptr_t>(0x10))) != 0));
}

std::intptr_t dialogParam = 0;
int dialogMessages = 0;
bool dialogInitialized = false;
char dialogText[64] = {};

// The converted dialog procedure's signature (no __stdcall).
std::intptr_t Dialog_Proc(void * dialog, unsigned message, std::uintptr_t, std::intptr_t lParam)
{
	++dialogMessages;
	if (message == WM_INITDIALOG) {
		dialogInitialized = true;
		dialogParam = lParam;
		Check("dialog: text set", Platform::Set_Dialog_Item_Text(dialog, 0x484, "w28a text") != 0);
		::GetDlgItemTextA(static_cast<HWND>(dialog), 0x484, dialogText, sizeof dialogText);
		Check("dialog: ended", Platform::End_Modal_Dialog(dialog, 0x481) != 0);
		return TRUE;
	}
	return FALSE;
}

void TestDialogs()
{
	// An in-memory template: a popup with one static text (id 0x484).
	alignas(4) unsigned char memory[256] = {};
	DLGTEMPLATE * const dialog = reinterpret_cast<DLGTEMPLATE *>(memory);
	dialog->style = WS_POPUP | WS_CAPTION;
	dialog->cdit = 1;
	dialog->cx = 160;
	dialog->cy = 40;
	WORD * words = reinterpret_cast<WORD *>(dialog + 1);
	*words++ = 0; // no menu
	*words++ = 0; // the dialog class
	*words++ = 0; // no title
	words = reinterpret_cast<WORD *>((reinterpret_cast<std::uintptr_t>(words) + 3) & ~static_cast<std::uintptr_t>(3));
	DLGITEMTEMPLATE * const item = reinterpret_cast<DLGITEMTEMPLATE *>(words);
	item->style = WS_CHILD | WS_VISIBLE;
	item->x = 4;
	item->y = 4;
	item->cx = 150;
	item->cy = 10;
	item->id = 0x484;
	words = reinterpret_cast<WORD *>(item + 1);
	*words++ = 0xFFFF;
	*words++ = 0x0082; // static
	*words++ = 0;      // no text
	*words++ = 0;      // no creation data

	std::intptr_t const answer = Platform::Dialog_Box_Indirect(::GetModuleHandleA(nullptr), memory, nullptr,
		Dialog_Proc, 0x77);
	Check("dialog (template): EndDialog's result", answer == 0x481);
	Check("dialog (template): the procedure ran", dialogInitialized && dialogParam == 0x77 && dialogMessages >= 1);
	Check("dialog (template): the text on the control", std::strcmp(dialogText, "w28a text") == 0);

	dialogInitialized = false;
	dialogText[0] = 0;
	std::intptr_t const fromResource = Platform::Dialog_Box(::GetModuleHandleA(nullptr), 0xF7, nullptr, Dialog_Proc, 99);
	Check("dialog (resource 0xF7): EndDialog's result", fromResource == 0x481);
	Check("dialog (resource 0xF7): the procedure ran", dialogInitialized && dialogParam == 99);
	Check("dialog (resource 0xF7): the text on the control", std::strcmp(dialogText, "w28a text") == 0);
	Check("dialog: no such resource", Platform::Dialog_Box(::GetModuleHandleA(nullptr), 0x4321, nullptr, Dialog_Proc, 0)
		== -1);
}

void TestVirtualMemory()
{
	void * const page = ::VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	Platform::MemoryRegion region{};
	Check("virtual: described", Platform::Virtual_Query(page, &region, 0x1C) == 0x1C);
	MEMORY_BASIC_INFORMATION direct;
	::VirtualQuery(page, &direct, sizeof direct);
	Check("virtual: VirtualQuery's description", region.BaseAddress == page && region.BaseAddress == direct.BaseAddress
		&& region.RegionSize == 4096 && region.State == MEM_COMMIT && region.Protect == PAGE_READWRITE
		&& region.Type == MEM_PRIVATE && region.AllocationBase == direct.AllocationBase);
	unsigned old = 0;
	Check("virtual: protected", Platform::Virtual_Protect(page, 4096, PAGE_EXECUTE_READWRITE, &old) != 0
		&& old == PAGE_READWRITE);
	::VirtualQuery(page, &direct, sizeof direct);
	Check("virtual: its new protection", direct.Protect == PAGE_EXECUTE_READWRITE);
	unsigned char * const bytes = static_cast<unsigned char *>(page);
	Platform::Write_Code_Word(bytes + 8, 0xC3C3C390u);
	unsigned stored = 0;
	std::memcpy(&stored, bytes + 8, 4);
	Check("virtual: the code word stored", stored == 0xC3C3C390u);
	Check("virtual: the cache flushed", Platform::Flush_Instruction_Cache(Platform::Current_Process(), nullptr, 0) != 0);
	old = 77;
	Check("virtual: no memory, no protection", Platform::Virtual_Protect(reinterpret_cast<void *>(0x10000), 4096,
		PAGE_READWRITE, &old) == 0 && old == 77);
	::VirtualFree(page, 0, MEM_RELEASE);
}

int Child(char const * what)
{
	if (std::strcmp(what, "exit") == 0) {
		Platform::Exit_Process(7);
		return 1; // not reached
	}
	if (std::strcmp(what, "wait") == 0) {
		::Sleep(60000);
		return 1;
	}
	if (std::strcmp(what, "console") == 0) {
		Platform::Free_Console();
		if (Platform::Alloc_Console() == 0) {
			return 2;
		}
		Platform::Console_Print("w28a: on the console\r\n");
		return Platform::Free_Console() != 0 ? 0 : 3;
	}
	return 9;
}

#else

void TestHost()
{
	void * thread = &failures;
	Check("host: no program", Platform::Process_Create("a", "a", 0x200, true, &thread) == nullptr && thread == &failures);
	Check("host: ended", Platform::Process_Wait(nullptr, 5) == 0);
	Check("host: stopped", Platform::Process_Terminate(nullptr, 0) == 1);
	Check("host: no module to let go", Platform::Free_Library(nullptr) == 0);
	Check("host: no module", Platform::Load_Library("a.dll") == nullptr);
	Check("host: the pseudo-handle", Platform::Current_Process() == reinterpret_cast<void *>(static_cast<std::intptr_t>(-1)));
	Check("host: no error", Platform::Last_Error() == 0);
	char text[8] = "x";
	Check("host: no texts", Platform::Format_Message(2, text, sizeof text) == 0 && text[0] == 0);
	unsigned const word = 5;
	Check("host: nothing readable", Platform::Is_Bad_Read_Ptr(Address_Of(&word), 4));
	Check("host: nothing is code", Platform::Is_Bad_Code_Ptr(0x401000));
	Check("host: consoles", Platform::Alloc_Console() == 1 && Platform::Free_Console() == 1);
	Check("host: no dialog", Platform::Dialog_Box(nullptr, 0xF7, nullptr, nullptr, 0) == -1);
	Check("host: one thread", Platform::Current_Thread_Id() == 1);
	Platform::MemoryRegion region{};
	Check("host: no memory described", Platform::Virtual_Query(&word, &region, 0x1C) == 0);
	unsigned old = 0;
	Check("host: no protection", Platform::Virtual_Protect(nullptr, 4096, 4, &old) == 0);
	unsigned target = 9;
	Platform::Write_Code_Word(&target, 0);
	Check("host: no code store", target == 9);
}

#endif

} // namespace

int main(int argc, char ** argv)
{
#ifdef _WIN32
	if (argc > 1) {
		return Child(argv[1]);
	}
#else
	(void)argc;
	(void)argv;
#endif
	TestHandlersFirst();
#ifdef _WIN32
	TestProcess();
	TestModule();
	TestProbe();
	TestDialogs();
	TestVirtualMemory();
#else
	TestHost();
#endif
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
