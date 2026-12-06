// VERIFIES 0x6BB9A0
// VERIFIES 0x734FE0
// VERIFIES 0x6BEDB0
// VERIFIES 0x6C61C0
// VERIFIES 0x4A3BF0
// VERIFIES 0x4A3FD0
// VERIFIES 0x4A40C0
//
// Wave 23a (foundation): the program's start, System::WinMain, and the
// small pieces only it calls: the 16-bit message box, the COM smart
// pointer of its DLL check, and the three DirectDraw helpers around the
// window. Expected values by hand from the disassembly.
//
// The helpers run in this process. WinMain runs once per scenario in a
// forked child (its globals are fresh there, and several roads end in
// exit(1), after which Game::FreeGameData runs from atexit): the child
// writes what the shims see, in order, to a pipe ("E ..." lines, and
// "FAIL ..." for a check made inside it); the parent reads them and the
// exit status. Kernel objects, windows, the module, the disk, the COM
// registry, the DLLs, DirectDraw, the launcher's messages and the clock
// are the platform shims' handlers. The automation server's registration
// (MainWindow::Register_Server 0x6BB390, wave 23b) is seen through the
// registry and type library shims (platform/serverregistration.h), the
// game window (MainWindow::Create 0x777C30, wave 23b) through the window
// class, window, move and show shims (ui/dialogshims.h,
// platform/windowops.h, platform/window.h).
// Video_Memory_Size (0x4A4130, wave 23b) runs and is seen through the
// DirectDraw shims (its caps and display mode); Main_Game (0x48CCC0, wave
// 23b) runs Init_Game as far as the disc's box (see TestThrough). The
// mouse thread's
// start (0x7B84F0, converted in wave 23b) runs and is seen through the
// mutex and thread shims. The files (RA2MD.INI, the string tables) are written into this
// test's own directory, w23a_winmain.d.
#include "cddrive/cddrivemanagerclass.h"
#include "runtime/fixes.h"
#include "drawing/drawing.h"
#include "drawing/videomodeset.h"
#include "event/eventclass.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/dllversion.h"
#include "game/globals.h"
#include "game/init.h"
#include "game/tiberiansunclassfactory.h"
#include "game/videomode.h"
#include "game/winmain.h"
#include "graphics/abuffer.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "ini/cciniclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxmanagerclass.h"
#include "locomotion/locomotionclass.h"
#include "mix/mixfileclass.h"
#include "pending/seams_media.h"
#include "platform/com.h"
#include "platform/crashprobe.h"
#include "platform/ddrawmode.h"
#include "platform/disk.h"
#include "platform/module.h"
#include "platform/osversion.h"
#include "platform/registry.h"
#include "platform/serverregistration.h"
#include "platform/sleep.h"
#include "platform/systeminfo.h"
#include "platform/time.h"
#include "platform/thread.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/blowstraw.h"
#include "session/sessionclass.h"
#include "shell/mainwindow.h"
#include "shell/msengine.h"
#include "text/stringtable.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/wwmouseclass.h"
#include "w13s_ddraw.h"

#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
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

// --- the child's report ---

int eventFd = -1;

void Emit(std::string const & line)
{
	std::string const out = line + "\n";
	ssize_t const written = write(eventFd, out.data(), out.size());
	(void)written;
}

// A check made inside the child: reported as a FAIL line.
void ChildCheck(char const * what, bool ok)
{
	if (!ok) {
		Emit(std::string("FAIL ") + what);
	}
}

std::string Hex(void const * pointer)
{
	char text[32];
	std::snprintf(text, sizeof(text), "%lx", static_cast<unsigned long>(reinterpret_cast<std::uintptr_t>(pointer)));
	return text;
}

void * Handle(std::uintptr_t value)
{
	return reinterpret_cast<void *>(value);
}

struct Outcome
{
	std::vector<std::string> Events;
	bool Exited = false;
	int Status = -1;
};

// Runs `body` in a forked child and collects its report and exit status.
template <typename F>
Outcome Run(F body)
{
	Outcome outcome;
	int fds[2];
	if (pipe(fds) != 0) {
		Check("pipe", false);
		return outcome;
	}
	std::fflush(stdout);
	pid_t const pid = fork();
	if (pid == 0) {
		close(fds[0]);
		eventFd = fds[1];
		body();
		// What remains (atexit's FreeGameData) is not wanted after a
		// return: WinMain's caller is the C runtime, which is not here.
		_exit(0);
	}
	close(fds[1]);
	std::string all;
	char buffer[4096];
	ssize_t got;
	while ((got = read(fds[0], buffer, sizeof(buffer))) > 0) {
		all.append(buffer, static_cast<std::size_t>(got));
	}
	close(fds[0]);
	int status = 0;
	waitpid(pid, &status, 0);
	outcome.Exited = WIFEXITED(status);
	outcome.Status = WIFEXITED(status) ? WEXITSTATUS(status) : -WTERMSIG(status);
	std::size_t start = 0;
	while (start < all.size()) {
		std::size_t const end = all.find('\n', start);
		outcome.Events.push_back(all.substr(start, end - start));
		start = end == std::string::npos ? all.size() : end + 1;
	}
	return outcome;
}

void Dump(char const * scenario, Outcome const & outcome);

// The child's FAIL lines become the parent's failures (with W23A_DUMP set
// in the environment every report is printed).
void Relay(char const * scenario, Outcome const & outcome)
{
	if (std::getenv("W23A_DUMP") != nullptr) {
		Dump(scenario, outcome);
	}
	for (std::string const & line : outcome.Events) {
		if (line.rfind("FAIL ", 0) == 0) {
			std::printf("FAIL %s: %s\n", scenario, line.c_str() + 5);
			++failures;
		}
	}
}

// The events that are not FAIL lines.
std::vector<std::string> EventsOf(Outcome const & outcome)
{
	std::vector<std::string> events;
	for (std::string const & line : outcome.Events) {
		if (line.rfind("FAIL ", 0) != 0) {
			events.push_back(line);
		}
	}
	return events;
}

bool Has(std::vector<std::string> const & events, std::string const & event)
{
	for (std::string const & line : events) {
		if (line == event) {
			return true;
		}
	}
	return false;
}

// Whether an event starts with `prefix`.
bool HasPrefix(std::vector<std::string> const & events, std::string const & prefix)
{
	for (std::string const & line : events) {
		if (line.rfind(prefix, 0) == 0) {
			return true;
		}
	}
	return false;
}

// The automation server's registration (0x6BB390) as the shims see it: its
// first value, one from the middle, the type library loaded last.
std::vector<std::string> const Registration{"E reg WW.TiberianSun.1 = Tiberian Sun",
	"E reg WW.TiberianSun\\CurVer = WW.TiberianSun.1", "E typelib RA2.TLB"};

// Whether anything of the registration was seen.
bool Registered(std::vector<std::string> const & events)
{
	return HasPrefix(events, "E reg ") || Has(events, "E typelib RA2.TLB");
}

// Whether `expected` appear in `events` in that order (others between).
bool InOrder(std::vector<std::string> const & events, std::vector<std::string> const & expected)
{
	std::size_t at = 0;
	for (std::string const & line : events) {
		if (at < expected.size() && line == expected[at]) {
			++at;
		}
	}
	return at == expected.size();
}

void Dump(char const * scenario, Outcome const & outcome)
{
	std::printf("-- %s: exited %d status %d\n", scenario, outcome.Exited ? 1 : 0, outcome.Status);
	for (std::string const & line : outcome.Events) {
		std::printf("   %s\n", line.c_str());
	}
}

// --- files ---

void WriteText(char const * name, char const * text)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file != nullptr) {
		std::fputs(text, file);
		std::fclose(file);
	}
}

std::string ReadText(char const * name)
{
	std::string text;
	std::FILE * const file = std::fopen(name, "rb");
	if (file != nullptr) {
		char buffer[1024];
		std::size_t got;
		while ((got = std::fread(buffer, 1, sizeof(buffer), file)) > 0) {
			text.append(buffer, got);
		}
		std::fclose(file);
	}
	return text;
}

// A CSF file built in memory (the layout as tests/w12u_stringtable_test.cpp
// writes it).
struct Csf
{
	void Int(int value)
	{
		unsigned char bytes[4];
		std::memcpy(bytes, &value, 4);
		Data.insert(Data.end(), bytes, bytes + 4);
	}
	void Entry(char const * label, std::u16string const & text)
	{
		Int(0x4C424C20); // " LBL"
		Int(1);
		Int(static_cast<int>(std::strlen(label)));
		Data.insert(Data.end(), label, label + std::strlen(label));
		Int(0x53545220); // " RTS"
		Int(static_cast<int>(text.size()));
		for (char16_t c : text) {
			unsigned short const inverted = static_cast<unsigned short>(~c);
			Data.push_back(static_cast<unsigned char>(inverted & 0xFF));
			Data.push_back(static_cast<unsigned char>(inverted >> 8));
		}
		++Count;
	}
	void Write(char const * name)
	{
		std::vector<unsigned char> body;
		body.swap(Data);
		Int(0x43534620); // " FSC"
		Int(3);
		Int(Count);
		Int(Count);
		Int(0);
		Int(0);
		Data.insert(Data.end(), body.begin(), body.end());
		std::FILE * const file = std::fopen(name, "wb");
		if (file != nullptr) {
			std::fwrite(Data.data(), 1, Data.size(), file);
			std::fclose(file);
		}
	}
	std::vector<unsigned char> Data;
	int Count = 0;
};

void WriteStrings(char const * name)
{
	Csf csf;
	csf.Entry("TXT_SHORT_TITLE", u"Yuri's Revenge");
	csf.Entry("TXT_CRITICALLY_LOW", u"Only %d KB free");
	csf.Entry("TXT_PREPARECOM_FAILED", u"COM failed");
	csf.Entry("TXT_MOUSE_REQUIRED", u"A mouse is required");
	csf.Entry("TXT_DLL_INVALID", u"%hs is %d.%02d, need %hs");
	csf.Entry("TXT_VIDEO_ERROR", u"Video error");
	csf.Entry("TXT_INVALIDMODE", u"Invalid mode");
	csf.Entry("TXT_INITGAME_FAILED", u"Init failed");
	csf.Write(name);
}

// --- a Blowfish object (the class blowfish.dll provides) ---

struct FakeCipher : IBlowfish
{
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) override
	{
		++Queries;
		QueriedUnknown = Platform_SameId(interfaceId, LocomotionClass::IID_IUnknown);
		*out = this;
		AddRef();
		return 0;
	}
	unsigned long OPENYR_SYSTEM_CALL AddRef() override
	{
		++AddRefs;
		return static_cast<unsigned long>(++References);
	}
	unsigned long OPENYR_SYSTEM_CALL Release() override
	{
		++Releases;
		return static_cast<unsigned long>(--References);
	}
	long OPENYR_SYSTEM_CALL SetKey(int, void const *) override { return 0; }
	long OPENYR_SYSTEM_CALL Encrypt(int, void const *, void *) override { return 0; }
	long OPENYR_SYSTEM_CALL Decrypt(int, void const *, void *) override { return 0; }

	int References = 1; // as made
	int AddRefs = 0;
	int Releases = 0;
	int Queries = 0;
	bool QueriedUnknown = false;
};

std::vector<FakeCipher *> ciphers;
ClassID AskedInterface{};

long MakeCipher(ClassID const & interfaceId, void ** out)
{
	AskedInterface = interfaceId;
	FakeCipher * const cipher = new FakeCipher();
	ciphers.push_back(cipher);
	*out = static_cast<IBlowfish *>(cipher);
	return 0;
}

// --- a DirectDraw object ---

struct Draw : Platform::IDirectDraw
{
	int CreateSurface(Platform::DDSurfaceDesc * desc, Platform::IDirectDrawSurface ** surface, void * outer) override
	{
		(void)outer;
		FakeDDSurface * made = nullptr;
		if ((desc->Caps & Platform::DDSCAPS_PRIMARYSURFACE) != 0) {
			if (!PrimaryWorks) {
				Emit("E primary refused");
				return Platform::DDERR_UNSUPPORTED;
			}
			made = new FakeDDSurface(640, 480, 0, 16, desc->Caps);
			Emit("E primary");
		} else {
			made = new FakeDDSurface(static_cast<int>(desc->Width), static_cast<int>(desc->Height), 0, 16, desc->Caps);
			Emit("E surface " + std::to_string(desc->Width) + "x" + std::to_string(desc->Height));
		}
		made->RedMask = 0xF800;
		made->GreenMask = 0x07E0;
		made->BlueMask = 0x001F;
		*surface = made;
		return Platform::DD_OK;
	}
	int GetCaps(Platform::DDCaps * driverCaps, Platform::DDCaps * helCaps) override
	{
		Emit("E caps " + std::to_string(driverCaps->Size) + (helCaps == nullptr ? " none" : " hel"));
		driverCaps->Caps = 0x4000000u | 0x200u; // colour fills, stretching
		driverCaps->VidMemTotal = VideoMemory;
		return Platform::DD_OK;
	}
	unsigned VideoMemory = 0;
	bool PrimaryWorks = true;
};

Draw draw;

// --- the scenario's answers ---

char const LauncherName[] = "48BC11BD-C4D7-466b-8A31-C6ABBAD47B3E";
char const AppName[] = "29e3bb2a-2f36-11d3-a72c-0090272fa661";
char const AutoPlayName[] = "01AF9993-3492-11d3-8F6F-0060089C05B1";

enum class BlowfishDll { NotLoaded, RegistersNothing, Registers };

struct Scenario
{
	bool LauncherRunning = true;
	bool AppExists = false;
	void * Found = nullptr;
	std::vector<void *> Opens;                 // Open_Mutex(AutoPlayName) in turn, then null
	std::vector<unsigned> Waits;               // Wait_For_Object in turn, then 0
	std::vector<void *> AutoPlayMade;          // Create_Mutex(AutoPlayName) in turn
	std::vector<unsigned> AutoPlayErrors;      // and their last errors
	unsigned long long FreeBytes = 1ull << 30;
	int BoxAnswer = 1;
	BlowfishDll Blowfish = BlowfishDll::Registers;
	int MousePresent = 1;
	int MouseButtons = 3;
	unsigned ComctlVersion = 0x40046; // 4.70
	unsigned VideoMemory = 0x400000;
	unsigned DisplayWidth = 640;  // the display mode Video_Memory_Size adds
	unsigned DisplayHeight = 480;
	unsigned DisplayBits = 16;
	bool ModeWorks = false;
	unsigned Released = 0; // what the DirectDraw object's Release answers
	bool LauncherAnswers = false;
	char const * Strings = nullptr; // a table loaded before WinMain
};

Scenario scene;
std::size_t opens = 0;
std::size_t waits = 0;
std::size_t autoplayMade = 0;
unsigned ticks = 0;

void * OnCreateMutex(char const * name, unsigned * lastError)
{
	if (name == nullptr) {
		// The mouse mutex (WWMouseClass::StartMouseThread 0x7B84F0,
		// converted in wave 23b): unnamed.
		Emit("E mutex (unnamed)");
		*lastError = 0;
		return Handle(0x105);
	}
	Emit(std::string("E mutex ") + name);
	if (std::strcmp(name, LauncherName) == 0) {
		*lastError = scene.LauncherRunning ? 0xB7 : 0;
		return Handle(0x101);
	}
	if (std::strcmp(name, AppName) == 0) {
		*lastError = scene.AppExists ? 0xB7 : 0;
		return Handle(0x201);
	}
	if (std::strcmp(name, AutoPlayName) == 0 && autoplayMade < scene.AutoPlayMade.size()) {
		*lastError = scene.AutoPlayErrors[autoplayMade];
		return scene.AutoPlayMade[autoplayMade++];
	}
	*lastError = 0;
	return Handle(0x999);
}

void * OnOpenMutex(char const * name)
{
	void * const answer = opens < scene.Opens.size() ? scene.Opens[opens++] : nullptr;
	Emit(std::string("E open ") + name + " " + Hex(answer));
	return answer;
}

unsigned OnWait(void * handle, unsigned milliseconds)
{
	unsigned const answer = waits < scene.Waits.size() ? scene.Waits[waits++] : 0;
	Emit("E wait " + Hex(handle) + " " + std::to_string(milliseconds));
	return answer;
}

void OnClose(void * handle)
{
	Emit("E close " + Hex(handle));
}

// The mouse thread (StartMouseThread): not made here, so the start ends
// with the mutex.
void * OnThreadCreate(unsigned stackSize, unsigned (*)(void *), void *, unsigned, unsigned *)
{
	Emit("E thread " + std::to_string(stackSize));
	return nullptr;
}

void OnSleep(unsigned milliseconds)
{
	Emit("E sleep " + std::to_string(milliseconds));
}

void * OnFindWindow(char const * className, char const * title)
{
	Emit(std::string("E find ") + className + (title == nullptr ? " null" : " title"));
	return scene.Found;
}

int OnForeground(void * window)
{
	Emit("E foreground " + Hex(window));
	return 1;
}

int OnShow(void * window, int command)
{
	Emit("E show " + Hex(window) + " " + std::to_string(command));
	return 0;
}

int OnDirectory(char const * path)
{
	Emit(std::string("E cwd ") + path);
	return 1;
}

unsigned OnModuleName(char * buffer, unsigned size)
{
	std::snprintf(buffer, size, "%s", "C:\\Westwood\\YR\\gamemd.exe");
	return static_cast<unsigned>(std::strlen(buffer));
}

unsigned OnThreadId()
{
	return 77;
}

bool OnFreeSpace(char const * root, unsigned long long * available, unsigned long long * total,
	unsigned long long * totalFree)
{
	(void)root;
	*available = scene.FreeBytes;
	*total = scene.FreeBytes * 2;
	*totalFree = scene.FreeBytes;
	return true;
}

int OnBox(void * window, char const * text, char const * caption, unsigned type)
{
	// Line breaks written as "|" (the report is one event a line).
	std::string shown = text;
	for (char & c : shown) {
		if (c == '\n') {
			c = '|';
		}
	}
	Emit("E box " + Hex(window) + " [" + shown + "] [" + caption + "] " + std::to_string(type));
	return scene.BoxAnswer;
}

long RegisterNothing()
{
	Emit("E DllRegisterServer");
	return 0;
}

long RegisterCipher()
{
	Emit("E DllRegisterServer");
	Platform_RegisterComClass(BlowfishEngine::CLSID_Blowfish, MakeCipher);
	return 0;
}

long OldComctl(DllVersionInfo32 * info)
{
	info->Major = scene.ComctlVersion >> 16;
	info->Minor = scene.ComctlVersion & 0xFFFF;
	return 0;
}

void * OnLoadLibrary(char const * name)
{
	Emit(std::string("E load ") + name);
	if (std::strcmp(name, "blowfish.dll") == 0) {
		return scene.Blowfish == BlowfishDll::NotLoaded ? nullptr : Handle(0x501);
	}
	if (std::strcmp(name, "comctl32.dll") == 0) {
		return Handle(0x601);
	}
	return nullptr;
}

void * OnProcAddress(void * module, char const * name)
{
	Emit("E proc " + Hex(module) + " " + name);
	if (module == Handle(0x501) && std::strcmp(name, "DllRegisterServer") == 0) {
		return scene.Blowfish == BlowfishDll::Registers ? reinterpret_cast<void *>(&RegisterCipher)
		                                                : reinterpret_cast<void *>(&RegisterNothing);
	}
	if (module == Handle(0x601) && std::strcmp(name, "DllGetVersion") == 0) {
		return reinterpret_cast<void *>(&OldComctl);
	}
	return nullptr;
}

int OnFreeLibrary(void * module)
{
	Emit("E free " + Hex(module));
	return 1;
}

int OnMetrics(int index)
{
	if (index == 0 || index == 1) { // SM_CXSCREEN, SM_CYSCREEN
		return index == 0 ? 1024 : 768;
	}
	if (index == 0x13) {
		return scene.MousePresent;
	}
	if (index == 0x2B) {
		return scene.MouseButtons;
	}
	return 0;
}

// The registry keys made (each handle its path) and the values written.
std::vector<std::string> registryKeys;

long OnRegistryCreate(unsigned root, char const * path, unsigned access, void ** key)
{
	ChildCheck("registry: under HKEY_CLASSES_ROOT, all access", root == Platform::RegistryClassesRoot
		&& access == Platform::RegistryAllAccess);
	registryKeys.push_back(path);
	*key = Handle(0x900 + registryKeys.size());
	return 0;
}

long OnRegistryWrite(void * key, char const * name, unsigned type, void const * data, unsigned size)
{
	std::size_t const index = reinterpret_cast<std::uintptr_t>(key) - 0x901;
	char const * const text = static_cast<char const *>(data);
	ChildCheck("registry: a key made, its default value, a terminated text", index < registryKeys.size()
		&& name == nullptr && type == Platform::RegistryString && size == std::strlen(text) + 1);
	Emit("E reg " + (index < registryKeys.size() ? registryKeys[index] : std::string("?")) + " = " + text);
	return 0;
}

long OnTypeLib(WideChar const * file, Platform::ITypeLib ** library)
{
	std::string name;
	for (WideChar const * at = file; *at != 0; ++at) {
		name += static_cast<char>(*at);
	}
	Emit("E typelib " + name);
	(void)library;
	return static_cast<long>(0x80029C4Au); // not loaded
}

unsigned short OnRegisterClass(Platform::WindowClass const * windowClass)
{
	Emit(std::string("E class ") + windowClass->ClassName + " " + Hex(windowClass->Instance));
	return 0xC001;
}

void * OnCreateWindow(unsigned exStyle, char const * className, char const * title, unsigned style, int x, int y,
	int width, int height, void *, void *, void * instance, void *)
{
	char text[160];
	std::snprintf(text, sizeof(text), "E window %s %x %x %d %d %d %d", Hex(instance).c_str(), exStyle, style, x, y,
		width, height);
	ChildCheck("window: the class and title", std::strcmp(className, "Yuri's Revenge") == 0
		&& std::strcmp(title, "Yuri's Revenge") == 0);
	Emit(text);
	return Handle(0x701);
}

int OnMoveWindow(void * window, int x, int y, int width, int height, int repaint)
{
	char text[96];
	std::snprintf(text, sizeof(text), "E move %s %d %d %d %d %d", Hex(window).c_str(), x, y, width, height, repaint);
	Emit(text);
	return 1;
}

int OnDirectDrawCreate(Platform::IDirectDraw ** object)
{
	Emit("E ddraw");
	*object = &draw;
	return Platform::DD_OK;
}

int OnCooperate(Platform::IDirectDraw * object, void * window, unsigned flags)
{
	Emit("E coop " + Hex(object == &draw ? Handle(1) : nullptr) + " " + Hex(window) + " " + std::to_string(flags));
	return Platform::DD_OK;
}

int OnMode(Platform::IDirectDraw * object, int width, int height, int bits)
{
	(void)object;
	Emit("E mode " + std::to_string(width) + " " + std::to_string(height) + " " + std::to_string(bits));
	return scene.ModeWorks ? Platform::DD_OK : Platform::DDERR_UNSUPPORTED;
}

unsigned OnRelease(Platform::IDirectDraw * object)
{
	(void)object;
	Emit("E release");
	return scene.Released;
}

// Video_Memory_Size's question (0x4A4130, wave 23b): the screen of the
// scenario, its bytes added to the total.
int OnDisplayMode(Platform::IDirectDraw * object, Platform::DDSurfaceDesc * desc)
{
	Emit("E display mode " + std::to_string(desc->Size) + (object == &draw ? " draw" : " other"));
	desc->Width = scene.DisplayWidth;
	desc->Height = scene.DisplayHeight;
	desc->PixelFormat.RGBBitCount = scene.DisplayBits;
	return Platform::DD_OK;
}

// Main_Game's box (0x48CCC0, wave 23b): Init_Game failed.
int OnIndirectBox(Platform::MessageBoxParams const * params)
{
	Emit("E indirect " + std::to_string(params->Size) + " " + Hex(params->Owner) + " " + Hex(params->Instance) + " ["
		+ params->Text + "] [" + params->Caption + "] " + std::to_string(params->Style) + " "
		+ std::to_string(params->LanguageId) + (params->Icon == nullptr && params->ContextHelpId == 0
			&& params->Callback == nullptr ? " plain" : " extra"));
	return 1;
}

// The thread queue: the launcher's answer (0xBEEF with the section).
bool OnPeek(Platform::Message * message, unsigned first, unsigned last, bool remove)
{
	(void)last;
	(void)remove;
	if (first == 0xBEEF && scene.LauncherAnswers) {
		message->Id = 0xBEEF;
		message->LParam = 0x55;
		return true;
	}
	return false;
}

// The window's queue (the message pump): empty; standing in for the
// window procedure, the WM_DESTROY WinMain posts ends the shutdown state.
int OnPeekWindow(Platform::Message * message, void * window, unsigned first, unsigned last, unsigned remove)
{
	(void)message;
	(void)window;
	(void)first;
	(void)last;
	(void)remove;
	if (Game::ShutdownState == 1) {
		for (Platform_PostedMessage const & posted : Platform_PostedMessages()) {
			if (posted.Id == 2) {
				Emit("E destroyed");
				Game::ShutdownState = 2;
			}
		}
	}
	return 0;
}

char protectedData[] = "UIDATA,3DDATA,MAPS";

void * OnMapSection(std::intptr_t handle)
{
	Emit("E map " + std::to_string(handle));
	return protectedData;
}

void * OnOpenEvent(char const * name)
{
	Emit(std::string("E event ") + name);
	return Handle(0x801);
}

bool OnSetEvent(void * event)
{
	Emit("E set " + Hex(event));
	return true;
}

unsigned OnTime()
{
	ticks += scene.LauncherAnswers ? 1 : 60000;
	return ticks;
}

// Installs the handlers and the scenario's answers (in the child).
void Install()
{
	ciphers.clear();
	draw.VideoMemory = scene.VideoMemory;
	Platform::CreateMutexHandler = OnCreateMutex;
	Platform::OpenMutexHandler = OnOpenMutex;
	Platform::WaitForObjectHandler = OnWait;
	Platform::CloseHandleHandler = OnClose;
	Platform::SleepHandler = OnSleep;
	Platform::FindWindowHandler = OnFindWindow;
	Platform::ForegroundWindowHandler = OnForeground;
	Platform::ShowWindowHandler = OnShow;
	Platform::SetCurrentDirectoryHandler = OnDirectory;
	Platform::ModuleFileNameHandler = OnModuleName;
	Platform::CurrentThreadIdHandler = OnThreadId;
	Platform::DiskFreeSpaceExHandler = OnFreeSpace;
	Platform::MessageBoxHandler = OnBox;
	Platform::LoadLibraryHandler = OnLoadLibrary;
	Platform::GetProcAddressHandler = OnProcAddress;
	Platform::FreeLibraryHandler = OnFreeLibrary;
	Platform::SystemMetricsHandler = OnMetrics;
	Platform::DirectDrawCreate = OnDirectDrawCreate;
	Platform::SetCooperativeLevel = OnCooperate;
	Platform::SetDisplayMode = OnMode;
	Platform::ReleaseDirectDraw = OnRelease;
	Platform::PeekMessageHandler = OnPeek;
	Platform::PeekWindowMessageHandler = OnPeekWindow;
	Platform::SharedSectionMapper = OnMapSection;
	Platform::OpenEventHandler = OnOpenEvent;
	Platform::SetEventHandler = OnSetEvent;
	TimeGetTimeHandler = OnTime;
	registryKeys.clear();
	Platform::RegistryCreateKeyHandler = OnRegistryCreate;
	Platform::RegistryWriteValueHandler = OnRegistryWrite;
	Platform::LoadTypeLibHandler = OnTypeLib;
	Platform::ThreadCreateHandler = OnThreadCreate;
	Platform::GetDisplayMode = OnDisplayMode;
	Platform::MessageBoxIndirectHandler = OnIndirectBox;
	Platform::RegisterClassHandler = OnRegisterClass;
	Platform::CreateWindowExHandler = OnCreateWindow;
	Platform::MoveWindowHandler = OnMoveWindow;
	GameOptionsClass::Instance.ScreenWidth = -1;
	GameOptionsClass::Instance.ScreenHeight = -1;
	GameOptionsClass::Instance.ShellWidth = 800;
	GameOptionsClass::Instance.ShellHeight = 600;
	OSVersionClass::Instance.IsWinNT = true;
	OSVersionClass::Instance.Major = 5;
	Game::Switch16 = true;
	Game::MachineRating = 7; // rated already: Machine_Rating answers it
	DSurface::WindowedMode = false;
	DSurface::IsFocused = true;
	IPXAddressClass::Protocol = 1;
	if (scene.Strings != nullptr) {
		StringTable::LoadFile(scene.Strings);
	}
}

int CallWinMain(char * commandLine)
{
	int const result = System::WinMain(Handle(0x400000), Handle(0x1), commandLine, 5);
	Emit("E return " + std::to_string(result));
	return result;
}

char const BasicIni[] = "[Video]\r\nVideoBackBuffer=no\r\n";

// --- WinMain's scenarios ---

void TestNoLauncher()
{
	scene = Scenario{};
	scene.LauncherRunning = false;
	Outcome const outcome = Run([] {
		Install();
		char line[] = "";
		CallWinMain(line);
		ChildCheck("no launcher: the instance kept", Game::hInstance == Handle(0x400000));
		ChildCheck("no launcher: the thread's id kept", Game::MainThreadId == 77);
		ChildCheck("no launcher: no app mutex", Game::AppMutex == nullptr);
	});
	Relay("no launcher", outcome);
	std::vector<std::string> const events = EventsOf(outcome);
	Check("no launcher: 0, the launcher's mutex closed, nothing more",
		events == std::vector<std::string>{std::string("E mutex ") + LauncherName, "E close 101", "E return 0"}
			&& outcome.Exited && outcome.Status == 0);
}

void TestAlreadyRunning()
{
	scene = Scenario{};
	scene.AppExists = true;
	scene.Found = Handle(0x301);
	Outcome outcome = Run([] {
		Install();
		char line[] = "";
		CallWinMain(line);
		ChildCheck("running: the app mutex forgotten", Game::AppMutex == nullptr);
	});
	Relay("running", outcome);
	Check("running: the window brought forward and restored, the mutex closed, 0",
		EventsOf(outcome) == std::vector<std::string>{std::string("E mutex ") + LauncherName, "E close 101",
			std::string("E mutex ") + AppName, std::string("E find ") + AppName + " null", "E foreground 301",
			"E show 301 9", "E close 201", "E return 0"});

	scene.Found = nullptr;
	outcome = Run([] {
		Install();
		char line[] = "";
		CallWinMain(line);
	});
	Relay("running, no window", outcome);
	Check("running, no window: the mutex closed, 0",
		EventsOf(outcome) == std::vector<std::string>{std::string("E mutex ") + LauncherName, "E close 101",
			std::string("E mutex ") + AppName, std::string("E find ") + AppName + " null", "E close 201",
			"E return 0"});
}

// The autoplay mutex: held (the wait fails: closed), then made by someone
// else (closed, 2.5 s), then made. The command line's -? (trimmed of its
// tabs) refuses the start: 1, through the shared shutdown.
void TestHelp()
{
	scene = Scenario{};
	scene.Opens = {Handle(0x401), nullptr};
	scene.Waits = {0xFFFFFFFFu};
	scene.AutoPlayMade = {Handle(0x402), Handle(0x403)};
	scene.AutoPlayErrors = {0xB7, 0};
	WriteText("RA2MD.INI", BasicIni);
	Outcome const outcome = Run([] {
		Install();
		static char line[] = "  alpha   \t-?\t beta";
		CallWinMain(line);
		// strtok's ends, the words trimmed in place and upper-cased by the
		// parse up to the -?.
		ChildCheck("help: the first word parsed (upper case) in place", std::strcmp(line + 2, "ALPHA") == 0);
		ChildCheck("help: the second trimmed in place", std::strcmp(line + 10, "-?") == 0);
		ChildCheck("help: the third split off, not parsed", std::strcmp(line + 15, "beta") == 0);
		ChildCheck("help: COM never opened, closed by the shutdown", Platform_OleInitializeCount() == 0);
		ChildCheck("help: the application disconnected", Platform_LastDisconnectedObject() == &Game::Application);
		ChildCheck("help: no settings read", InputManagerClass::Instance == nullptr);
		ChildCheck("help: the autoplay mutex held", Game::AutoPlayMutex == Handle(0x403));
	});
	Relay("help", outcome);
	std::vector<std::string> const events = EventsOf(outcome);
	Check("help: the autoplay mutex's three tries, the directory, 1",
		InOrder(events, {std::string("E mutex ") + AppName, std::string("E open ") + AutoPlayName + " 401",
			"E wait 401 30000", "E close 401", std::string("E mutex ") + AutoPlayName, "E close 402",
			"E sleep 2500", std::string("E open ") + AutoPlayName + " 0", std::string("E mutex ") + AutoPlayName,
			"E cwd C:\\Westwood\\YR\\", "E return 1"})
			&& !Registered(events));
}

// Twenty words: the twentieth (-?) is not taken. The settings, then less
// than 8 MB free: TXT_CRITICALLY_LOW formatted with 0, answered No: 1.
void TestLowDisk()
{
	scene = Scenario{};
	scene.Opens = {Handle(0x404)};
	scene.FreeBytes = 4ull << 20; // 4,096 KB
	scene.BoxAnswer = 7;
	scene.Strings = "w23a_pre.str";
	WriteText("RA2MD.INI",
		"[Video]\r\nVideoBackBuffer=no\r\nAllowModeToggle=yes\r\nScreenWidth=1024\r\nScreenHeight=768\r\n"
		"[Network]\r\nSocket=5\r\nDestNet=1.2.a.ff.5\r\n");
	Outcome const outcome = Run([] {
		Install();
		static char line[] = "x x x x x x x x x x x x x x x x x x x -?";
		CallWinMain(line);
		ChildCheck("low disk: VideoBackBuffer", !Game::VideoBackBuffer);
		ChildCheck("low disk: AllowModeToggle", Game::AllowModeToggle);
		ChildCheck("low disk: the screen size", GameOptionsClass::Instance.ScreenWidth == 1024
			&& GameOptionsClass::Instance.ScreenHeight == 768);
		ChildCheck("low disk: socket 0x4005, high byte first", IPXManagerClass::Instance.Socket == 0x0540);
		unsigned char network[4] = {};
		unsigned char node[6] = {};
		SessionClass::Instance.DestNet.Get(network, node);
		ChildCheck("low disk: the destination network (bytes 1, 2, 0x0A, 0xFF)", SessionClass::Instance.HasDestNet == 1
			&& network[0] == 1 && network[1] == 2 && network[2] == 0x0A && network[3] == 0xFF);
		ChildCheck("low disk: its node all 0xFF", node[0] == 0xFF && node[1] == 0xFF && node[2] == 0xFF
			&& node[3] == 0xFF && node[4] == 0xFF && node[5] == 0xFF);
		ChildCheck("low disk: the input manager, its word at +0x31C set",
			InputManagerClass::Instance != nullptr && InputManagerClass::Instance->unknown_31C == 1);
		ChildCheck("low disk: COM never opened", Platform_OleInitializeCount() == 0);
		ChildCheck("low disk: no shutdown", Platform_LastDisconnectedObject() == nullptr);
	});
	Relay("low disk", outcome);
	std::vector<std::string> const events = EventsOf(outcome);
	Check("low disk: the question, No: 1",
		InOrder(events, {std::string("E open ") + AutoPlayName + " 404", "E wait 404 30000",
			"E box 0 [Only 0 KB free] [Yuri's Revenge] 36", "E return 1"})
			&& !Has(events, std::string("E mutex ") + AutoPlayName) && !Registered(events));
}

// The class of blowfish.dll cannot be made: TXT_PREPARECOM_FAILED and exit
// 1, after the 78 class objects.
void TestComFails(BlowfishDll dll, char const * scenario)
{
	scene = Scenario{};
	scene.Blowfish = dll;
	scene.FreeBytes = 4ull << 20; // the question answered Yes
	scene.BoxAnswer = 6;
	scene.Strings = "w23a_pre.str";
	WriteText("RA2MD.INI", BasicIni);
	Outcome const outcome = Run([] {
		Install();
		Platform::MessageBoxHandler = [](void * window, char const * text, char const * caption, unsigned type) {
			OnBox(window, text, caption, type);
			if (std::strcmp(text, "COM failed") != 0) {
				return 6;
			}
			ChildCheck("COM: opened once", Platform_OleInitializeCount() == 1);
			std::vector<Platform_ClassObject> const & made = Platform_RegisteredClassObjects();
			ChildCheck("COM: 78 class objects", made.size() == 78);
			ChildCheck("COM: 78 numbers kept", Game::COMClasses.Count == 78);
			if (made.size() == 78 && Game::COMClasses.Count == 78) {
				ClassID const application{0xB45A4A81u, 0x86DA, 0x11D1, {0xB7, 0x06, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
				ClassID const stream{0xB48FA168u, 0x646F, 0x11D2, {0x9B, 0x74, 0x00, 0x10, 0x4B, 0x97, 0x2F, 0xE8}};
				ClassID const alpha{0x623C7584u, 0x74E7, 0x11D2, {0xB8, 0xF5, 0x00, 0x60, 0x08, 0xC8, 0x09, 0xED}};
				ChildCheck("COM: the automation factory first", Platform_SameId(made[0].Id, application)
					&& made[0].Object == &TiberianSunClassFactory::Instance && made[0].Registration == 1);
				ChildCheck("COM: CStreamClass second", Platform_SameId(made[1].Id, stream) && made[1].Object != nullptr);
				ChildCheck("COM: AlphaShapeClass last", Platform_SameId(made[77].Id, alpha));
				bool numbers = true;
				for (int i = 0; i < 78; ++i) {
					numbers = numbers && Game::COMClasses.Items[i] == static_cast<unsigned long>(i + 1)
						&& made[static_cast<std::size_t>(i)].Registration == static_cast<unsigned long>(i + 1);
				}
				ChildCheck("COM: the numbers 1 to 78 in order", numbers);
			}
			ChildCheck("COM: the application on the running-object table",
				Platform_IsActiveObjectRegistered(Game::ApplicationRegistration));
			return 1;
		};
		char line[] = "";
		CallWinMain(line);
	});
	Relay(scenario, outcome);
	std::vector<std::string> const events = EventsOf(outcome);
	bool const loaded = dll != BlowfishDll::NotLoaded;
	std::vector<std::string> expected{"E box 0 [Only 0 KB free] [Yuri's Revenge] 36", "E load blowfish.dll"};
	if (loaded) {
		expected.insert(expected.end(), {"E proc 501 DllRegisterServer", "E DllRegisterServer", "E free 501"});
	}
	expected.insert(expected.end(), Registration.begin(), Registration.end());
	expected.push_back("E box 0 [COM failed] [Yuri's Revenge] 48");
	Check((std::string(scenario) + ": the DLL tried, the server registered, the message, exit 1").c_str(),
		InOrder(events, expected) && (loaded || !Has(events, "E proc 501 DllRegisterServer"))
			&& !Has(events, "E return 1") && outcome.Exited && outcome.Status == 1);
}

// The DLL registers the class: made, run, asked for IUnknown, all let go.
// Then no string table: the fixed message and 0.
void TestNoStrings()
{
	scene = Scenario{};
	scene.Opens = {Handle(0x404)};
	WriteText("RA2MD.INI", BasicIni);
	std::remove("ra2md.csf");
	Outcome const outcome = Run([] {
		Install();
		Game::RequiredCD = 1;
		char line[] = "";
		CallWinMain(line);
		ChildCheck("no strings: one cipher made", ciphers.size() == 1);
		if (ciphers.size() == 1) {
			FakeCipher const & cipher = *ciphers[0];
			ChildCheck("no strings: made as IUnknown", Platform_SameId(AskedInterface, LocomotionClass::IID_IUnknown));
			ChildCheck("no strings: asked once for IUnknown", cipher.Queries == 1 && cipher.QueriedUnknown);
			ChildCheck("no strings: every reference let go", cipher.References == 0 && cipher.Releases == 2);
		}
		ChildCheck("no strings: the language archives", MixFileClass::LANGMD != nullptr
			&& MixFileClass::LANGUAGE != nullptr);
		// Asked again through SetRequiredCD, which takes any disc for
		// Yuri's Revenge's (2).
		ChildCheck("no strings: the CD wanted again", Game::RequiredCD == 2);
		ChildCheck("no strings: COM still open", Platform_OleInitializeCount() == 1);
	});
	Relay("no strings", outcome);
	std::vector<std::string> const events = EventsOf(outcome);
	Check("no strings: the DLL registered, the mouse thread, the fixed message, 0",
		InOrder(events, {"E load blowfish.dll", "E proc 501 DllRegisterServer", "E DllRegisterServer",
			"E free 501", Registration[0], Registration[1], Registration[2], "E mutex (unnamed)", "E thread 4096",
			"E box 0 [Unable to initialize 'ra2.csf', please reinstall Red Alert.|Keine Initialisierung von "
			"'ra2.csf' m\xF6glich. Bitte installieren Sie Red Alert erneut.|Initialisation de 'ra2.csf' "
			"impossible. Veuillez r\xE9installer Red Alert.] [Red Alert 2] 16",
			"E return 0"}));
	// The registration's eleven keys, ten with a value; the server's path
	// the module's file name.
	int values = 0;
	bool server = false;
	std::string const serverSuffix = "\\InprocServer32 = C:\\Westwood\\YR\\gamemd.exe";
	for (std::string const & line : events) {
		if (line.rfind("E reg ", 0) == 0) {
			++values;
			server = server || (line.rfind("E reg CLSID\\{", 0) == 0 && line.size() > serverSuffix.size()
				&& line.compare(line.size() - serverSuffix.size(), serverSuffix.size(), serverSuffix) == 0);
		}
	}
	Check("no strings: the server's ten values, its path", values == 10 && server);
}

// No mouse: TXT_MOUSE_REQUIRED and exit 1; FreeGameData (atexit) closes
// the two mutexes.
void TestNoMouse()
{
	scene = Scenario{};
	scene.Opens = {Handle(0x404)};
	scene.MouseButtons = 0;
	WriteText("RA2MD.INI", BasicIni);
	Outcome const outcome = Run([] {
		Install();
		char line[] = "";
		CallWinMain(line);
	});
	Relay("no mouse", outcome);
	std::vector<std::string> const events = EventsOf(outcome);
	Check("no mouse: the message, exit 1, then FreeGameData",
		InOrder(events, {"E mutex (unnamed)", "E thread 4096", "E box 0 [A mouse is required] [Yuri's Revenge] 16",
			"E close 404", "E close 201"})
			&& !Has(events, "E load comctl32.dll") && outcome.Exited && outcome.Status == 1);
}

// comctl32.dll 4.0: TXT_DLL_INVALID with the name, 4 and 70; exit 1.
void TestOldComctl()
{
	scene = Scenario{};
	scene.Opens = {Handle(0x404)};
	scene.ComctlVersion = 0x40000;
	WriteText("RA2MD.INI", BasicIni);
	Outcome const outcome = Run([] {
		Install();
		char line[] = "";
		CallWinMain(line);
	});
	Relay("old comctl32", outcome);
	std::vector<std::string> const events = EventsOf(outcome);
	Check("old comctl32: the message, exit 1",
		InOrder(events, {"E load comctl32.dll", "E proc 601 DllGetVersion", "E free 601",
			"E box 0 [comctl32.dll is 4.70, need comctl32.dll] [Yuri's Revenge] 16"})
			&& !HasPrefix(events, "E class ") && !HasPrefix(events, "E window ") && outcome.Exited
			&& outcome.Status == 1);
}

// No size in the settings, Windows 2000 with more than 2 MB of video
// memory: 800 x 600. The window at the shell size, DirectDraw exclusive;
// the mode fails, again at 640 x 480: the object let go (its two
// references left reported), TXT_VIDEO_ERROR over the window, exit 1.
void TestVideoError()
{
	scene = Scenario{};
	scene.Opens = {Handle(0x404)};
	// 0x26A000 + 640 x 480 x 2 + 0x20000, in whole megabytes: 0x300000,
	// over 0x200000 (800 x 600).
	scene.VideoMemory = 0x26A000;
	scene.Released = 2;
	WriteText("RA2MD.INI", BasicIni);
	Outcome const outcome = Run([] {
		Install();
		Platform::MessageBoxHandler = [](void * window, char const * text, char const * caption, unsigned type) {
			OnBox(window, text, caption, type);
			if (std::strcmp(text, "Video error") == 0) {
				ChildCheck("video: 640 x 480 kept", GameOptionsClass::Instance.ScreenWidth == 640
					&& GameOptionsClass::Instance.ScreenHeight == 480);
				ChildCheck("video: the window's bounds", DSurface::WindowBounds.X == 0 && DSurface::WindowBounds.Y == 0
					&& DSurface::WindowBounds.Width == 640 && DSurface::WindowBounds.Height == 480);
				ChildCheck("video: DirectDraw let go", Platform::DirectDraw == nullptr);
				ChildCheck("video: the window's show command kept", MainWindow::ShowCommand == 5
					&& Game::hWnd == Handle(0x701));
				ChildCheck("video: the map on the running-object table",
					Platform_IsActiveObjectRegistered(Game::ActiveObjectRegistration));
			}
			return 1;
		};
		char line[] = "";
		CallWinMain(line);
	});
	Relay("video error", outcome);
	std::vector<std::string> const events = EventsOf(outcome);
	// Video_Memory_Size makes its own DirectDraw (no window yet), asks the
	// card and the display mode, and reports the 2 references its release
	// leaves.
	Check("video error: 800 x 600 tried, then 640 x 480, the messages, exit 1",
		InOrder(events, {"E ddraw", "E caps 316 none", "E display mode 108 draw", "E release",
			"E box 0 [DDRAW.DLL Error code = 00000002] [Direct X] 48", "E class Yuri's Revenge 400000",
			"E window 400000 8 82000000 0 0 1024 768", "E show 701 1", "E ddraw", "E coop 1 701 17",
			"E mode 800 600 16", "E mode 640 480 16", "E release",
			"E box 701 [DDRAW.DLL Error code = 00000002] [Direct X] 48", "E box 701 [Video error] [Yuri's Revenge] 48",
			"E close 404"})
			&& outcome.Exited && outcome.Status == 1);
}

// AllowModeToggle and windowed: the window at 640 x 480, DirectDraw
// normal, the sizes set without a mode. The primary surface is two bytes;
// the focus there; the launcher never answers (the clock runs out): exit 1.
void TestNoLauncherAnswer()
{
	scene = Scenario{};
	scene.Opens = {Handle(0x404)};
	WriteText("RA2MD.INI", "[Video]\r\nAllowModeToggle=yes\r\n");
	Outcome const outcome = Run([] {
		Install();
		DSurface::WindowedMode = true;
		TimeGetTimeHandler = []() -> unsigned {
			Emit("E time pumped " + std::to_string(MessagePumpCount));
			ChildCheck("windowed: the sizes", DSurface::WindowBounds.Width == 640 && DSurface::WindowBounds.Height == 480
				&& Drawing::RenderWidth == 640 && Drawing::RenderHeight == 480 && Drawing::RenderBitsPerPixel == 16);
			ChildCheck("windowed: 16 bits", Game::Switch16 && DSurface::Primary != nullptr);
			ChildCheck("windowed: the show command kept", MainWindow::ShowCommand == 5);
			ticks += 60000;
			return ticks;
		};
		char line[] = "";
		CallWinMain(line);
	});
	Relay("no launcher answer", outcome);
	std::vector<std::string> const events = EventsOf(outcome);
	Check("no launcher answer: the window, the primary, a pump, exit 1",
		InOrder(events, {"E ddraw", "E caps 316 none", "E display mode 108 draw", "E release",
			"E class Yuri's Revenge 400000", "E window 400000 0 2ca0000 0 0 0 0", "E move 701 0 0 640 480 1",
			"E show 701 1", "E ddraw", "E coop 1 701 8", "E primary",
			"E time pumped 1", "E close 404"})
			&& !Has(events, "E mode 640 480 16") && outcome.Exited && outcome.Status == 1);
}

// Not 16 bits (no primary surface): TXT_INVALIDMODE and the shutdown
// (Game::ShutDown); the start goes on after it, here to the launcher,
// which never answers: exit 1.
void TestInvalidMode()
{
	scene = Scenario{};
	scene.Opens = {Handle(0x404)};
	scene.ModeWorks = true;
	WriteText("RA2MD.INI", BasicIni);
	Outcome const outcome = Run([] {
		Install();
		draw.PrimaryWorks = false;
		char line[] = "";
		CallWinMain(line);
	});
	Relay("invalid mode", outcome);
	std::vector<std::string> const events = EventsOf(outcome);
	Check("invalid mode: the mode set, the message, the shutdown, exit 1",
		InOrder(events, {"E mode 800 600 16", "E primary refused",
			"E box 701 [DDRAW.DLL Error code = 80004001] [Direct X] 48",
			"E box 701 [Invalid mode] [Yuri's Revenge] 48", "E destroyed", "E close 404", "E close 201"})
			&& outcome.Exited && outcome.Status == 1);
}

// All the way: the launcher answers, the surfaces, buffers and mouse are
// made, the intro flag is written back (through a file opened for reading:
// the settings stay as they were), the game runs with the twenty words,
// the window is closed and everything shut down: 0.
void TestThrough()
{
	scene = Scenario{};
	scene.Opens = {Handle(0x404)};
	scene.LauncherAnswers = true;
	scene.ModeWorks = true;
	char const ini[] = "[Video]\r\nVideoBackBuffer=no\r\nScreenWidth=640\r\nScreenHeight=480\r\n";
	WriteText("RA2MD.INI", ini);
	unsigned const options = 7;
	Outcome const outcome = Run([options] {
		Install();
		Platform::Registry_Set_Value(Platform::RegistryLocalMachine, "SOFTWARE\\Westwood\\WOLAPI", "Options",
			Platform::RegistryDword, &options, 4);
		GameOptionsClass::Instance.ShellWidth = 640;
		GameOptionsClass::Instance.ShellHeight = 480;
		// Main_Game (0x48CCC0, wave 23b) runs Init_Game for real, as far as
		// the disc: the dialog frame counts as loaded (empty rectangles,
		// allocated: the shutdown's ReleaseAllArt frees them),
		// the game runs without CDs and wants disc 4, so its box comes up;
		// the box (a dialog) is answered Cancel as soon as it is handed its
		// answer's address. Init_Game gives up (1) and Main_Game returns.
		OwnerDraw::MainScreenRect = new RectangleStruct{0, 0, 0, 0};
		OwnerDraw::SideTopRect = new RectangleStruct{0, 0, 0, 0};
		OwnerDraw::ButtonBackgroundRect = new RectangleStruct{0, 0, 0, 0};
		OwnerDraw::SmallButtonAnimRect = new RectangleStruct{0, 0, 0, 0};
		OwnerDraw::SideBottomRect = new RectangleStruct{0, 0, 0, 0};
		OwnerDraw::LowerScreenRect = new RectangleStruct{0, 0, 0, 0};
		OwnerDraw::ButtonBackgroundCount = 0;
		OwnerDraw::FrameLoaded = true;
		Seam::Media_NoCD = true;
		Game::RequiredCD = 4;
		static int dialog = 0;
		Platform::FindResourceHandler = [](void *, char const *, char const *) -> void * { return &dialog; };
		Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
		Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
		Platform::CreateDialogIndirectHandler = [](void *, void const *, void *, Platform::DialogProc,
													std::intptr_t) -> void * {
			Emit("E dialog");
			return &dialog;
		};
		Platform::SetWindowLongHandler = [](void * window, int index, std::intptr_t value) -> std::intptr_t {
			if (window == &dialog && index == 8 && value != 0) {
				*reinterpret_cast<int *>(value) = 1; // Cancel
			}
			return 0;
		};
		static char line[] = "a b c d e f g h i j k l m n o p q r s t u";
		int const result = CallWinMain(line);
		ChildCheck("through: 0", result == 0);
		ChildCheck("through: the show command kept", MainWindow::ShowCommand == 5);
		ChildCheck("through: the filter set", Platform::Exception_Filter() == &Game::Unhandled_Exception_Filter);
		ChildCheck("through: the hidden surface is the temporary one", DSurface::Temp == DSurface::Hidden
			&& DSurface::Hidden != nullptr);
		ChildCheck("through: the z buffer", ZBuffer::Instance != nullptr && ZBuffer::Instance->Unknown24 == 0x8000);
		ChildCheck("through: the alpha buffer", ABuffer::Instance != nullptr);
		ChildCheck("through: the mouse", WWMouseClass::Instance != nullptr);
		ChildCheck("through: no CD drive", CDDriveManagerClass::Instance.unknown_6C == 0);
		ChildCheck("through: the map off the running-object table",
			Game::ActiveObjectRegistration == 0xFFFFFFFFul);
		ChildCheck("through: COM closed", Platform_OleInitializeCount() == 0);
		ChildCheck("through: the shutdown state left by the window", Game::ShutdownState == 2);
		ChildCheck("through: the redraw flag cleared", !MSEngine::RedrawPending);
	});
	Relay("through", outcome);
	std::vector<std::string> const events = EventsOf(outcome);
	Check("through: the mode, the launcher, the surfaces, the game, the shutdown, 0",
		InOrder(events, {"E class Yuri's Revenge 400000", "E window 400000 8 82000000 0 0 1024 768", "E show 701 1",
			"E ddraw", "E coop 1 701 17", "E mode 640 480 16", "E primary",
			"E event D6E7FC97-64F9-4d28-B52C-754EDF721C6F", "E set 801", "E close 801", "E map 85",
			"E surface 472x480", "E surface 168x480", "E surface 640x480",
			"E dialog", "E destroyed", "E return 0"})
			&& !Has(events, "E display mode 108 draw") && outcome.Exited && outcome.Status == 0);
	Check("through: the settings file as it was (written through a read handle)", ReadText("RA2MD.INI") == ini);
}

// --- the helpers, in this process ---

ClassID const TestClass{0x12345678u, 1, 2, {3, 4, 5, 6, 7, 8, 9, 10}};

void TestUnknownPointer()
{
	ciphers.clear();
	Platform_RegisterComClass(TestClass, MakeCipher);
	FakeCipher old;
	UnknownPointer pointer;
	pointer.Pointer = &old;
	// In-process (context 1): made straight into the pointer.
	long result = pointer.CreateInstance(TestClass, nullptr, 1);
	Check("CreateInstance in process: S_OK, the old one released once", result == 0 && old.Releases == 1);
	Check("CreateInstance in process: the new one held, not asked again", ciphers.size() == 1
		&& pointer.Pointer == ciphers[0] && ciphers[0]->Queries == 0 && ciphers[0]->References == 1);
	// A local server (4): made, run, asked for IUnknown, the first let go.
	result = pointer.CreateInstance(TestClass, nullptr, 4);
	Check("CreateInstance local: S_OK, the one held released", result == 0 && ciphers.size() == 2
		&& ciphers[0]->Releases == 1 && ciphers[0]->References == 0);
	Check("CreateInstance local: asked once for IUnknown, one reference left", pointer.Pointer == ciphers[1]
		&& ciphers[1]->Queries == 1 && ciphers[1]->QueriedUnknown && ciphers[1]->References == 1);
	// Not registered: the error; in process the pointer is cleared, as a
	// local server it is left (released already).
	ClassID const missing{0x9999u, 0, 0, {}};
	FakeCipher * const held = ciphers[1];
	result = pointer.CreateInstance(missing, nullptr, 7);
	Check("CreateInstance local, no class: the error, the stale pointer left", result == static_cast<long>(0x80040154u)
		&& pointer.Pointer == held && held->References == 0);
	FakeCipher another;
	pointer.Pointer = &another;
	result = pointer.CreateInstance(missing, nullptr, 3);
	Check("CreateInstance in process, no class: the error, null", result == static_cast<long>(0x80040154u)
		&& pointer.Pointer == nullptr && another.Releases == 1);
	// An outer object is refused (CLASS_E_NOAGGREGATION) by the registry.
	result = pointer.CreateInstance(TestClass, &another, 1);
	Check("CreateInstance with an outer object: refused", result == static_cast<long>(0x80040110u)
		&& pointer.Pointer == nullptr);

	// Release: the object's Release, the pointer kept; null: nothing.
	FakeCipher last;
	pointer.Pointer = &last;
	pointer.Release();
	Check("Release: once, the pointer kept", last.Releases == 1 && pointer.Pointer == &last);
	pointer.Pointer = nullptr;
	pointer.Release();
	Check("Release without one: nothing", last.Releases == 1);
}

std::string boxText;
std::string boxCaption;
void * boxWindow = nullptr;
unsigned boxType = 0;

void TestWideMessageBox()
{
	Platform::MessageBoxHandler = [](void * window, char const * text, char const * caption, unsigned type) {
		boxWindow = window;
		boxText = text;
		boxCaption = caption;
		boxType = type;
		return 7;
	};
	int const answer = Game::Wide_Message_Box(Handle(0x55), u"Disk full\nRetry?", u"Yuri's Revenge", 0x24);
	Check("Wide_Message_Box: narrowed, shown, the answer", answer == 7 && boxWindow == Handle(0x55)
		&& boxText == "Disk full\nRetry?" && boxCaption == "Yuri's Revenge" && boxType == 0x24);
	// Each unit to its low byte.
	Game::Wide_Message_Box(nullptr, u"caf\u00E9 \u0141", u"t", 0);
	Check("Wide_Message_Box: the low bytes", boxText == "caf\xE9 \x41" && boxWindow == nullptr);
	// Too long: what fits of 0x1400 bytes, cut and ended (FIX
	// MessageBoxTextEnded; the executable reads on past the buffers).
	if constexpr (Fixes::Enabled) {
		std::u16string const longText(0x1500, u'a');
		std::u16string const longCaption(0x900, u'b');
		Game::Wide_Message_Box(nullptr, longText.c_str(), longCaption.c_str(), 0x10);
		Check("Wide_Message_Box: a long text cut to 0x13FF (FIX)", boxText == std::string(0x13FF, 'a'));
		Check("Wide_Message_Box: a long caption cut to 0x7FF (FIX)", boxCaption == std::string(0x7FF, 'b'));
	}
	Platform::MessageBoxHandler = nullptr;
}

std::vector<int> reported;
std::vector<std::string> ddrawCalls;
unsigned releaseAnswer = 0;
int createAnswer = Platform::DD_OK;
int coopAnswer = Platform::DD_OK;

void TestDirectDrawHelpers()
{
	Check("Video_Check_Stub: true either way", Video_Check_Stub(false) && Video_Check_Stub(true));

	Drawing::DirectDrawErrorHandler = [](int error) { reported.push_back(error); };
	Platform::DirectDrawCreate = [](Platform::IDirectDraw ** object) {
		ddrawCalls.push_back("create");
		if (createAnswer == Platform::DD_OK) {
			*object = &draw;
		}
		return createAnswer;
	};
	Platform::SetCooperativeLevel = [](Platform::IDirectDraw * object, void * window, unsigned flags) {
		ddrawCalls.push_back("coop " + std::to_string(object == &draw) + " " + Hex(window) + " "
			+ std::to_string(flags));
		return coopAnswer;
	};
	Platform::ReleaseDirectDraw = [](Platform::IDirectDraw * object) {
		ddrawCalls.push_back("release " + std::to_string(object == &draw));
		return releaseAnswer;
	};
	Game::hWnd = Handle(0x77);

	// An object already there: nothing.
	Platform::DirectDraw = &draw;
	Prep_Direct_Draw();
	Check("Prep_Direct_Draw with an object: nothing", ddrawCalls.empty() && reported.empty());
	// Made, full screen: exclusive (0x11) for the game window.
	Platform::DirectDraw = nullptr;
	DSurface::WindowedMode = false;
	Prep_Direct_Draw();
	Check("Prep_Direct_Draw full screen", Platform::DirectDraw == &draw
		&& ddrawCalls == std::vector<std::string>{"create", "coop 1 77 17"} && reported.empty());
	// Windowed: normal (8); a refused level reported.
	ddrawCalls.clear();
	Platform::DirectDraw = nullptr;
	DSurface::WindowedMode = true;
	coopAnswer = static_cast<int>(0x887600A0u);
	Prep_Direct_Draw();
	Check("Prep_Direct_Draw windowed, refused: reported", Platform::DirectDraw == &draw
		&& ddrawCalls == std::vector<std::string>{"create", "coop 1 77 8"}
		&& reported == std::vector<int>{static_cast<int>(0x887600A0u)});
	// Not made: reported, no level.
	ddrawCalls.clear();
	reported.clear();
	Platform::DirectDraw = nullptr;
	createAnswer = static_cast<int>(0x80004005u);
	Prep_Direct_Draw();
	Check("Prep_Direct_Draw not made: reported only", Platform::DirectDraw == nullptr
		&& ddrawCalls == std::vector<std::string>{"create"}
		&& reported == std::vector<int>{static_cast<int>(0x80004005u)});

	// Release: none, nothing; references left reported; null either way.
	ddrawCalls.clear();
	reported.clear();
	Release_Direct_Draw();
	Check("Release_Direct_Draw without one: nothing", ddrawCalls.empty() && reported.empty());
	Platform::DirectDraw = &draw;
	releaseAnswer = 0;
	Release_Direct_Draw();
	Check("Release_Direct_Draw: let go", Platform::DirectDraw == nullptr
		&& ddrawCalls == std::vector<std::string>{"release 1"} && reported.empty());
	Platform::DirectDraw = &draw;
	releaseAnswer = 3;
	Release_Direct_Draw();
	Check("Release_Direct_Draw: three left, reported as an error", Platform::DirectDraw == nullptr
		&& reported == std::vector<int>{3});

	ddrawCalls.clear();
	reported.clear();
	Drawing::DirectDrawErrorHandler = nullptr;
	Game::hWnd = nullptr;
	DSurface::WindowedMode = false;
	createAnswer = Platform::DD_OK;
	coopAnswer = Platform::DD_OK;
}

} // namespace

int main()
{
	mkdir("w23a_winmain.d", 0755);
	if (chdir("w23a_winmain.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	WriteStrings("w23a_pre.csf");
	// The palettes the start-up copies (Init_Game): the executable copies
	// a missing one from null (FIX InitGamePaletteNull), so both builds
	// find them here (all 0).
	for (char const * name : {"UNITSNO.PAL", "TEMPERAT.PAL", "WAYPOINT.PAL", "ANIM.PAL", "PALETTE.PAL",
			 "CAMEO.PAL", "MOUSEPAL.PAL"}) {
		std::vector<unsigned char> const bytes(0x300, 0);
		if (std::FILE * const file = std::fopen(name, "wb")) {
			std::fwrite(bytes.data(), 1, bytes.size(), file);
			std::fclose(file);
		}
	}

	TestUnknownPointer();
	TestWideMessageBox();
	TestDirectDrawHelpers();

	TestNoLauncher();
	TestAlreadyRunning();
	TestHelp();
	TestLowDisk();
	TestComFails(BlowfishDll::RegistersNothing, "COM, nothing registered");
	TestComFails(BlowfishDll::NotLoaded, "COM, no DLL");
	TestNoStrings();
	WriteStrings("ra2md.csf");
	TestNoMouse();
	TestOldComctl();
	TestVideoError();
	TestNoLauncherAnswer();
	if constexpr (Fixes::Enabled) {
		TestInvalidMode(); // FIX StartupNoPrimary: the executable asks the null primary's depth
	}
	TestThrough();

	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w23a_winmain: all passed\n");
	return 0;
}
