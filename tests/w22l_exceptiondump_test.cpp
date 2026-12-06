// The crash report's text (wave 22b, lower range): Exceptions::
// Dump_Exception_Info over a made-up exception, with the symbol helper and
// the crashed process's memory given by the platform shim's handlers
// (platform/crashprobe.h, new in this wave). Expected text by hand from the
// disassembly's format strings; the version, build and processor lines
// are those the converted callees give (each pinned by its own test).
// The filter (0x4C8FE0), the dialog (0x4C84E0) and its procedure
// (0x4C83E0) over the same shim's console, dialog and thread handlers; the
// filter writes except.txt into this test's own directory.
// VERIFIES 0x4C85E0
// VERIFIES 0x4C8FE0
// VERIFIES 0x4C84E0
// VERIFIES 0x4C83E0
#include "w24u_b_standins.h" // the input manager the game always has (FIX UIFocusNoInputManager)
#include "game/buildinfo.h"
#include "game/exceptiondump.h"
#include "game/game.h"
#include "game/versionclass.h"
#include "platform/crashprobe.h"
#include "platform/module.h"
#include "platform/file.h"
#include "platform/mouse.h"
#include "platform/osversion.h"
#include "platform/sleep.h"
#include "platform/systeminfo.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "graphics/surface.h"
#include "game/globals.h"
#include "runtime/structures.h"
#include "ui/ui.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::vector<std::string> calls;

// The made-up process: 30 readable bytes at EIP (0x401010), three
// readable dwords at ESP (0x12FF00); 0x401000 .. 0x402000 is code.
unsigned char codeBytes[30];
unsigned stack[3] = {0x00401234u, 0x00ABCDEFu, 0x00401000u};
bool everyStackWord = false; // the 0xFFFF test: 1,024 readable code words
char longName[101];

bool ReadMemory(unsigned address, void * out, unsigned size)
{
	if (address >= 0x401010u && address + size <= 0x401010u + sizeof(codeBytes)) {
		std::memcpy(out, codeBytes + (address - 0x401010u), size);
		return true;
	}
	if (everyStackWord && address >= 0x12FF00u && address + size <= 0x12FF00u + 0x1000u) {
		unsigned const value = 0x00401500u;
		std::memcpy(out, &value, size);
		return true;
	}
	if (address >= 0x12FF00u && address + size <= 0x12FF00u + sizeof(stack)) {
		std::memcpy(out, reinterpret_cast<unsigned char *>(stack) + (address - 0x12FF00u), size);
		return true;
	}
	return false;
}

bool IsCode(unsigned address)
{
	return address >= 0x401000u && address < 0x402000u;
}

int module = 0;

void * LoadLibrary(char const * name)
{
	calls.push_back(std::string("load ") + name);
	return &module;
}

// The helper's functions are __stdcall on 32-bit Windows
// (platform/systemcall.h), the stand-ins too.
int OPENYR_SYSTEM_CALL SymCleanup(void * process)
{
	calls.push_back(process == Platform::Current_Process() ? "cleanup" : "cleanup?");
	return 1;
}

bool initializes = true;

int OPENYR_SYSTEM_CALL SymGetSymFromAddr(void *, unsigned address, unsigned * displacement, Exceptions::Symbol * symbol)
{
	calls.push_back("symbol " + std::to_string(address) + " " + std::to_string(symbol->SizeOfStruct) + " "
		+ std::to_string(symbol->MaxNameLength) + " " + std::to_string(symbol->Address));
	if (!initializes) {
		return 0; // as the helper does before SymInitialize
	}
	if (address == 0x401010u) {
		std::strcpy(symbol->Name, "Crash");
		*displacement = 0x10;
		return 1;
	}
	if (address == 0x401234u) {
		std::strcpy(symbol->Name, "Main");
		*displacement = 0x34;
		return 1;
	}
	if (address == 0x401500u) {
		std::strcpy(symbol->Name, longName);
		*displacement = 1;
		return 1;
	}
	return 0;
}

int OPENYR_SYSTEM_CALL SymInitialize(void * process, char const * path, int invade)
{
	calls.push_back(std::string("initialize") + (process == Platform::Current_Process() ? "" : "?")
		+ (path == nullptr ? " null " : " path ") + std::to_string(invade));
	return initializes ? 1 : 0;
}

std::string loadedPath;

unsigned OPENYR_SYSTEM_CALL SymLoadModule(void *, void * file, char const * image, char const * name, unsigned base, unsigned size)
{
	loadedPath = image;
	calls.push_back(std::string("load module") + (file == nullptr && name == nullptr && base == 0 && size == 0 ? "" : "?"));
	return 0x400000u;
}

unsigned OPENYR_SYSTEM_CALL SymSetOptions(unsigned options)
{
	calls.push_back("options " + std::to_string(options));
	return options;
}

int OPENYR_SYSTEM_CALL SymUnloadModule(void *, unsigned base)
{
	calls.push_back("unload " + std::to_string(base));
	return 1;
}

void * GetProc(void * library, char const * name)
{
	if (library != &module) {
		return nullptr;
	}
	std::string const which(name);
	calls.push_back("proc " + which);
	if (which == "SymCleanup") return reinterpret_cast<void *>(&SymCleanup);
	if (which == "SymGetSymFromAddr") return reinterpret_cast<void *>(&SymGetSymFromAddr);
	if (which == "SymInitialize") return reinterpret_cast<void *>(&SymInitialize);
	if (which == "SymLoadModule") return reinterpret_cast<void *>(&SymLoadModule);
	if (which == "SymSetOptions") return reinterpret_cast<void *>(&SymSetOptions);
	if (which == "SymUnloadModule") return reinterpret_cast<void *>(&SymUnloadModule);
	return nullptr;
}

int FreeLibrary(void * library)
{
	calls.push_back(library == &module ? "free" : "free?");
	return 1;
}

Exceptions::Context32 MakeContext()
{
	Exceptions::Context32 context;
	context.Eip = 0x401010u;
	context.Esp = 0x12FF00u;
	context.Ebp = 0x12FF40u;
	context.Eax = 1;
	context.Ebx = 2;
	context.Ecx = 3;
	context.Edx = 4;
	context.Esi = 5;
	context.Edi = 6;
	context.EFlags = 0x246;
	context.SegCs = 0x1B;
	context.SegSs = 0x23;
	context.SegDs = 0x23;
	context.SegEs = 0x23;
	context.SegFs = 0x3B;
	context.SegGs = 0;
	return context;
}

// The version, build, processor and register lines, as the converted
// callees give them.
std::string Middle()
{
	char line[0x100];
	std::string text;
	std::snprintf(line, sizeof(line), "\r\nVersion %s\r\n", Product_Version_Text());
	text += line;
	std::snprintf(line, sizeof(line), "Internal Version %s\r\n", VersionClass::Instance.Version_Name());
	text += line;
	char date[0x80] = {};
	BuildInfo::Date(date, 0x80);
	char builder[0x80];
	char number[0x80];
	char const * const by = BuildInfo::Builder_Name(builder, 0x80);
	std::snprintf(line, sizeof(line), "Release Build: %s by %s - %s\r\n", BuildInfo::Number_Text(number, 0x80), by, date);
	text += line;
	int family = 5;
	bool mmx = false;
	Game::IdentifyProcessor(&family, &mmx, nullptr, 0);
	std::snprintf(line, sizeof(line), "CPU %s, MMX %s, Vendor: Not available\r\n", Game::Processor_Name(),
		mmx ? "Yes" : "No");
	text += line;
	text += "\r\nDetails:\r\n"
		"Eip:00401010\tEsp:0012FF00\tEbp:0012FF40\r\n"
		"Eax:00000001\tEbx:00000002\tEcx:00000003\r\n"
		"Edx:00000004\tEsi:00000005\tEdi:00000006\r\n"
		"EFlags:00000246 \r\n"
		"CS:001b  SS:0023  DS:0023  ES:0023  FS:003b  GS:0000\r\n";
	return text;
}

std::string Unreadable(unsigned from, int count)
{
	std::string text;
	char line[32];
	for (int i = 0; i < count; ++i) {
		std::snprintf(line, sizeof(line), "%08X: ????????\r\n", from + 4u * static_cast<unsigned>(i));
		text += line;
	}
	return text;
}

std::string const AccessDescription = "Error code: EXCEPTION_ACCESS_VIOLATION\r\r\nDescription: The thread tried to "
	"read from or write to a virtual address for which it does not have the appropriate access.\r\n";

void TestBare()
{
	// No helper and no memory: an access violation (written) at a bad EIP.
	// The host's answers without handlers; on Windows, where the defaults
	// are the real calls (IMAGEHLP.DLL loads, this program's memory reads),
	// handlers stand for a system without either.
#ifdef _WIN32
	Platform::LoadLibraryHandler = [](char const *) -> void * { return nullptr; };
	Platform::ReadProcessMemoryHandler = [](unsigned, void *, unsigned) { return false; };
	Platform::IsCodeHandler = [](unsigned) { return false; };
#endif
	Exceptions::Record32 record;
	record.Code = 0xC0000005u;
	record.Information[0] = 1;
	record.Information[1] = 0x1234;
	Exceptions::Context32 const context = MakeContext();
	Exceptions::Pointers32 const pointers{&record, &context};
	std::strcpy(Exceptions::Text, "left over");
	Exceptions::Dump_Exception_Info(&pointers);

	std::string bytes = "\r\nBytes at CS:EIP (00401010)  : ";
	for (int i = 0; i < 32; ++i) {
		bytes += "?? ";
	}
	bytes += "\r\n\r\n";
	// The address line twice: EIP is not code, so the line is not
	// rewritten before it is appended.
	std::string const expected = AccessDescription + "Access address:00001234 was written to.\r\n"
		+ "Access address:00001234 " + Middle() + bytes + "Stack dump (* indicates possible code address) :\r\n"
		+ Unreadable(0x12FF00u, 0x400) + "\r\n\r\n";
	Check("bare: the text", Exceptions::Text == expected);
	if (Exceptions::Text != expected) {
		std::printf("got %zu bytes, expected %zu\n", std::strlen(Exceptions::Text), expected.size());
	}

	// Read from (kind 0).
	record.Information[0] = 0;
	Exceptions::Dump_Exception_Info(&pointers);
	Check("bare: read from", std::strstr(Exceptions::Text, "Access address:00001234 was read from.\r\n") != nullptr);
#ifdef _WIN32
	Platform::LoadLibraryHandler = nullptr;
	Platform::ReadProcessMemoryHandler = nullptr;
	Platform::IsCodeHandler = nullptr;
#endif
}

void TestHelped()
{
	Platform::LoadLibraryHandler = LoadLibrary;
	Platform::GetProcAddressHandler = GetProc;
	Platform::FreeLibraryHandler = FreeLibrary;
	Platform::ReadProcessMemoryHandler = ReadMemory;
	Platform::IsCodeHandler = IsCode;
	for (unsigned i = 0; i < sizeof(codeBytes); ++i) {
		codeBytes[i] = static_cast<unsigned char>(0x90 + i);
	}

	// An integer division by zero at a known EIP.
	Exceptions::Record32 record;
	record.Code = 0xC0000094u;
	Exceptions::Context32 const context = MakeContext();
	Exceptions::Pointers32 const pointers{&record, &context};
	calls.clear();
	Exceptions::Dump_Exception_Info(&pointers);

	char path[0x104] = {};
	Platform::Module_File_Name(path, 0x104);
	Check("helped: the module's file", loadedPath == path);
	std::vector<std::string> const order{"load IMAGEHLP.DLL", "proc SymCleanup", "proc SymGetSymFromAddr",
		"proc SymInitialize", "proc SymLoadModule", "proc SymSetOptions", "proc SymUnloadModule", "proc StackWalk",
		"proc SymFunctionTableAccess", "proc SymGetModuleBaseType", "options 4", "initialize null 0", "options 6",
		"load module", "symbol 4198416 24 232 4198416", "symbol 4198964 256 128 4198964",
		"symbol 4198400 256 128 4198400", "cleanup", "unload 0", "free"};
	Check("helped: the calls", calls == order);
	if (calls != order) {
		for (std::string const & call : calls) {
			std::printf("  %s\n", call.c_str());
		}
	}

	std::string bytes = "\r\nBytes at CS:EIP (00401010)  : ";
	char hex[8];
	for (unsigned i = 0; i < sizeof(codeBytes); ++i) {
		std::snprintf(hex, sizeof(hex), "%02X ", codeBytes[i]);
		bytes += hex;
	}
	bytes += "?? ?? \r\n\r\n";
	std::string const expected = std::string("Error code: EXCEPTION_INT_DIVIDE_BY_ZERO\r\r\nDescription: The thread "
		"tried to divide an integer value by an integer divisor of zero.\r\n")
		+ "Exception occurred at 00401010 - Crash + 00000010\r\n" + Middle() + bytes
		+ "Stack dump (* indicates possible code address) :\r\n" + "0012FF00: 00401234 - Main + 00000034\r\n"
		+ "0012FF04: 00ABCDEF DATA_PTR\r\n" + "0012FF08: 00401000\r\n" + Unreadable(0x12FF0Cu, 0x400 - 3) + "\r\n\r\n";
	Check("helped: the text", Exceptions::Text == expected);

	// An unknown code; the symbols do not initialize: no module, no
	// symbol lookups, code words marked " *", no clean-up.
	record.Code = 0x12345678u;
	initializes = false;
	calls.clear();
	Exceptions::Dump_Exception_Info(&pointers);
	Check("unknown: the description", std::strncmp(Exceptions::Text, "Error code: ?????\r\r\nDescription: Unknown "
		"exception.\r\n", 50) == 0);
	Check("unknown: no symbol for EIP", std::strstr(Exceptions::Text, "Exception occurred at 00401010\r\n") != nullptr);
	Check("unknown: code words starred", std::strstr(Exceptions::Text, "0012FF00: 00401234 *\r\n") != nullptr
		&& std::strstr(Exceptions::Text, "0012FF08: 00401000 *\r\n") != nullptr);
	std::vector<std::string> const quiet{"load IMAGEHLP.DLL", "proc SymCleanup", "proc SymGetSymFromAddr",
		"proc SymInitialize", "proc SymLoadModule", "proc SymSetOptions", "proc SymUnloadModule", "proc StackWalk",
		"proc SymFunctionTableAccess", "proc SymGetModuleBaseType", "options 4", "initialize null 0",
		"symbol 4198416 24 232 4198416", "free"};
	Check("unknown: the calls", calls == quiet);
	initializes = true;

	// The 0xFFFF limit: 1,024 long stack lines do not all fit; each piece
	// that would reach the limit is dropped.
	std::memset(longName, 'n', 100);
	longName[100] = 0;
	everyStackWord = true;
	Exceptions::Dump_Exception_Info(&pointers);
	std::size_t const length = std::strlen(Exceptions::Text);
	std::string const one = "0012FF00: 00401500 - " + std::string(longName) + " + 00000001\r\n";
	Check("limit: under 0xFFFF", length < 0xFFFF && length + one.size() >= 0xFFFF);
	Check("limit: whole lines", std::strncmp(Exceptions::Text + length - 2, "\r\n", 2) == 0);
	everyStackWord = false;

	Platform::LoadLibraryHandler = nullptr;
	Platform::GetProcAddressHandler = nullptr;
	Platform::FreeLibraryHandler = nullptr;
	Platform::ReadProcessMemoryHandler = nullptr;
	Platform::IsCodeHandler = nullptr;
	for (void *& entry : Exceptions::ImageHelp) {
		entry = nullptr;
	}
}

// The filter and the dialog's world: what each handler was asked.
std::vector<std::string> events;
std::intptr_t dialogAnswer = 0x481;
int allocations = 0; // AllocConsole answers 0 this many times first
char Template = 0;
char TopWindow = 0;
bool templateFound = true;
unsigned thread = 7;

std::string ReadFile(char const * name)
{
	std::FILE * const file = std::fopen(name, "rb");
	if (file == nullptr) {
		return "<none>";
	}
	std::string text;
	char buffer[512];
	std::size_t got;
	while ((got = std::fread(buffer, 1, sizeof(buffer), file)) > 0) {
		text.append(buffer, got);
	}
	std::fclose(file);
	return text;
}

void InstallWorld()
{
	Platform::AllocConsoleHandler = [] {
		events.push_back("alloc");
		if (allocations > 0) {
			--allocations;
			return 0;
		}
		return 1;
	};
	Platform::FreeConsoleHandler = [] {
		events.push_back("free console");
		return 1;
	};
	Platform::ConsolePrintHandler = [](char const * text) { events.push_back(std::string("print ") + text); };
	Platform::ConsoleGetKeyHandler = [] {
		events.push_back("key");
		return 0x20;
	};
	Platform::SleepHandler = [](unsigned ms) { events.push_back("sleep " + std::to_string(ms)); };
	Platform::ExitProcessHandler = [](unsigned code) { events.push_back("exit " + std::to_string(code)); };
	Platform::FindResourceHandler = [](void *, char const * name, char const * type) -> void * {
		bool const ours = reinterpret_cast<std::uintptr_t>(name) == 0xF7 && reinterpret_cast<std::uintptr_t>(type) == 5;
		return templateFound && ours ? &Template : nullptr;
	};
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::DialogBoxIndirectHandler = [](void * instance, void const * dialogTemplate, void * parent,
											 Platform::DialogProc proc, std::intptr_t param) -> std::intptr_t {
		bool const right = instance == Game::hInstance && dialogTemplate == &Template && parent == Game::hWnd
			&& proc == &Exceptions::Exception_Dialog_Proc && param == 0;
		events.push_back(std::string("dialog from the template") + (right ? "" : "?") + " cursor "
			+ std::to_string(Platform::Mouse_CursorDisplayCount));
		return dialogAnswer;
	};
	Platform::DialogBoxHandler = [](void * instance, unsigned id, void * parent, Platform::DialogProc proc,
									 std::intptr_t param) -> std::intptr_t {
		bool const right = instance == Game::hInstance && id == 0xF7 && parent == Game::hWnd
			&& proc == &Exceptions::Exception_Dialog_Proc && param == 0;
		events.push_back(std::string("dialog by id") + (right ? "" : "?"));
		return dialogAnswer;
	};
	Platform::CurrentThreadIdHandler = [] {
		events.push_back("thread");
		return thread;
	};
	Platform::DestroyWindowHandler = [](void * gone) {
		events.push_back(gone == &TopWindow ? "destroy top" : "destroy?");
		return 1;
	};
	Platform::FocusHandler = [](void *) -> void * { return nullptr; };
	Platform::ForegroundWindowHandler = [](void *) { return 1; };
}

void RemoveWorld()
{
	Platform::AllocConsoleHandler = nullptr;
	Platform::FreeConsoleHandler = nullptr;
	Platform::ConsolePrintHandler = nullptr;
	Platform::ConsoleGetKeyHandler = nullptr;
	Platform::SleepHandler = nullptr;
	Platform::ExitProcessHandler = nullptr;
	Platform::FindResourceHandler = nullptr;
	Platform::LoadResourceHandler = nullptr;
	Platform::LockResourceHandler = nullptr;
	Platform::DialogBoxIndirectHandler = nullptr;
	Platform::DialogBoxHandler = nullptr;
	Platform::CurrentThreadIdHandler = nullptr;
	Platform::DestroyWindowHandler = nullptr;
	Platform::FocusHandler = nullptr;
	Platform::ForegroundWindowHandler = nullptr;
}

using Log = std::vector<std::string>;

void TestHandler()
{
	mkdir("w22l_exceptiondump.d", 0755);
	if (chdir("w22l_exceptiondump.d") != 0) {
		Check("handler: own directory", false);
		return;
	}
	std::remove("except.txt");
	InstallWorld();
	Game::MainThreadId = 7;
	int const cursor = Platform::Mouse_CursorDisplayCount;

	Exceptions::Record32 record;
	record.Code = 0xC0000094u;
	Exceptions::Context32 context = MakeContext();
	Exceptions::Pointers32 const pointers{&record, &context};

	// The first exception: the report made and written, the dialog from
	// its template with the cursor shown, 0x481: the depth back to -1, 1.
	Exceptions::Depth = -1;
	Exceptions::Flag_820E60 = true;
	events.clear();
	Check("first: 1", Exceptions::Exception_Handler(0xC0000094u, &pointers) == 1);
	Check("first: the steps", events == Log{"thread", "dialog from the template cursor " + std::to_string(cursor + 1)});
	Check("first: the cursor hidden again", Platform::Mouse_CursorDisplayCount == cursor);
	Check("first: the report", std::strstr(Exceptions::Text, "EXCEPTION_INT_DIVIDE_BY_ZERO") != nullptr);
	Check("first: except.txt holds it", ReadFile("except.txt") == Exceptions::Text);
	Check("first: depth -1, the flag cleared", Exceptions::Depth == -1 && !Exceptions::Flag_820E60);

	// Another answer: 0, the depth and the flag as they were.
	Exceptions::Flag_820E60 = true;
	dialogAnswer = 0x47D;
	Check("other answer: 0", Exceptions::Exception_Handler(0, &pointers) == 0);
	Check("other answer: depth 0, the flag kept", Exceptions::Depth == 0 && Exceptions::Flag_820E60);
	dialogAnswer = 0x481;

	// Another thread: no dialog.
	Exceptions::Depth = -1;
	thread = 8;
	events.clear();
	Check("other thread: 0", Exceptions::Exception_Handler(0, &pointers) == 0 && events == Log{"thread"});
	thread = 7;

	// A locked surface on Windows 9x: no dialog, the thread not asked; on
	// NT the dialog comes.
	XSurface locked(4, 4);
	locked.LockLevel = 1;
	Surface * const savedSidebar = DSurface::Sidebar;
	DSurface::Sidebar = &locked;
	bool const wasWin9x = OSVersionClass::Instance.IsWin9x;
	OSVersionClass::Instance.IsWin9x = true;
	Exceptions::Depth = -1;
	events.clear();
	Check("locked on 9x: 0", Exceptions::Exception_Handler(0, &pointers) == 0 && events.empty());
	OSVersionClass::Instance.IsWin9x = false;
	Exceptions::Depth = -1;
	events.clear();
	Check("locked on NT: the dialog", Exceptions::Exception_Handler(0, &pointers) == 1 && events.size() == 2);
	DSurface::Sidebar = savedSidebar;
	OSVersionClass::Instance.IsWin9x = wasWin9x;

	// A recursive exception (depth 1): no report, the console, 0x481 and
	// 1 (the depth stays); the dialog on top ended.
	std::remove("except.txt");
	std::strcpy(Exceptions::Text, "kept");
	Exceptions::Depth = 0;
	allocations = 1;
	void * const savedTop = UI::TopDialog;
	UI::TopDialog = &TopWindow;
	events.clear();
	Check("recursive: 1", Exceptions::Exception_Handler(0, &pointers) == 1);
	Check("recursive: the console", events == Log{"thread", "alloc", "free console", "alloc",
		"print Error - Recursive exception detected. Program halted.\r\n See EXCEPT.TXT file for details\r\r\n",
		"sleep 4000", "key", "free console", "destroy top"});
	Check("recursive: no report, no file", std::strcmp(Exceptions::Text, "kept") == 0
		&& ReadFile("except.txt") == "<none>" && Exceptions::Depth == 1);
	UI::TopDialog = savedTop;

	// Depth 2: 0x481 at once, and 0.
	events.clear();
	Check("depth 2: 0", Exceptions::Exception_Handler(0, &pointers) == 0 && events == Log{"thread"}
		&& Exceptions::Depth == 2);
	// Depth 3: the program ends (the handler returns here), 1.
	events.clear();
	Check("depth 3: exit", Exceptions::Exception_Handler(0, &pointers) == 1 && events == Log{"thread", "exit 0"});

	// No template: the dialog by its id.
	templateFound = false;
	Exceptions::Depth = -1;
	events.clear();
	Check("no template: by id", Exceptions::Exception_Handler(0, &pointers) == 1
		&& events == Log{"thread", "dialog by id"});
	templateFound = true;

	RemoveWorld();
	Exceptions::Depth = -1;
	Check("handler: back", chdir("..") == 0);
}

void TestProcedure()
{
	std::vector<std::string> seen;
	static std::vector<std::string> * procLog = nullptr;
	procLog = &seen;
	char dialog = 0;
	static char * shown = nullptr;
	shown = &dialog;
	Platform::SetDialogItemTextHandler = [](void * window, int id, char const * text) {
		procLog->push_back("text " + std::to_string(id) + (window == shown && text == Exceptions::Text ? "" : "?"));
		return 1;
	};
	Platform::FocusHandler = [](void * window) -> void * {
		procLog->push_back(window == shown ? "focus" : "focus?");
		return nullptr;
	};
	Platform::ShowWindowHandler = [](void * window, int command) {
		procLog->push_back("show " + std::to_string(command) + (window == shown ? "" : "?"));
		return 0;
	};
	Platform::EndModalDialogHandler = [](void * window, std::intptr_t result) {
		procLog->push_back("end " + std::to_string(result) + (window == shown ? "" : "?"));
		return 1;
	};
	Platform::MessageBoxHandler = [](void * window, char const * text, char const * caption, unsigned type) {
		procLog->push_back(std::string("box ") + caption + " " + std::to_string(type)
			+ (window == shown && std::strncmp(text, "Sorry, you can only attempt an emergency save", 45) == 0 ? "" : "?"));
		return 1;
	};
	void * const savedWindow = Game::hWnd;
	Game::hWnd = nullptr;

	// WM_INITDIALOG without a game window: no centring.
	Check("init: 0", Exceptions::Exception_Dialog_Proc(&dialog, 0x110, 0, 0) == 0);
	Check("init: the steps", seen == Log{"text 1156", "focus", "show 1"});
	// WM_COMMAND: the emergency save's box, the close button, others.
	seen.clear();
	Exceptions::Exception_Dialog_Proc(&dialog, 0x111, 0x47D, 0);
	Exceptions::Exception_Dialog_Proc(&dialog, 0x111, 0x10481, 0); // the low word counts
	Exceptions::Exception_Dialog_Proc(&dialog, 0x111, 0x47E, 0);
	Check("command: the box, then the end", seen == Log{"box Bummer 48", "end 1153"});
	// WM_CLOSE.
	seen.clear();
	Check("close: 0", Exceptions::Exception_Dialog_Proc(&dialog, 0x10, 0, 0) == 0 && seen == Log{"end 1153"});
	// WM_MOVING: a rectangle off the screen's left moves (1), one inside
	// stays (0).
	Platform::SystemMetricsHandler = [](int) { return 640; };
	LTRBStruct off{-5, 10, 20, 30};
	Check("moving: moved", Exceptions::Exception_Dialog_Proc(&dialog, 0x216, 0, reinterpret_cast<std::intptr_t>(&off)) == 1
		&& off.Left == 0 && off.Right == 25 && off.Top == 10 && off.Bottom == 30);
	LTRBStruct inside{5, 10, 20, 30};
	Check("moving: kept", Exceptions::Exception_Dialog_Proc(&dialog, 0x216, 0, reinterpret_cast<std::intptr_t>(&inside)) == 0
		&& inside.Left == 5 && inside.Right == 20);
	Platform::SystemMetricsHandler = nullptr;
	// Another message: 0.
	seen.clear();
	Check("other: 0", Exceptions::Exception_Dialog_Proc(&dialog, 0x14, 0, 0) == 0 && seen.empty());

	Game::hWnd = savedWindow;
	Platform::SetDialogItemTextHandler = nullptr;
	Platform::FocusHandler = nullptr;
	Platform::ShowWindowHandler = nullptr;
	Platform::EndModalDialogHandler = nullptr;
	Platform::MessageBoxHandler = nullptr;
}

} // namespace

int main()
{
	TestBare();
	TestHelped();
	TestHandler();
	TestProcedure();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
