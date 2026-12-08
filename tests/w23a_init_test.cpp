// VERIFIES 0x52D430
// VERIFIES 0x52CD70
// VERIFIES 0x530460
// VERIFIES 0x5312A0
// VERIFIES 0x5355D0
// VERIFIES 0x776880
// VERIFIES 0x7768A0
//
// Wave 23a (foundation): the start-up code of Init.CPP (game/init.h): the
// rules files, the archives after the bootstrap ones, the legal screen,
// the machine's rating, and the Windows Help helpers the dialog
// procedures share. Expected values by hand from the disassembly.
//
// The files are written into this test's own directory (w23a_init.d);
// archives are empty old ones (count 0, size 0). The searches go through
// the find-file shim (handlers answering the listed names) or the
// host's literal path. Dialogs, list boxes and Windows Help are the
// window shims' handlers, recorded. The rating's processor is a family-15
// one (Pentium 4: CPUID leaf 1 EAX 0xF10) without a performance counter
// (speed 0), 300 MB of memory, a DirectDraw stand-in with 16 MB of video
// memory and two DSurfaces whose copies are counted against a clock that
// moves 100 ms per reading.
#include "audio/audiocontroller.h"
#include "cddrive/cddrivemanagerclass.h"
#include "file/cdfileclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "game/init.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "mix/mixfileclass.h"
#include "pending/seams_media.h"
#include "platform/cpu.h"
#include "platform/crashprobe.h"
#include "platform/ddraw.h"
#include "platform/findfile.h"
#include "platform/perfcounter.h"
#include "platform/systeminfo.h"
#include "platform/time.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "theme/themeclass.h"
#include "ui/ui.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdint>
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

void Write(char const * name, char const * text, std::size_t size)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file != nullptr) {
		std::fwrite(text, 1, size, file);
		std::fclose(file);
	}
}

void WriteText(char const * name, char const * text)
{
	Write(name, text, std::strlen(text));
}

void WriteArchive(char const * name)
{
	char const empty[10] = {}; // a plain archive (no flags) of no files
	Write(name, empty, sizeof empty);
}

// --- the find-file shim: the names listed, in order ---

std::vector<std::string> matches;
std::vector<std::string> patterns;
bool mapsOnly = false; // only the map searches find anything
std::size_t nextMatch = 0;
int handle = 0x77;

void * FindFirst(char const * pattern, Platform::FindData * data)
{
	patterns.emplace_back(pattern);
	nextMatch = 0;
	if (matches.empty() || (mapsOnly && std::strncmp(pattern, "MAPS", 4) != 0)) {
		return Platform::Find_Invalid();
	}
	*data = Platform::FindData{};
	std::strcpy(data->FileName, matches[nextMatch++].c_str());
	data->Attributes = Platform::FILE_ATTRIBUTE_NORMAL;
	return &handle;
}

int FindNext(void * search, Platform::FindData * data)
{
	(void)search;
	if (nextMatch >= matches.size()) {
		return 0;
	}
	*data = Platform::FindData{};
	std::strcpy(data->FileName, matches[nextMatch++].c_str());
	// A hidden file (0x02) is passed over.
	data->Attributes = matches[nextMatch - 1] == "RULEMDH.INI" ? 0x02u : Platform::FILE_ATTRIBUTE_NORMAL;
	return 1;
}

int FindClose(void * search)
{
	(void)search;
	return 1;
}

// --- the dialog box: the procedure run as Windows would, then a pick ---

int dialogs = 0;
unsigned dialogId = 0;
std::intptr_t dialogPick = 1;
std::vector<std::string> listed;
int selected = -1;
int ended = -100;
int destroyed = 0;

std::intptr_t SendMessage(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	(void)window;
	(void)wParam;
	if (message == 0x180) { // LB_ADDSTRING
		listed.emplace_back(reinterpret_cast<char const *>(lParam));
	} else if (message == 0x186) { // LB_SETCURSEL
		selected = static_cast<int>(wParam);
	} else if (message == 0x188) { // LB_GETCURSEL
		return dialogPick;
	}
	return 0;
}

int dialogWindow = 0;
int listWindow = 0;

void * DialogItem(void * dialog, int id)
{
	return dialog == &dialogWindow && id == 0x4A3 ? &listWindow : nullptr;
}

int EndDialog(void * dialog, std::intptr_t result)
{
	(void)dialog;
	ended = static_cast<int>(result);
	return 1;
}

int Destroy(void * window)
{
	destroyed += window == &dialogWindow;
	return 1;
}

std::intptr_t DialogBox(void * instance, unsigned id, void * parent, Platform::DialogProc proc, std::intptr_t param)
{
	(void)instance;
	(void)parent;
	++dialogs;
	dialogId = id;
	proc(&dialogWindow, 0x110, 0, param);
	proc(&dialogWindow, 0x111, 0x4A4, 0); // OK
	return ended;
}

// --- the rules files ---

char const Rules[] =
	"[General]\nName=Standard\n"
	"[MultiplayerDialogSettings]\nMoney=5000\nUnitCount=7\nTechLevel=4\nGameSpeed=2\nAIDifficulty=0\n"
	"AIPlayers=3\nCrates=no\nBuildOffAlly=no\nMCVRedeploys=no\nSuperWeaponsAllowed=no\nFogOfWar=yes\n";
char const Other[] =
	"[General]\nName=Other\n"
	"[MultiplayerDialogSettings]\nMoney=7000\nUnitCount=3\nTechLevel=8\nGameSpeed=5\nAIDifficulty=2\n"
	"AIPlayers=4\nCrates=yes\nShortGame=yes\nAlliesAllowed=yes\nMultiEngineer=yes\nBases=no\n";

void TestRulesFiles()
{
	RulesClass * const savedRules = RulesClass::Instance;
	CCINIClass * const savedINI = CCINIClass::INI_Rules;
	RulesClass::Instance = new RulesClass;
	Platform::FindFirstHandler = FindFirst;
	Platform::FindNextHandler = FindNext;
	Platform::FindCloseHandler = FindClose;
	Platform::DialogBoxHandler = DialogBox;
	Platform::SendMessageHandler = SendMessage;
	Platform::DialogItemHandler = DialogItem;
	Platform::EndModalDialogHandler = EndDialog;
	Platform::DestroyWindowHandler = Destroy;

	// No files at all: RULESMD.INI is read (missing), ARTMD.INI fails.
	matches.clear();
	std::remove("ARTMD.INI");
	Check("rules: no ARTMD.INI, false", !Game::Read_Rules_Files() && CCINIClass::INI_Rules == savedINI
		&& dialogs == 0);

	// One file: no dialog, it is the rules INI.
	WriteText("ARTMD.INI", "[Movies]\n");
	WriteText("RULESMD.INI", Rules);
	matches = {"RULESMD.INI"};
	Check("rules: one file, true", Game::Read_Rules_Files());
	CCINIClass * const one = CCINIClass::INI_Rules;
	GameOptionsType const & config = SessionClass::Instance.Config;
	Check("rules: one file, no dialog, chosen", dialogs == 0 && one != nullptr && one != savedINI);
	Check("rules: the options' numbers", config.Money == 5000 && config.UnitCount == 7 && Unsorted::TechLevel == 4
		&& config.GameSpeed == 2 && config.AIDifficulty == 0 && config.AIPlayers == 3);
	Check("rules: the options' switches", !config.Crates && !config.BuildOffAlly && !config.MCVRedeploy
		&& !config.SWAllowed && config.FogOfWar && config.Bases && !Unsorted::Crates && !Unsorted::BuildOffAlly
		&& !Unsorted::MCVRedeploy && !Unsorted::SWAllowed);

	// Three found (RULEMDB.INI, RULESMD.INI, a hidden one): RULESMD.INI
	// first; the player takes the second (the dialog answers 1).
	WriteText("RULEMDB.INI", Other);
	WriteText("RULEMDH.INI", Other);
	matches = {"RULEMDB.INI", "RULESMD.INI", "RULEMDH.INI"};
	listed.clear();
	dialogPick = 1;
	Check("rules: two files, true", Game::Read_Rules_Files());
	Check("rules: dialog 0x93 once", dialogs == 1 && dialogId == 0x93);
	Check("rules: the names listed, RULESMD.INI first, the hidden one left out",
		listed == std::vector<std::string>{"Standard", "Other"} && selected == 0);
	Check("rules: ended with the selection and destroyed", ended == 1 && destroyed == 1);
	Check("rules: the second is the rules INI", CCINIClass::INI_Rules != nullptr && config.Money == 7000
		&& config.UnitCount == 3 && Unsorted::TechLevel == 8 && config.GameSpeed == 5 && config.AIDifficulty == 2
		&& config.AIPlayers == 4 && config.Crates && Unsorted::Crates && config.ShortGame && config.AlliesAllowed
		&& config.MultiEngineer && !config.Bases);
	char name[32] = {};
	CCINIClass::INI_Rules->ReadString("General", "Name", "", name, sizeof name);
	Check("rules: the chosen file kept", std::strcmp(name, "Other") == 0);

	// LANGRULE.INI without a digest: false.
	WriteText("LANGRULE.INI", "[General]\nName=Lang\n");
	matches = {"RULESMD.INI"};
	Check("rules: LANGRULE.INI without a digest, false", !Game::Read_Rules_Files());
	std::remove("LANGRULE.INI");

	// The dialog's other messages: Cancel ends it too; another command
	// does nothing.
	ended = -100;
	destroyed = 0;
	dialogPick = 0;
	Check("chooser: other command, nothing", Game::RulesChooserProc(&dialogWindow, 0x111, 0x10004A4, 0) == 0
		&& ended == -100 && destroyed == 0);
	Check("chooser: cancel", Game::RulesChooserProc(&dialogWindow, 0x111, 2, 0) == 0 && ended == 0
		&& destroyed == 1);

	Platform::FindFirstHandler = nullptr;
	Platform::FindNextHandler = nullptr;
	Platform::FindCloseHandler = nullptr;
	Platform::DialogBoxHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	Platform::DialogItemHandler = nullptr;
	Platform::EndModalDialogHandler = nullptr;
	Platform::DestroyWindowHandler = nullptr;
	std::remove("RULESMD.INI");
	std::remove("RULEMDB.INI");
	std::remove("RULEMDH.INI");
	std::remove("ARTMD.INI");
	CCINIClass::INI_Rules = savedINI;
	RulesClass::Instance = savedRules;
}

// --- the archives ---

bool Named(MixFileClass const * mix, char const * name)
{
	return mix != nullptr && std::strcmp(mix->FileName, name) == 0;
}

void Release(MixFileClass *& mix)
{
	delete mix;
	mix = nullptr;
}

void ReleaseAll()
{
	for (MixFileClass ** mix : {&MixFileClass::CONQMD, &MixFileClass::GENERMD, &MixFileClass::GENERIC,
			 &MixFileClass::ISOGENMD, &MixFileClass::ISOGEN, &MixFileClass::CONQUER, &MixFileClass::CAMEOMD,
			 &MixFileClass::CAMEO, &MixFileClass::MAPSMD02D, &MixFileClass::MAPS02D, &MixFileClass::MULTIMD,
			 &Audio::ThemeMix, &MixFileClass::MOVIES02D}) {
		Release(*mix);
	}
	for (DynamicVectorClass<MixFileClass *> * list : {&MixFileClass::Maps, &MixFileClass::Movies}) {
		for (int i = 0; i < list->Count; ++i) {
			delete list->Items[i];
		}
		list->Count = 0;
	}
}

void TestMixfiles()
{
	// Without CONQMD.MIX: false at once, nothing else opened.
	Check("mixes: no CONQMD.MIX, false", !Game::Init_Secondary_Mixfiles() && MixFileClass::CONQMD == nullptr
		&& MixFileClass::GENERMD == nullptr);

	// With CDs: the archives of the disc in the drive plus one (the
	// drive shim's answer, -1 here: 00).
	for (char const * name : {"CONQMD.MIX", "CONQUER.MIX", "CAMEOMD.MIX", "CAMEO.MIX", "MULTIMD.MIX", "THEME.MIX"}) {
		WriteArchive(name);
	}
	int const disc = CDDriveManagerClass::GetCurrentCDNumber(0x3C) + 1;
	char mapsMD[32];
	char movies[32];
	std::snprintf(mapsMD, sizeof mapsMD, "MAPSMD%02d.MIX", disc);
	std::snprintf(movies, sizeof movies, "MOVIES%02d.MIX", disc);
	Seam::Media_NoCD = false;
	Check("mixes: no maps archive, false", !Game::Init_Secondary_Mixfiles());
	Check("mixes: the first archives open", Named(MixFileClass::CONQMD, "CONQMD.MIX")
		&& Named(MixFileClass::GENERMD, "GENERMD.MIX") && Named(MixFileClass::GENERIC, "GENERIC.MIX")
		&& Named(MixFileClass::ISOGENMD, "ISOGENMD.MIX") && Named(MixFileClass::ISOGEN, "ISOGEN.MIX")
		&& Named(MixFileClass::CONQUER, "CONQUER.MIX") && Named(MixFileClass::CAMEOMD, "CAMEOMD.MIX")
		&& Named(MixFileClass::CAMEO, "CAMEO.MIX") && MixFileClass::MULTIMD == nullptr);
	ReleaseAll();

	WriteArchive(mapsMD);
	WriteArchive(movies);
	ThemeClass::ScoresPresent = false;
	Check("mixes: with CDs, true", Game::Init_Secondary_Mixfiles());
	Check("mixes: the disc's maps and movies", Named(MixFileClass::MAPSMD02D, mapsMD)
		&& MixFileClass::MAPS02D == nullptr && Named(MixFileClass::MOVIES02D, movies));
	Check("mixes: multiplayer and the theme (THEME.MIX)", Named(MixFileClass::MULTIMD, "MULTIMD.MIX")
		&& Named(Audio::ThemeMix, "THEME.MIX") && ThemeClass::ScoresPresent);
	ReleaseAll();

	// Without CDs: the searches. MAPSMD*.MIX finds two; the movie files
	// MOVIES01.MIX and MOVMD01.MIX exist, the later one (MOVMD*.MIX) wins.
	Seam::Media_NoCD = true;
	Platform::FindFirstHandler = FindFirst;
	Platform::FindNextHandler = FindNext;
	Platform::FindCloseHandler = FindClose;
	WriteArchive("MAPSMD03.MIX");
	WriteArchive("MAPSMD04.MIX");
	WriteArchive("MOVIES01.MIX");
	WriteArchive("MOVMD01.MIX");
	WriteArchive("THEMEMD.MIX");
	matches = {"MAPSMD03.MIX", "MAPSMD04.MIX"};
	patterns.clear();
	// The same list answers both searches: the movies take these too.
	Check("mixes: without CDs, true", Game::Init_Secondary_Mixfiles());
	Check("mixes: the searches", patterns == std::vector<std::string>{"MAPSMD*.MIX", "MOVMD*.MIX"});
	Check("mixes: the first map archive and the rest in Maps", Named(MixFileClass::MAPSMD02D, "MAPSMD03.MIX")
		&& MixFileClass::Maps.Count == 1 && Named(MixFileClass::Maps.Items[0], "MAPSMD04.MIX"));
	Check("mixes: THEMEMD.MIX first", Named(Audio::ThemeMix, "THEMEMD.MIX"));
	Check("mixes: the movies the same way", Named(MixFileClass::MOVIES02D, "MAPSMD03.MIX")
		&& MixFileClass::Movies.Count == 1);
	ReleaseAll();

	// Only MOVIES01.MIX: that pattern; no movies found: the pattern
	// MOVIES*.MIX itself is opened (quirk) and no further ones.
	std::remove("MOVMD01.MIX");
	mapsOnly = true;
	matches = {"MAPSMD03.MIX"};
	patterns.clear();
	Check("mixes: no movies found, true", Game::Init_Secondary_Mixfiles());
	Check("mixes: the movie pattern", patterns == std::vector<std::string>{"MAPSMD*.MIX", "MOVIES*.MIX"});
	Check("mixes: the pattern itself opened", Named(MixFileClass::MOVIES02D, "MOVIES*.MIX")
		&& MixFileClass::Movies.Count == 0 && MixFileClass::Maps.Count == 0);
	ReleaseAll();

	// No MAPSMD*.MIX: MAPS*.MIX is asked for; nothing: false.
	matches.clear();
	patterns.clear();
	Check("mixes: no maps found, false", !Game::Init_Secondary_Mixfiles() && MixFileClass::MAPSMD02D == nullptr
		&& MixFileClass::MAPS02D == nullptr);
	Check("mixes: both map searches", patterns == std::vector<std::string>{"MAPSMD*.MIX", "MAPS*.MIX"});
	ReleaseAll();
	mapsOnly = false;
	Platform::FindFirstHandler = nullptr;
	Platform::FindNextHandler = nullptr;
	Platform::FindCloseHandler = nullptr;
	Seam::Media_NoCD = false;
	for (char const * name : {"CONQMD.MIX", "CONQUER.MIX", "CAMEOMD.MIX", "CAMEO.MIX", "MULTIMD.MIX", "THEME.MIX",
			 "THEMEMD.MIX", "MAPSMD03.MIX", "MAPSMD04.MIX", "MOVIES01.MIX", "MOVMD01.MIX"}) {
		std::remove(name);
	}
	std::remove(mapsMD);
	std::remove(movies);
}

// --- the legal screen ---

unsigned long long clockNow = 0;
unsigned long long Clock() { return clockNow; }

int Client(void * window, LTRBStruct * rect)
{
	(void)window;
	*rect = LTRBStruct{0, 0, 640, 480};
	return 1;
}

void TestLegalScreen()
{
	unsigned long long (*const savedClock)() = Game::AudioGetTimeCallback;
	Game::AudioGetTimeCallback = Clock;
	Platform::ClientRectHandler = Client;
	// The finished picture is handed to the screen from Hidden (its
	// rectangle asked first); the client corner is not given, so no more.
	DSurface hidden;
	Surface * const savedHidden = DSurface::Hidden;
	DSurface::Hidden = &hidden;
	clockNow = 1234;
	Game::LegalScreenEnds = 0;
	if constexpr (Fixes::Enabled) {
		// No font here: the executable reads the null font's line height.
		Game::Show_Legal_Screen();
		Check("legal: without a palette, the end 5,000 ahead (fix)", Game::LegalScreenEnds == 6234);
	}
	DSurface::Hidden = savedHidden;
	Platform::ClientRectHandler = nullptr;
	Game::AudioGetTimeCallback = savedClock;
}

// --- the machine's rating ---

unsigned AllFlags(unsigned mask) { return mask; }
void Pentium4(unsigned leaf, Platform::CpuidRegisters * out)
{
	*out = Platform::CpuidRegisters{0, 0, 0, 0};
	if (leaf == 0) {
		out->eax = 1;
	} else if (leaf == 1) {
		out->eax = 0xF10; // family 15, model 1
	}
}
unsigned long long NoStamp() { return 0; }
bool NoCounter(long long * frequency)
{
	*frequency = 0;
	return false;
}
unsigned Memory() { return 300u << 20; }

struct FakeDirectDraw : Platform::IDirectDraw
{
	int CreateSurface(Platform::DDSurfaceDesc * desc, Platform::IDirectDrawSurface ** surface, void * outer) override
	{
		(void)desc;
		(void)surface;
		(void)outer;
		return Platform::DDERR_UNSUPPORTED;
	}
	int GetCaps(Platform::DDCaps * driverCaps, Platform::DDCaps * helCaps) override
	{
		(void)helCaps;
		Size = driverCaps->Size;
		driverCaps->VidMemTotal = 0x400000;
		driverCaps->VidMemFree = 0x1000000; // the larger counts
		return 0;
	}
	unsigned Size = 0;
};

struct Copy
{
	RectangleStruct To;
	Surface * Source;
	RectangleStruct From;
};

struct CountedSurface : DSurface
{
	CountedSurface(int width, int height, bool video)
	{
		Width = width;
		Height = height;
		IsInVideoRam = video;
	}
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool unknown1,
		bool unknown2) override
	{
		(void)unknown1;
		(void)unknown2;
		Copies.push_back(Copy{*toRect, source, *fromRect});
		return true;
	}
	std::vector<Copy> Copies;
};

unsigned tick = 0;
unsigned Tick()
{
	tick += 100;
	return tick;
}

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

void TestRating()
{
	Platform::ProcessorShim const savedProcessor = Platform::Processor;
	Platform::Processor = Platform::ProcessorShim{AllFlags, Pentium4, NoStamp};
	Platform::QueryPerformanceFrequencyHandler = NoCounter;
	Platform::TotalPhysicalMemoryHandler = Memory;

	// Kept: the stored rating is the answer.
	Game::MachineRating = 4;
	Check("rating: kept", Game::Machine_Rating() == 4);

	// The processor (a Pentium 4, kind 6) 0 / 100 + 3, the memory (300 MB)
	// 10, no DirectDraw 5, no measurement 5: 3.
	Game::MachineRating = -1;
	Check("rating: the processor's", Game::Machine_Rating() == 3 && Game::MachineRating == 3);
	Check("rating: the texts", std::strcmp(Game::CPUText, "CPU: 0 Mhz Pentium 4") == 0
		&& std::strcmp(Game::RAMText, "RAM reported: 300 Mb") == 0
		&& std::strcmp(Game::VRAMText, "VRAM reported: 4 Mb") == 0
		&& std::strcmp(Game::BlitText, "0 blits per second\n") == 0
		&& std::strcmp(Game::ProfileText, "Profile: 3\n") == 0);

	// DirectDraw with 16 MB (9) and the measurement: the clock moves 100
	// ms a reading, so after the start (100) the readings 200 .. 1,100
	// allow ten more pairs (1,100 is past 1,000): 11 counted, a quarter 2.
	// The rating is 2.
	FakeDirectDraw directDraw;
	Platform::DirectDraw = &directDraw;
	CountedSurface sidebar(800, 600, true);
	CountedSurface alternate(500, 300, false);
	Surface * const savedSidebar = DSurface::Sidebar;
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Sidebar = &sidebar;
	DSurface::Alternate = &alternate;
	TimeGetTimeHandler = Tick;
	tick = 0;
	Game::MachineRating = -1;
	Check("rating: the blits'", Game::Machine_Rating() == 2);
	Check("rating: GetCaps asked with 0x13C", directDraw.Size == 0x13C);
	Check("rating: the video memory", std::strcmp(Game::VRAMText, "VRAM reported: 16 Mb") == 0);
	// 4 warm-up pairs, the timed one, then 10 more: 15 pairs.
	Check("rating: the copies", sidebar.Copies.size() == 15 && alternate.Copies.size() == 15);
	Check("rating: 22 blits a second", std::strcmp(Game::BlitText, "22 blits per second\n") == 0);
	RectangleStruct const cut(0, 0, 480, 300);
	Check("rating: the sidebar's copy over the cut rectangle", Same(sidebar.Copies[0].To, cut)
		&& Same(sidebar.Copies[0].From, cut) && sidebar.Copies[0].Source == &alternate);
	// The copy back reads four bytes early: the processor's rating 3, then
	// X 0, Y 0 and the width 480.
	Check("rating: the copy back's early rectangle", Same(alternate.Copies[0].To, cut)
		&& Same(alternate.Copies[0].From, RectangleStruct(3, 0, 0, 480)) && alternate.Copies[0].Source == &sidebar);

	// The alternate surface in video memory: no measurement (5), so 3.
	alternate.IsInVideoRam = true;
	Game::MachineRating = -1;
	Check("rating: no measurement", Game::Machine_Rating() == 3);

	TimeGetTimeHandler = nullptr;
	DSurface::Sidebar = savedSidebar;
	DSurface::Alternate = savedAlternate;
	Platform::DirectDraw = nullptr;
	Platform::Processor = savedProcessor;
	Platform::QueryPerformanceFrequencyHandler = nullptr;
	Platform::TotalPhysicalMemoryHandler = nullptr;
	Game::MachineRating = -1;
}

// --- Windows Help ---

void * helpWindow = nullptr;
char const * helpFile = nullptr;
unsigned helpCommand = 0;
std::uintptr_t helpData = 0;
std::uint32_t helpIds[4] = {};

int WinHelp(void * window, char const * file, unsigned command, std::uintptr_t data)
{
	helpWindow = window;
	helpFile = file;
	helpCommand = command;
	helpData = data;
	if (command == 10) {
		std::memcpy(helpIds, reinterpret_cast<void const *>(data), sizeof helpIds);
	}
	return 1;
}

unsigned HelpId(void * window)
{
	(void)window;
	return 0x5150;
}

std::intptr_t WindowLong(void * window, int index)
{
	(void)window;
	return index == -12 ? 0x4A3 : 0;
}

void TestHelp()
{
	Platform::WinHelpHandler = WinHelp;
	Platform::ContextHelpIdHandler = HelpId;
	Platform::WindowLongHandler = WindowLong;
	int control = 0;
	// HELPINFO: size, context type, control id, then the item's handle
	// (32 bits) at +0x0C.
	unsigned char info[0x1C] = {};
	std::uint32_t const handle = 0x1234;
	std::memcpy(info + 0x0C, &handle, sizeof handle);
	UI::Help_Popup(info);
	Check("help: WM_HELP for the item, HELP_WM_HELP with its id", helpWindow == reinterpret_cast<void *>(0x1234)
		&& std::strcmp(helpFile, "SUN.HLP") == 0 && helpCommand == 8 && helpData == 0x5150);
	UI::Help_Context_Menu(&control);
	Check("help: WM_CONTEXTMENU, the id pair and two zeros", helpWindow == &control && helpCommand == 10
		&& helpIds[0] == 0x4A3 && helpIds[1] == 0x5150 && helpIds[2] == 0 && helpIds[3] == 0);
	Platform::WinHelpHandler = nullptr;
	Platform::ContextHelpIdHandler = nullptr;
	Platform::WindowLongHandler = nullptr;
}

} // namespace

int main()
{
	// The archives' CD check (CD::ForceAvailable) asks for no disc, as
	// Bootstrap has it for the game's own archives.
	Game::RequiredCD = -2;
	mkdir("w23a_init.d", 0755);
	if (chdir("w23a_init.d") != 0) {
		std::printf("FAIL own directory\n");
		return 1;
	}
	TestRulesFiles();
	TestMixfiles();
	TestLegalScreen();
	TestRating();
	TestHelp();
	if (chdir("..") != 0) {
		++failures;
	}
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
