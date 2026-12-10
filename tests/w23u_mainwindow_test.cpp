// The game's window and its automation server's registration (wave 23b,
// upper range): MainWindow::Set_Key_Value, Register_Server and Create
// (game/winmain.cpp calls them directly). The registry writes land in the platform's
// registry table (platform/registry.h) without handlers, and are recorded
// in order with them; the window calls go to recording handlers that
// answer made-up handles. Expected values by hand from the disassembly.
#include "game/globals.h"
#include "graphics/surface.h"
#include "platform/ime.h"
#include "platform/mainwindowshims.h"
#include "platform/registry.h"
#include "platform/serverregistration.h"
#include "platform/systeminfo.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/structures.h"
#include "shell/mainwindow.h"
#include "ui/ownerdraw.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

using V = std::vector<std::string>;
V Log;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		for (std::string const & line : Log) {
			std::printf("  log: %s\n", line.c_str());
		}
		++failures;
	}
}

void * Handle(std::uintptr_t value)
{
	return reinterpret_cast<void *>(value);
}

std::string Number(void const * handle)
{
	return std::to_string(reinterpret_cast<std::uintptr_t>(handle));
}

// The default value (and its type) of the key `path` under
// HKEY_CLASSES_ROOT, "" with type 0 when there is none.
std::string Default_Value(char const * path, unsigned * type = nullptr)
{
	void * key = nullptr;
	if (Platform::Registry_Open_Key(Platform::RegistryClassesRoot, path, 0x20019, &key) != 0) {
		return "";
	}
	char data[0x200] = {};
	unsigned size = sizeof(data);
	unsigned kind = 0;
	if (Platform::Registry_Query_Value(key, "", &kind, data, &size) != 0) {
		return "";
	}
	if (type != nullptr) {
		*type = kind;
	}
	// The size includes the terminator.
	return size != 0 && data[size - 1] == '\0' ? std::string(data) : std::string("(no terminator)");
}

char const Application[] = "{B45A4A81-86DA-11D1-B706-00A024DDAFD1}";
char const Library[] = "{B45A4A80-86DA-11D1-B706-00A024DDAFD1}";

// The recording registry handlers: each create logged with its path and
// access, the handle a number from 0x100 on (or the failure asked for);
// each write logged with the handle, the name and the text.
long createAnswer = 0;
long writeAnswer = 0;
std::uintptr_t nextKey = 0x100;

long OnCreate(unsigned root, char const * path, unsigned access, void ** key)
{
	char text[256];
	std::snprintf(text, sizeof text, "create %X %s %X", root, path, access);
	Log.push_back(text);
	if (createAnswer != 0) {
		return createAnswer;
	}
	*key = Handle(nextKey++);
	return 0;
}

long OnWrite(void * key, char const * name, unsigned type, void const * data, unsigned size)
{
	std::string text = "write " + Number(key) + " " + (name == nullptr ? "(default)" : name) + " " + std::to_string(type)
		+ " " + std::to_string(size) + " " + static_cast<char const *>(data);
	Log.push_back(text);
	return writeAnswer;
}

struct Library_Stand_In : Platform::ITypeLib
{
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const &, void **) override { return static_cast<long>(0x80004002u); }
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return 2; }
	unsigned long OPENYR_SYSTEM_CALL Release() override
	{
		Log.push_back("release library");
		return 0;
	}
};
Library_Stand_In libraryObject;
bool giveLibrary = true;

long OnLoadTypeLib(WideChar const * file, Platform::ITypeLib ** library)
{
	std::string name;
	for (; file != nullptr && *file != 0; ++file) {
		name += static_cast<char>(*file);
	}
	Log.push_back("load type library " + name + (*library == nullptr ? " (null before)" : ""));
	if (!giveLibrary) {
		return static_cast<long>(0x80029C4Au);
	}
	*library = &libraryObject;
	return 0;
}

unsigned OnModule(char * buffer, unsigned size)
{
	char const path[] = "C:\\Westwood\\RA2\\gamemd.exe";
	Log.push_back("module " + std::to_string(size));
	std::strcpy(buffer, path);
	return static_cast<unsigned>(std::strlen(path));
}

void Reset_Registry()
{
	Platform::Registry_Clear();
	Platform::Registry_Clear_Created();
	Platform::RegistryCreateKeyHandler = nullptr;
	Platform::RegistryWriteValueHandler = nullptr;
	createAnswer = 0;
	writeAnswer = 0;
	nextKey = 0x100;
	Log.clear();
}

// VERIFIES 0x6BB2E0
void TestSetKeyValue()
{
#ifndef _WIN32
	// Not on Windows (wave 28d): without a handler the keys are the system's there, not the shim's table.
	// Without handlers: the key made, its default value the text with its
	// terminator (REG_SZ); with a subkey after a backslash.
	Reset_Registry();
	unsigned type = 0;
	Check("set: key and value", MainWindow::Set_Key_Value("Alpha", nullptr, "one") && Default_Value("Alpha", &type) == "one"
		&& type == 1);
	Check("set: subkey", MainWindow::Set_Key_Value("Alpha", "Beta", "two") && Default_Value("ALPHA\\BETA") == "two");
	// No value: the key only.
	Check("set: no value", MainWindow::Set_Key_Value("Gamma", "Delta", nullptr)
		&& Platform::Registry_Key_Created(Platform::RegistryClassesRoot, "Gamma\\Delta")
		&& !Platform::Registry_Has_Value(Platform::RegistryClassesRoot, "Gamma\\Delta", ""));

#endif
	// Recorded: HKEY_CLASSES_ROOT, KEY_ALL_ACCESS; the size counts the
	// terminator.
	Platform::RegistryCreateKeyHandler = OnCreate;
	Platform::RegistryWriteValueHandler = OnWrite;
	Log.clear();
	Check("set: the calls", MainWindow::Set_Key_Value("Key", "Sub", "text")
		&& Log == V{"create 80000000 Key\\Sub F003F", "write 256 (default) 1 5 text"});
	// The key cannot be made: false, nothing written.
	Log.clear();
	createAnswer = 5;
	Check("set: no key", !MainWindow::Set_Key_Value("Key", nullptr, "text") && Log == V{"create 80000000 Key F003F"});
	createAnswer = 0;
	// The value cannot be set: false.
	Log.clear();
	writeAnswer = 5;
	Check("set: no value written", !MainWindow::Set_Key_Value("Key", nullptr, "text") && Log.size() == 2);
	writeAnswer = 0;
	// No value: made, true.
	Log.clear();
	Check("set: key alone", MainWindow::Set_Key_Value("Key", "NotInsertable", nullptr)
		&& Log == V{"create 80000000 Key\\NotInsertable F003F"});
	Reset_Registry();
}

// VERIFIES 0x6BB390
void TestRegisterServer()
{
	Platform::ModuleFileNameHandler = OnModule;
	Platform::LoadTypeLibHandler = OnLoadTypeLib;

#ifndef _WIN32
	// Not on Windows (wave 28d): without a handler the keys are the system's there, not the shim's table.
	// Into the table: the program ids and the application class's keys.
	Reset_Registry();
	Check("register: 0", MainWindow::Register_Server() == 0);
	Check("register: the module and the library", Log == V{"module 260", "load type library RA2.TLB (null before)",
		"release library"});
	std::string const classKey = std::string("CLSID\\") + Application;
	Check("register: WW.TiberianSun.1", Default_Value("WW.TiberianSun.1") == "Tiberian Sun"
		&& Default_Value("WW.TiberianSun.1\\CLSID") == Application);
	Check("register: WW.TiberianSun", Default_Value("WW.TiberianSun") == "Tiberian Sun"
		&& Default_Value("WW.TiberianSun\\CurVer") == "WW.TiberianSun.1" && Default_Value("WW.TiberianSun\\CLSID") == Application);
	Check("register: the class", Default_Value(classKey.c_str()) == "Tiberian Sun"
		&& Default_Value((classKey + "\\ProgID").c_str()) == "WW.TiberianSun.1"
		&& Default_Value((classKey + "\\VersionIndependentProgID").c_str()) == "WW.TiberianSun"
		&& Default_Value((classKey + "\\InprocServer32").c_str()) == "C:\\Westwood\\RA2\\gamemd.exe"
		&& Default_Value((classKey + "\\Typelib").c_str()) == Library);
	Check("register: NotInsertable, a key alone", Platform::Registry_Key_Created(Platform::RegistryClassesRoot,
		(classKey + "\\NotInsertable").c_str()) && !Platform::Registry_Has_Value(Platform::RegistryClassesRoot,
		(classKey + "\\NotInsertable").c_str(), ""));

#endif
	// Recorded: the eleven keys in order, every write's size with the
	// terminator; no library: nothing released.
	Reset_Registry();
	Platform::RegistryCreateKeyHandler = OnCreate;
	Platform::RegistryWriteValueHandler = OnWrite;
	giveLibrary = false;
	MainWindow::Register_Server();
	std::string const app = Application;
	std::string const lib = Library;
	V const expected{
		"module 260",
		"create 80000000 WW.TiberianSun.1 F003F",
		"write 256 (default) 1 13 Tiberian Sun",
		"create 80000000 WW.TiberianSun.1\\CLSID F003F",
		"write 257 (default) 1 39 " + app,
		"create 80000000 WW.TiberianSun F003F",
		"write 258 (default) 1 13 Tiberian Sun",
		"create 80000000 WW.TiberianSun\\CurVer F003F",
		"write 259 (default) 1 17 WW.TiberianSun.1",
		"create 80000000 WW.TiberianSun\\CLSID F003F",
		"write 260 (default) 1 39 " + app,
		"create 80000000 CLSID\\" + app + " F003F",
		"write 261 (default) 1 13 Tiberian Sun",
		"create 80000000 CLSID\\" + app + "\\ProgID F003F",
		"write 262 (default) 1 17 WW.TiberianSun.1",
		"create 80000000 CLSID\\" + app + "\\VersionIndependentProgID F003F",
		"write 263 (default) 1 15 WW.TiberianSun",
		"create 80000000 CLSID\\" + app + "\\NotInsertable F003F",
		"create 80000000 CLSID\\" + app + "\\InprocServer32 F003F",
		"write 265 (default) 1 27 C:\\Westwood\\RA2\\gamemd.exe",
		"create 80000000 CLSID\\" + app + "\\Typelib F003F",
		"write 266 (default) 1 39 " + lib,
		"load type library RA2.TLB (null before)",
	};
	Check("register: the calls in order", Log == expected);

	// A key that cannot be made is passed over; the rest go on.
	Reset_Registry();
	Platform::RegistryCreateKeyHandler = OnCreate;
	Platform::RegistryWriteValueHandler = OnWrite;
	createAnswer = 5;
	MainWindow::Register_Server();
	int creates = 0;
	int writes = 0;
	for (std::string const & line : Log) {
		creates += line.compare(0, 7, "create ") == 0;
		writes += line.compare(0, 6, "write ") == 0;
	}
	Check("register: no keys, no writes", creates == 11 && writes == 0);
	giveLibrary = true;
	Reset_Registry();
	Platform::ModuleFileNameHandler = nullptr;
	Platform::LoadTypeLibHandler = nullptr;
}

// The window handlers.
void * const Instance = Handle(0x10);
void * const Module = Handle(0x20);
void * const Window = Handle(0x30);
void * const Context = Handle(0x40);
void * const IconHandle = Handle(0x50);
std::uintptr_t nextCursor = 0x60;
void * menuAnswer = nullptr;

void OnCommonControls()
{
	Log.push_back("common controls");
}

void * OnIcon(void * instance, unsigned id)
{
	Log.push_back("icon " + Number(instance) + " " + std::to_string(id));
	return IconHandle;
}

void * OnCursor(void * instance, unsigned id)
{
	Log.push_back("cursor " + Number(instance) + " " + std::to_string(id));
	return Handle(nextCursor++);
}

unsigned short OnRegisterClass(Platform::WindowClass const * c)
{
	bool const procedure = c->Procedure == reinterpret_cast<std::uintptr_t>(&MainWindow::Main_Window_Procedure);
	Log.push_back("class " + std::to_string(c->Style) + (procedure ? " proc" : " ?") + " " + std::to_string(c->ClassExtra)
		+ " " + std::to_string(c->WindowExtra) + " " + Number(c->Instance) + " " + Number(c->Icon) + " "
		+ Number(c->Cursor) + " " + Number(c->Background) + " " + (c->MenuName == nullptr ? "nomenu" : c->MenuName) + " "
		+ c->ClassName);
	return 0xC000;
}

int OnMetrics(int index)
{
	Log.push_back("metrics " + std::to_string(index));
	return index == 0 ? 1024 : 768;
}

void * OnCreateWindow(unsigned exStyle, char const * className, char const * title, unsigned style, int x, int y,
	int width, int height, void * parent, void * menu, void * instance, void * param)
{
	char text[256];
	std::snprintf(text, sizeof text, "window %X %s|%s %X %d %d %d %d %s %s %s %s", exStyle, className, title, style, x, y,
		width, height, Number(parent).c_str(), Number(menu).c_str(), Number(instance).c_str(), Number(param).c_str());
	Log.push_back(text);
	return Window;
}

std::intptr_t OnWindowLong(void * window, int index)
{
	Log.push_back("long " + Number(window) + " " + std::to_string(index));
	return index == -20 ? 0x100 : 0x02CA0000;
}

void * OnMenu(void * window)
{
	Log.push_back("menu " + Number(window));
	return menuAnswer;
}

int OnAdjust(LTRBStruct * rect, unsigned style, int menu, unsigned exStyle)
{
	char text[128];
	std::snprintf(text, sizeof text, "adjust %d %d %d %d %X %d %X", rect->Left, rect->Top, rect->Right, rect->Bottom,
		style, menu, exStyle);
	Log.push_back(text);
	rect->Left -= 3;
	rect->Top -= menu != 0 ? 42 : 22;
	rect->Right += 3;
	rect->Bottom += 3;
	return 1;
}

int OnMove(void * window, int x, int y, int width, int height, int repaint)
{
	char text[128];
	std::snprintf(text, sizeof text, "move %s %d %d %d %d %d", Number(window).c_str(), x, y, width, height, repaint);
	Log.push_back(text);
	return 1;
}

void * OnImeGet(void * window)
{
	Log.push_back("ime get " + Number(window));
	return Context;
}

void * OnImeAssociate(void * window, void * context)
{
	Log.push_back("ime associate " + Number(window) + " " + Number(context));
	return Context;
}

int OnShow(void * window, int command)
{
	Log.push_back("show " + Number(window) + " " + std::to_string(command) + " kept " + std::to_string(MainWindow::ShowCommand));
	return 0;
}

int OnUpdate(void * window)
{
	Log.push_back("update " + Number(window));
	return 1;
}

void * OnFocus(void * window)
{
	Log.push_back("focus " + Number(window));
	return nullptr;
}

int OnHotKey(void * window, int id, unsigned modifiers, unsigned key)
{
	Log.push_back("hotkey " + Number(window) + " " + std::to_string(id) + " " + std::to_string(modifiers) + " "
		+ std::to_string(key));
	return 1;
}

void * OnSetCursor(void * cursor)
{
	Log.push_back("set cursor " + Number(cursor));
	return nullptr;
}

void Install_Window_Handlers()
{
	Platform::InitCommonControlsHandler = OnCommonControls;
	Platform::LoadIconHandler = OnIcon;
	Platform::LoadCursorHandler = OnCursor;
	Platform::RegisterClassHandler = OnRegisterClass;
	Platform::SystemMetricsHandler = OnMetrics;
	Platform::CreateWindowExHandler = OnCreateWindow;
	Platform::WindowLongHandler = OnWindowLong;
	Platform::MenuHandler = OnMenu;
	Platform::AdjustWindowRectHandler = OnAdjust;
	Platform::MoveWindowHandler = OnMove;
	Platform::ImeGetContextHandler = OnImeGet;
	Platform::ImeAssociateHandler = OnImeAssociate;
	Platform::ShowWindowHandler = OnShow;
	Platform::UpdateWindowHandler = OnUpdate;
	Platform::FocusHandler = OnFocus;
	Platform::RegisterHotKeyHandler = OnHotKey;
	Platform::SetCursorHandler = OnSetCursor;
}

void Remove_Window_Handlers()
{
	Platform::InitCommonControlsHandler = nullptr;
	Platform::LoadIconHandler = nullptr;
	Platform::LoadCursorHandler = nullptr;
	Platform::RegisterClassHandler = nullptr;
	Platform::SystemMetricsHandler = nullptr;
	Platform::CreateWindowExHandler = nullptr;
	Platform::WindowLongHandler = nullptr;
	Platform::MenuHandler = nullptr;
	Platform::AdjustWindowRectHandler = nullptr;
	Platform::MoveWindowHandler = nullptr;
	Platform::ImeGetContextHandler = nullptr;
	Platform::ImeAssociateHandler = nullptr;
	Platform::ShowWindowHandler = nullptr;
	Platform::UpdateWindowHandler = nullptr;
	Platform::FocusHandler = nullptr;
	Platform::RegisterHotKeyHandler = nullptr;
	Platform::SetCursorHandler = nullptr;
}

void Fresh_Window()
{
	Log.clear();
	nextCursor = 0x60;
	menuAnswer = nullptr;
	Game::hWnd = nullptr;
	Game::hInstance = Module;
	Unsorted::hIMC = nullptr;
	MainWindow::Icon = nullptr;
	MainWindow::Cursor = nullptr;
	MainWindow::ShowCommand = 0;
}

// VERIFIES 0x777C30
void TestCreate()
{
	Install_Window_Handlers();

	// Full screen: a topmost popup the screen's size (SM_CYSCREEN asked
	// first); shown normally whatever the show command (kept after).
	Fresh_Window();
	DSurface::WindowedMode = false;
	MainWindow::Create(Instance, 7, 800, 600);
	V const head{
		"common controls",
		"icon 16 93",
		"cursor 32 104",
		"class 3 proc 0 0 16 80 96 0 nomenu Yuri's Revenge",
	};
	V const tail{
		"ime get 48",
		"ime associate 48 0",
		"show 48 1 kept 0",
		"update 48",
		"focus 48",
		"hotkey 48 1 7 77",
		"cursor 32 104",
		"set cursor 97",
	};
	V full = head;
	full.push_back("metrics 1");
	full.push_back("metrics 0");
	full.push_back("window 8 Yuri's Revenge|Yuri's Revenge 82000000 0 0 1024 768 0 0 16 0");
	full.insert(full.end(), tail.begin(), tail.end());
	Check("full screen: the calls", Log == full);
	Check("full screen: the globals", Game::hWnd == Window && MainWindow::Icon == IconHandle
		&& MainWindow::Cursor == Handle(0x60) && MainWindow::ShowCommand == 7 && Unsorted::hIMC == Context);

	// Windowed: made at no size, then moved to the frame around 800 x 600
	// (the menu counted when there is one).
	Fresh_Window();
	DSurface::WindowedMode = true;
	menuAnswer = Handle(0x70);
	MainWindow::Create(Instance, 3, 800, 600);
	V windowed = head;
	windowed.push_back("window 0 Yuri's Revenge|Yuri's Revenge 2CA0000 0 0 0 0 0 0 16 0");
	windowed.push_back("long 48 -20");
	windowed.push_back("menu 48");
	windowed.push_back("long 48 -16");
	windowed.push_back("adjust 0 0 800 600 2CA0000 1 100");
	windowed.push_back("move 48 0 0 806 645 1");
	windowed.insert(windowed.end(), tail.begin(), tail.end());
	Check("windowed: the calls", Log == windowed);
	Check("windowed: the show command kept", MainWindow::ShowCommand == 3 && Game::hWnd == Window);

	// No menu: 0 handed to the adjustment.
	Fresh_Window();
	menuAnswer = nullptr;
	MainWindow::Create(Instance, 1, 640, 480);
	bool adjusted = false;
	bool moved = false;
	for (std::string const & line : Log) {
		adjusted = adjusted || line == "adjust 0 0 640 480 2CA0000 0 100";
		moved = moved || line == "move 48 0 0 646 505 1";
	}
	Check("windowed, no menu", adjusted && moved);

	// No handlers at all (the host has no windows): no window, nothing
	// kept but the show command.
	Remove_Window_Handlers();
	Fresh_Window();
	DSurface::WindowedMode = false;
	MainWindow::Create(Instance, 5, 640, 480);
#ifdef _WIN32
	// On Windows the default path is the real call: a real window, which
	// goes again here.
	Check("no handlers: a real window", Game::hWnd != nullptr && MainWindow::ShowCommand == 5 && Log.empty());
	if (Game::hWnd != nullptr) {
		Platform::Destroy_Window(Game::hWnd);
	}
#else
	Check("no windows", Game::hWnd == nullptr && MainWindow::Icon == nullptr && MainWindow::Cursor == nullptr
		&& Unsorted::hIMC == nullptr && MainWindow::ShowCommand == 5 && Log.empty());
#endif

	Game::hWnd = nullptr;
	Game::hInstance = nullptr;
	DSurface::WindowedMode = false;
}

void TestGuidText()
{
	// StringFromGUID2's text, upper-case, 39 units with the terminator; 0
	// when the buffer is too small.
	WideChar wide[40] = {};
	ClassID const id{0x0123ABCDu, 0x4567, 0x89EF, {0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF}};
	int const units = Platform::String_From_GUID(id, wide, 39);
	std::string text;
	for (int i = 0; wide[i] != 0; ++i) {
		text += static_cast<char>(wide[i]);
	}
	Check("guid text", units == 39 && text == "{0123ABCD-4567-89EF-0123-456789ABCDEF}");
	Check("guid text: no room", Platform::String_From_GUID(id, wide, 38) == 0);
}

} // namespace

int main()
{
	TestGuidText();
	TestSetKeyValue();
	TestRegisterServer();
	TestCreate();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w23u_mainwindow: all passed\n");
	return 0;
}
