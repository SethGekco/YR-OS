// The online main loop's pieces of wave 23b (upper range, fork W1;
// wol/wolmain.h) the forks left unpinned: the online settings read and
// applied, the log-out and its wait, the shut-down (the sinks unadvised,
// the events closed, the sink module ended), the wolinfoMD.ini questions,
// the match buddy offer and the auto log-in question's procedure.
// Expected values by hand from src/wol/wolmain.cpp and the pseudocode of
// each address (re/decomp/functions). The dialogs run on the stage of
// tests/w23d_stage.h (GetDlgItem 0x10000 + id); the files are written in
// w23u_wolmain_test.d.
#include "w19l_callbackprobe.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w23d_stage.h"
#include "w24u_b_standins.h" // the dialog scale's measure (FIX ScaleControlZeroBase), an input manager

#include "audio/audiocontroller.h"
#include "audio/audiostream.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "ipx/modemlobby.h"
#include "platform/com.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/dictionary.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "runtime/wstring.h"
#include "scenario/previewclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "theme/themeclass.h"
#include "ui/dialogshims.h"
#include "ui/inputmanagerclass.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"
#include "ui/simpledialogcontrol.h"
#include "ui/ui.h"
#include "wol/channellist.h"
#include "wol/chatfilter.h"
#include "wol/dictionaries.h"
#include "wol/eventsinks.h"
#include "wol/flowinit.h"
#include "wol/flowlogin.h"
#include "wol/wolmain.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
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

void Write_File(char const * text)
{
	if (std::FILE * const file = std::fopen("wolinfoMD.ini", "wb")) {
		std::fputs(text, file);
		std::fclose(file);
	}
}

std::string Read_File()
{
	std::string text;
	if (std::FILE * const file = std::fopen("wolinfoMD.ini", "rb")) {
		char buffer[1024];
		std::size_t const read = std::fread(buffer, 1, sizeof(buffer), file);
		text.assign(buffer, read);
		std::fclose(file);
	}
	return text;
}

bool Has(std::string const & text, char const * part)
{
	return text.find(part) != std::string::npos;
}

// VERIFIES 0x779830
// VERIFIES 0x779940
void TestAskFile()
{
	unlink("wolinfoMD.ini");
	Check("match buddies: no file: false, not made", !WOL::Ask_Add_Match_Buddies() && access("wolinfoMD.ini", F_OK) != 0);
	Write_File("[Ask]\nAddMatchBuddies=no\n");
	Check("match buddies: no", !WOL::Ask_Add_Match_Buddies());
	Write_File("[Ask]\nAddMatchBuddies=yes\n");
	Check("match buddies: yes", WOL::Ask_Add_Match_Buddies());
	Write_File("[Ask]\nAutoLogin=no\n");
	Check("match buddies: true by default", WOL::Ask_Add_Match_Buddies());

	unlink("wolinfoMD.ini");
	WOL::Set_Ask_Auto_Login(false);
	// Quirk kept: the file just made is still open for reading when saved.
	Check("ask auto login: the file made, nothing in it", access("wolinfoMD.ini", F_OK) == 0 && Read_File().empty());
	WOL::Set_Ask_Auto_Login(false);
	Check("ask auto login: no written", Has(Read_File(), "[Ask]") && Has(Read_File(), "AutoLogin=no")
		&& !WOL::Ask_Auto_Login());
	WOL::Set_Ask_Auto_Login(true);
	Check("ask auto login: yes written", Has(Read_File(), "AutoLogin=yes") && !Has(Read_File(), "AutoLogin=no")
		&& WOL::Ask_Auto_Login());
	Write_File("[DefaultPersona]\nAutoLogin=bob\n[Ask]\nAddMatchBuddies=no\n");
	WOL::Set_Ask_Auto_Login(false);
	std::string const text = Read_File();
	Check("ask auto login: the rest kept", Has(text, "AutoLogin=bob") && Has(text, "AddMatchBuddies=no")
		&& !WOL::Ask_Auto_Login() && std::strcmp(WOL::Auto_Login_Persona().PeekBuffer(), "bob") == 0
		&& !WOL::Ask_Add_Match_Buddies());
	unlink("wolinfoMD.ini");
}

// VERIFIES 0x77DED0
void TestReadOptions()
{
	CCINIClass & ini = CCINIClass::INI_RA2MD;
	ini.Clear(nullptr, nullptr);
	WOL::AllowPage = 7;
	WOL::AllowFind = 7;
	WOL::LangFilter = 7;
	WOL::LobbyMusic = 7;
	WOL::ShowAll = 7;
	WOL::DisplayAsian = 7;
	WOL::DisplayLatin = 7;
	WOL::DisplayBuddies = true;
	WOL::DisplayClan = true;
	Game::ObserverMode = 7;
	WOL::Read_Options();
	Check("read options: the defaults", WOL::AllowPage == 1 && WOL::AllowFind == 1 && WOL::LangFilter == 1
		&& WOL::LobbyMusic == 1 && WOL::ShowAll == 1 && WOL::DisplayAsian == 1 && WOL::DisplayLatin == 1
		&& !WOL::DisplayBuddies && !WOL::DisplayClan && Game::ObserverMode == 0);

	ini.WriteInteger("WOnline", "AllowPage", 0, 0);
	ini.WriteInteger("WOnline", "AllowFind", 2, 0);
	ini.WriteInteger("WOnline", "LangFilter", 0, 0);
	ini.WriteInteger("WOnline", "LobMusic", 0, 0);
	ini.WriteInteger("WOnline", "ShowAll", 3, 0);
	ini.WriteInteger("WOnline", "DisplayAsian", 0, 0);
	ini.WriteInteger("WOnline", "DisplayLatin", 5, 0);
	ini.WriteString("WOnline", "DisplayBuddies", "yes");
	ini.WriteInteger("MultiPlayer", "ObserverMode", 1, 0);
	WOL::Read_Options();
	Check("read options: the values", WOL::AllowPage == 0 && WOL::AllowFind == 2 && WOL::LangFilter == 0
		&& WOL::LobbyMusic == 0 && WOL::ShowAll == 3 && WOL::DisplayAsian == 0 && WOL::DisplayLatin == 5
		&& WOL::DisplayBuddies && !WOL::DisplayClan && Game::ObserverMode == 1);

	// The music's key is LobMusic: LobbyMusic is not read.
	ini.Clear(nullptr, nullptr);
	ini.WriteInteger("WOnline", "LobbyMusic", 0, 0);
	ini.WriteString("WOnline", "DisplayClan", "yes");
	WOL::Read_Options();
	Check("read options: LobMusic only", WOL::LobbyMusic == 1 && WOL::DisplayClan && !WOL::DisplayBuddies);
	ini.Clear(nullptr, nullptr);
	Game::ObserverMode = 0;
}

// The chat object recording what Apply_Options and Log_Out ask of it.
struct OptionsChat : W21w::Chat
{
	std::vector<int> LangFilters;
	std::vector<std::pair<int, int>> FindPages;
	int Logouts = 0;
	long LogoutAnswer = 0;
	long OPENYR_SYSTEM_CALL SetLangFilter(int filter) override
	{
		LangFilters.push_back(filter);
		return 0;
	}
	long OPENYR_SYSTEM_CALL SetFindPage(int find, int page) override
	{
		FindPages.emplace_back(find, page);
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestLogout() override
	{
		++Logouts;
		return LogoutAnswer;
	}
};

// The music's switches set to "music may play" (no stream: Stop only
// sets the themes; a stream without a channel halts nothing).
struct Music
{
	bool Scores = ThemeClass::ScoresPresent;
	bool Off = ThemeClass::MusicOff;
	AudioDeviceTag * Device = Audio::Device;
	ThemeClass Saved = ThemeClass::Instance;
	static inline int Storage = 0;
	ThemeControl Intro{};
	ThemeControl Other{};
	ThemeControl * Items[2] = {&Intro, &Other};

	Music()
	{
		ThemeClass::ScoresPresent = true;
		ThemeClass::MusicOff = false;
		Audio::Device = reinterpret_cast<AudioDeviceTag *>(&Storage);
		std::strcpy(Intro.ID, "INTRO");
		std::strcpy(Other.ID, "GRINDER");
		ThemeClass::Instance.Themes_Items = Items;
		ThemeClass::Instance.Themes_Count = 2;
		ThemeClass::Instance.Stream = nullptr;
		ThemeClass::Instance.IsFading = false;
	}
	~Music()
	{
		ThemeClass::ScoresPresent = Scores;
		ThemeClass::MusicOff = Off;
		Audio::Device = Device;
		ThemeClass::Instance = Saved;
	}
	Music(Music const &) = delete;
	Music & operator=(Music const &) = delete;

	static void Set(int current, int last, int queued)
	{
		ThemeClass::Instance.CurrentTheme = current;
		ThemeClass::Instance.LastTheme = last;
		ThemeClass::Instance.QueuedTheme = queued;
	}
	static bool Is(int current, int last, int queued)
	{
		return ThemeClass::Instance.CurrentTheme == current && ThemeClass::Instance.LastTheme == last
			&& ThemeClass::Instance.QueuedTheme == queued;
	}
};

// VERIFIES 0x77E110
void TestApplyOptions()
{
	Music music;
	AudioStream stream;
	{
		OptionsChat chat;
		WOL::LangFilter = 3;
		WOL::AllowFind = 0;
		WOL::AllowPage = 1;
		WOL::LobbyMusic = 0;
		Music::Set(5, 1, 4);
		WOL::Apply_Options();
		Check("apply options: the chat told", chat.LangFilters == std::vector<int>{3}
			&& chat.FindPages == std::vector<std::pair<int, int>>{{0, 1}});
		Check("apply options: no lobby music: -3 queued", Music::Is(5, 1, -3));
	}
	WOL::LobbyMusic = 1;
	Music::Set(5, 1, 4);
	WOL::Apply_Options();
	Check("apply options: no chat; nothing playing: stopped, -2 queued", Music::Is(-1, -1, -2));

	ThemeClass::Instance.Stream = &stream;
	stream.Flags = 1; // playing
	Music::Set(5, 1, 4);
	WOL::Apply_Options();
	Check("apply options: another theme playing: kept", Music::Is(5, 1, 4));
	Music::Set(5, 0, 4);
	WOL::Apply_Options();
	Check("apply options: the intro playing: stopped, -2 queued", Music::Is(-1, -1, -2));
	Music::Set(5, -1, 0);
	WOL::Apply_Options();
	Check("apply options: none last, the intro queued: stopped", Music::Is(-1, -1, -2));
	Music::Set(5, -1, 1);
	WOL::Apply_Options();
	Check("apply options: none last, another queued: kept", Music::Is(5, -1, 1));
	stream.Flags = 0;
	Music::Set(5, 1, 4);
	WOL::Apply_Options();
	Check("apply options: a silent stream: stopped", Music::Is(-1, -1, -2));
	ThemeClass::Instance.Stream = nullptr;
}

// A class object of the module's map: a COM object, its slots __stdcall
// as the sink module's calls expect (OPENYR_SYSTEM_CALL).
struct Counted
{
	virtual long OPENYR_SYSTEM_CALL QueryInterface(void const *, void **) { return 0; }
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef() { return 1; }
	virtual unsigned long OPENYR_SYSTEM_CALL Release()
	{
		++Releases;
		return 0;
	}
	virtual ~Counted() = default;
	int Releases = 0;
};

struct MapEntry
{
	ClassID const * Class;
	Counted * Object;
	void (*Terminate)(int);
};

std::vector<int> Terminations;
void Terminate_A(int value) { Terminations.push_back(100 + value); }
void Terminate_B(int value) { Terminations.push_back(200 + value); }

// VERIFIES 0x7AC500
void TestTermSinkModule()
{
	Check("term module: null: E_INVALIDARG", WOL::Term_Sink_Module(nullptr) == static_cast<long>(0x80070057u));
	WOL::SinkModule module;
	Check("term module: no map: 0", WOL::Term_Sink_Module(&module) == 0);
	Counted first;
	Counted second;
	MapEntry map[] = {{&WOL::CLSID_Chat, &first, &Terminate_A}, {&WOL::CLSID_NetUtil, nullptr, &Terminate_B},
		{&WOL::CLSID_Download, &second, &Terminate_A}, {nullptr, &first, &Terminate_B}};
	module.ObjectMap = map;
	Terminations.clear();
	Check("term module: 0", WOL::Term_Sink_Module(&module) == 0);
	Check("term module: the objects released and nulled, up to the null class", first.Releases == 1
		&& second.Releases == 1 && map[0].Object == nullptr && map[1].Object == nullptr && map[2].Object == nullptr
		&& map[3].Object == &first);
	Check("term module: each terminated with 0", Terminations == std::vector<int>{100, 200, 100});
}

// The events and the waits the log-out makes.
char EventMarks[18];
std::deque<unsigned> Waits;
std::vector<unsigned> Timeouts;
std::vector<int> Resets;

unsigned On_Wait(void * const * events, unsigned count, unsigned milliseconds)
{
	Timeouts.push_back(milliseconds);
	if (Waits.empty() || count != 18 || events != WOL::Events) {
		return 0; // the abort ends a runaway case
	}
	unsigned const result = Waits.front();
	Waits.pop_front();
	return result;
}

bool On_Reset(void * event)
{
	int index = -1;
	for (int i = 0; i < 18; ++i) {
		if (event == &EventMarks[i]) {
			index = i;
		}
	}
	Resets.push_back(index);
	return true;
}

std::vector<int> All_Events()
{
	std::vector<int> all;
	for (int i = 0; i < 18; ++i) {
		all.push_back(i);
	}
	return all;
}

std::intptr_t Quiet_Proc(void *, unsigned, std::uintptr_t, std::intptr_t)
{
	return 0;
}

void * Open(int id)
{
	return UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(id)), &Quiet_Proc, 0);
}

// The texts sent to the waiting dialog's text control (0x5B2).
std::vector<std::u16string> WaitTexts;

std::intptr_t Answer_Stage(void * window, unsigned message, std::uintptr_t, std::intptr_t lParam)
{
	if (window == W23dStage::Item(0x5B2) && message == 0x4B2) {
		WaitTexts.emplace_back(reinterpret_cast<char16_t const *>(lParam));
	}
	return 0;
}

struct LogOutCase
{
	int Pumps;
	std::vector<int> Resets;
	std::vector<unsigned> Timeouts;
	std::size_t WaitsLeft;
};

LogOutCase Run_Log_Out(OptionsChat & chat, std::vector<unsigned> waits)
{
	if (UI::FindDialog(0xC4) == nullptr) {
		Open(0xC4); // the waiting dialog up: Show_Wait_Message only tells it
	}
	Waits.assign(waits.begin(), waits.end());
	Timeouts.clear();
	Resets.clear();
	int const pumps = MessagePumpCount;
	int const chatPumps = chat.Pumps;
	WOL::AwaitingConnection = false;
	WOL::Log_Out();
	Check("log out: AwaitingConnection set", WOL::AwaitingConnection);
	Check("log out: each pump the chat's too", MessagePumpCount - pumps == chat.Pumps - chatPumps);
	return LogOutCase{MessagePumpCount - pumps, Resets, Timeouts, Waits.size()};
}

std::vector<int> Plus(std::vector<int> first, std::vector<int> const & more)
{
	first.insert(first.end(), more.begin(), more.end());
	return first;
}

// VERIFIES 0x785EA0
void TestLogOut()
{
	SessionClass & session = SessionClass::Instance;
	int const savedMode = session.GameMode;
	int const savedKind = session.unknown_0C;
	W20wStrings::Scope strings({{"TXT_WOL_LOGGING_OUT", u"logging out"}});
	W23dStage::Install();
	W23dStage::Answer = &Answer_Stage;
	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &EventMarks[i];
	}
	WOL::WaitEventsHandler = &On_Wait;
	WOL::ResetEventHandler = &On_Reset;

	// No chat: only the flag (and in a quick match tournament the teams).
	WOL::Teams.Insert(Wstring("bob"), 4);
	WOL::Teams.Insert(Wstring("amy"), 2);
	session.GameMode = 4;
	session.unknown_0C = 0;
	WOL::AwaitingConnection = false;
	Resets.clear();
	void * const wait = Open(0xC4);
	void * const busy = Open(0x11E); // after: closing it leaves 0xC4
	WOL::Log_Out();
	Check("log out: no chat: the flag only", WOL::AwaitingConnection && WOL::Teams.Count == 2 && Resets.empty()
		&& UI::FindDialog(0x11E) == busy);
	session.GameMode = 0;
	session.unknown_0C = 3;
	WOL::Log_Out();
	Check("log out: not online: the teams kept", WOL::Teams.Count == 2);
	session.GameMode = 4;
	session.unknown_0C = 3;
	WOL::Log_Out();
	bool empty = WOL::Teams.Count == 0;
	for (unsigned i = 0; i < WOL::Teams.TableSize; ++i) {
		empty = empty && WOL::Teams.Table[i] == nullptr;
	}
	Check("log out: a quick match tournament: the teams emptied", empty && WOL::Teams.TableSize == 128);
	session.GameMode = 0;
	session.unknown_0C = 0;

	OptionsChat chat;
	// The request refused: the events reset, one pump, no wait; the dialog
	// 0x11E closed; bit 0x20 answered (another awaited keeps the waiting
	// dialog).
	chat.LogoutAnswer = static_cast<long>(0x80004005u);
	WOL::AwaitedAnswers = 0x22;
	W23dStage::Destroyed.clear();
	WaitTexts.clear();
	LogOutCase run = Run_Log_Out(chat, {});
	Check("log out: refused: reset, pumped, no wait", run.Pumps == 1 && run.Resets == All_Events()
		&& run.Timeouts.empty() && chat.Logouts == 1 && WaitTexts.empty());
	Check("log out: refused: 0x11E closed, bit 0x20 answered", UI::FindDialog(0x11E) == nullptr
		&& W23dStage::Destroyed == std::vector<void *>{busy} && WOL::AwaitedAnswers == 2 && UI::FindDialog(0xC4) == wait);

	// Asked: the waiting text, the events waited on until the disconnection
	// (9), each time-out pumped; the waiting dialog closed with nothing left.
	chat.LogoutAnswer = 0;
	WOL::AwaitedAnswers = 0;
	run = Run_Log_Out(chat, {0x102, 0x102, 3, 0x102, 9, 4});
	Check("log out: the waiting text", WaitTexts == std::vector<std::u16string>{u"logging out"});
	Check("log out: to the disconnection", run.Pumps == 4 && run.Resets == Plus(All_Events(), {3, 9})
		&& run.Timeouts == std::vector<unsigned>(5, 100) && run.WaitsLeft == 1);
	Check("log out: answered, the waiting dialog closed", WOL::AwaitedAnswers == 0 && UI::FindDialog(0xC4) == nullptr);

	// The abort ends it too; five other events end it; a failed wait resets
	// nothing and counts as another.
	run = Run_Log_Out(chat, {0, 9});
	Check("log out: the abort", run.Pumps == 1 && run.Resets == Plus(All_Events(), {0}) && run.WaitsLeft == 1);
	run = Run_Log_Out(chat, {1, 2, 0x102, 3, 4, 5, 6});
	Check("log out: five others", run.Pumps == 2 && run.Resets == Plus(All_Events(), {1, 2, 3, 4, 5})
		&& run.WaitsLeft == 1);
	if constexpr (Fixes::Enabled) {
		// The executable resets the word past the events then (FIX
		// WOLLogOutWaitBound).
		run = Run_Log_Out(chat, {0xFFFFFFFFu, 18, 0x80, 9});
		Check("log out: answers past the events counted, not reset", run.Resets == Plus(All_Events(), {9})
			&& run.WaitsLeft == 0);
		run = Run_Log_Out(chat, {0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 9});
		Check("log out: five failed waits", run.Resets == All_Events() && run.WaitsLeft == 1);
	}
	Check("log out: asked each time", chat.Logouts == (Fixes::Enabled ? 6 : 4));

	WOL::WaitEventsHandler = nullptr;
	WOL::ResetEventHandler = nullptr;
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	WOL::AwaitedAnswers = 0;
	WOL::AwaitingConnection = false;
	W23dStage::Remove();
	session.GameMode = savedMode;
	session.unknown_0C = savedKind;
}

// The connection points Shut_Down unadvises.
struct Point : WOL::ConnectionPoint
{
	std::vector<unsigned long> Cookies;
	int Releases = 0;
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const &, void **) override { return static_cast<long>(0x80004002u); }
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return 1; }
	unsigned long OPENYR_SYSTEM_CALL Release() override
	{
		++Releases;
		return 0;
	}
	long OPENYR_SYSTEM_CALL GetConnectionInterface(ClassID *) override { return 0; }
	long OPENYR_SYSTEM_CALL GetConnectionPointContainer(void **) override { return 0; }
	long OPENYR_SYSTEM_CALL Advise(void *, unsigned long *) override { return 0; }
	long OPENYR_SYSTEM_CALL Unadvise(unsigned long cookie) override
	{
		Cookies.push_back(cookie);
		return 0;
	}
	long OPENYR_SYSTEM_CALL EnumConnections(void **) override { return 0; }
};

struct Container : WOL::ConnectionPointContainer
{
	Point Points;
	std::vector<ClassID> Asked;
	long FindAnswer = 0;
	int Releases = 0;
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const &, void **) override { return static_cast<long>(0x80004002u); }
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return 1; }
	unsigned long OPENYR_SYSTEM_CALL Release() override
	{
		++Releases;
		return 0;
	}
	long OPENYR_SYSTEM_CALL EnumConnectionPoints(void **) override { return 0; }
	long OPENYR_SYSTEM_CALL FindConnectionPoint(ClassID const & interfaceId, WOL::ConnectionPoint ** point) override
	{
		Asked.push_back(interfaceId);
		*point = FindAnswer == 0 ? &Points : nullptr;
		return FindAnswer;
	}
};

long Answer_Container(Container & container, bool refuse, void const * interfaceId, void ** out)
{
	if (!refuse && Platform_SameId(*static_cast<ClassID const *>(interfaceId), WOL::IID_IConnectionPointContainer)) {
		*out = static_cast<WOL::ConnectionPointContainer *>(&container);
		return 0;
	}
	return static_cast<long>(0x80004002u);
}

struct ShutChat : W21w::Chat
{
	Container Points;
	bool Refuse = false;
	int Releases = 0;
	long OPENYR_SYSTEM_CALL QueryInterface(void const * interfaceId, void ** out) override
	{
		return Answer_Container(Points, Refuse, interfaceId, out);
	}
	unsigned long OPENYR_SYSTEM_CALL Release() override
	{
		++Releases;
		return 0;
	}
};

struct ShutNetUtil : W21w::NetUtil
{
	Container Points;
	int Releases = 0;
	long OPENYR_SYSTEM_CALL QueryInterface(void const * interfaceId, void ** out) override
	{
		return Answer_Container(Points, false, interfaceId, out);
	}
	unsigned long OPENYR_SYSTEM_CALL Release() override
	{
		++Releases;
		return 0;
	}
};

struct ShutDownload : W21w::Download
{
	Container Points;
	int Releases = 0;
	long OPENYR_SYSTEM_CALL QueryInterface(void const * interfaceId, void ** out) override
	{
		return Answer_Container(Points, false, interfaceId, out);
	}
	unsigned long OPENYR_SYSTEM_CALL Release() override
	{
		++Releases;
		return 0;
	}
};

std::vector<void *> Closed;
void On_Close(void * handle)
{
	Closed.push_back(handle);
}

bool Same(std::vector<ClassID> const & asked, ClassID const & id)
{
	return asked.size() == 1 && Platform_SameId(asked[0], id);
}

// VERIFIES 0x786080
void TestShutDown()
{
	W23dStage::Install();
	Platform::CloseHandleHandler = &On_Close;
	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &EventMarks[i];
	}
	WOL::ChatCookie = 11;
	WOL::NetUtilCookie = 22;
	WOL::DownloadCookie = 33;

	// Not started: the preview and the dialog 0x11E only.
	{
		ShutChat chat;
		WOL::InternetStarted = false;
		ModemLobby::Preview = new PreviewClass;
		void * const busy = Open(0x11E);
		Closed.clear();
		WOL::Shut_Down();
		Check("shut down: not started: the preview deleted, 0x11E closed", ModemLobby::Preview == nullptr
			&& UI::FindDialog(0x11E) == nullptr && W23dStage::Destroyed == std::vector<void *>{busy});
		Check("shut down: not started: nothing else", WOL::Chat == &chat && chat.Releases == 0
			&& chat.Points.Asked.empty() && Closed.empty());
	}

	// Started: each object's sink unadvised with its cookie, the point,
	// the container and the object released; the objects null; the events
	// closed; the placeholders deleted; the sink module ended.
	{
		ShutChat chat;
		ShutNetUtil netUtil;
		ShutDownload download;
		NetShare::OpenSlot = new NodeNameType();
		Counted mapped;
		MapEntry map[] = {{&WOL::CLSID_Chat, &mapped, &Terminate_B}, {nullptr, nullptr, nullptr}};
		void const * const savedMap = WOL::Module.ObjectMap;
		WOL::Module.ObjectMap = map;
		Terminations.clear();
		Closed.clear();
		WOL::InternetStarted = true;
		WOL::Shut_Down();
		WOL::Module.ObjectMap = savedMap;
		Check("shut down: the chat's sink", Same(chat.Points.Asked, WOL::IID_IChatEvent)
			&& chat.Points.Points.Cookies == std::vector<unsigned long>{11} && chat.Points.Points.Releases == 1
			&& chat.Points.Releases == 1 && chat.Releases == 1);
		Check("shut down: the net-util's sink", Same(netUtil.Points.Asked, WOL::IID_INetUtilEvent)
			&& netUtil.Points.Points.Cookies == std::vector<unsigned long>{22} && netUtil.Points.Points.Releases == 1
			&& netUtil.Points.Releases == 1 && netUtil.Releases == 1);
		Check("shut down: the download's sink", Same(download.Points.Asked, WOL::IID_IDownloadEvent)
			&& download.Points.Points.Cookies == std::vector<unsigned long>{33} && download.Points.Points.Releases == 1
			&& download.Points.Releases == 1 && download.Releases == 1);
		std::vector<void *> events;
		for (char & mark : EventMarks) {
			events.push_back(&mark);
		}
		Check("shut down: the objects null, the events closed", WOL::Chat == nullptr && WOL::NetUtil == nullptr
			&& WOL::Download == nullptr && Closed == events);
		Check("shut down: the placeholders deleted, the module ended, not started", NetShare::OpenSlot == nullptr
			&& mapped.Releases == 1 && map[0].Object == nullptr && Terminations == std::vector<int>{200}
			&& !WOL::InternetStarted);
	}

	// A refused container or point: only the object released; a missing
	// object skipped.
	{
		ShutChat chat;
		ShutNetUtil netUtil;
		chat.Refuse = true;
		netUtil.Points.FindAnswer = static_cast<long>(0x80040200u);
		WOL::Download = nullptr;
		WOL::InternetStarted = true;
		Closed.clear();
		WOL::Shut_Down();
		Check("shut down: a refused container", chat.Points.Asked.empty() && chat.Releases == 1
			&& chat.Points.Releases == 0);
		Check("shut down: no point: the container released", netUtil.Points.Points.Cookies.empty()
			&& netUtil.Points.Points.Releases == 0 && netUtil.Points.Releases == 1 && netUtil.Releases == 1);
		Check("shut down: again closed, not started", Closed.size() == 18 && !WOL::InternetStarted
			&& WOL::Chat == nullptr && WOL::NetUtil == nullptr);
	}

	Platform::CloseHandleHandler = nullptr;
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	WOL::ChatCookie = 0;
	WOL::NetUtilCookie = 0;
	WOL::DownloadCookie = 0;
	W23dStage::Remove();
}

// The match buddy dialog's procedure (converted in wave 24w): its
// WM_INITDIALOG (sent by the stand-in dialog maker, as
// CreateDialogIndirectParam does) keeps the control; a pump round presses
// its No (2) with "do not ask again" (0x6F9) checked.
OwnerDraw::DialogControl * MatchControl = nullptr;
bool MatchPressed = false;
void * (*StageCreate)(void *, void const *, void *, Platform::DialogProc, std::intptr_t) = nullptr;

void * Create_And_Init(void * instance, void const * dialogTemplate, void * parent, Platform::DialogProc proc,
	std::intptr_t param)
{
	void * const window = StageCreate(instance, dialogTemplate, parent, proc, param);
	proc(window, 0x110, 0, param);
	return window;
}

// VERIFIES 0x7A2970
void TestOfferMatchBuddy()
{
	SessionClass & session = SessionClass::Instance;
	int const savedMode = session.GameMode;
	session.GameMode = 0;
	session.InLobby = true;
	int idles = 0;
	CallBackProbe::Probe callback([&idles] { ++idles; });
	// No pressed once the dialog's loop has idled: the input manager's
	// pumps before the loop (the game always has one) come first.
	W23dStage::Install([&idles](int) {
		if (MatchPressed || W23dStage::Opened.empty() || W23dStage::Opened.back().Template != 0x122 || idles == 0) {
			return;
		}
		MatchPressed = true;
		MatchControl = reinterpret_cast<OwnerDraw::DialogControl *>(Platform::Get_Window_Long(W23dStage::Top(), 8));
		W23dStage::Press(2);
	});
	StageCreate = Platform::CreateDialogIndirectHandler;
	Platform::CreateDialogIndirectHandler = &Create_And_Init;
	W23dStage::Answer = [](void * window, unsigned message, std::uintptr_t, std::intptr_t) -> std::intptr_t {
		return window == W23dStage::Item(0x6F9) && message == 0xF0 ? 1 : 0; // BM_GETCHECK: checked
	};
	InitialValues::g_b73e40 = Wstring("me");
	InitialValues::g_b76ac4 = Wstring("rival");

	unlink("wolinfoMD.ini");
	WOL::ChatMuted = true;
	WOL::Offer_Match_Buddy();
	Check("match buddy: no file: muting ended, no dialog", !WOL::ChatMuted && W23dStage::Opened.empty());
	Write_File("[Ask]\nAddMatchBuddies=no\n");
	WOL::ChatMuted = true;
	WOL::Offer_Match_Buddy();
	Check("match buddy: not asked", !WOL::ChatMuted && W23dStage::Opened.empty());
	Write_File("[Ask]\nAutoLogin=no\n");
	WOL::PumpHeld = true;
	WOL::ChatMuted = true;
	WOL::Offer_Match_Buddy();
	Check("match buddy: the pump held", !WOL::ChatMuted && W23dStage::Opened.empty());
	WOL::PumpHeld = false;
	InitialValues::g_b76ac4 = Wstring("ME");
	WOL::Offer_Match_Buddy();
	Check("match buddy: the player himself", W23dStage::Opened.empty());
	InitialValues::g_b76ac4 = Wstring("");
	WOL::Offer_Match_Buddy();
	Check("match buddy: no opponent", W23dStage::Opened.empty());

	InitialValues::g_b76ac4 = Wstring("rival");
	WOL::ChatMuted = true;
	MatchPressed = false;
	idles = 0;
	WOL::Offer_Match_Buddy();
	Check("match buddy: the dialog 0x122 run", !WOL::ChatMuted && W23dStage::Opened.size() == 1
		&& W23dStage::Opened[0].Template == 0x122 && W23dStage::Opened[0].Proc == &WOL::Match_Buddy_Proc);
	// Only the dialog's own window counted (the owner-draw code destroys
	// another window as well, null on the stage).
	Check("match buddy: its procedure kept the control, No ended it", MatchPressed && MatchControl != nullptr
		&& std::count(W23dStage::Destroyed.begin(), W23dStage::Destroyed.end(), W23dStage::Top()) == 1);
	Check("match buddy: the loop idled", idles >= 1);
	Check("match buddy: do not ask again written", !WOL::Ask_Add_Match_Buddies());

	WOL::ChatMuted = false;
	MatchControl = nullptr;
	W23dStage::Answer = nullptr;
	Platform::CreateDialogIndirectHandler = StageCreate;
	W23dStage::Remove();
	session.InLobby = false;
	session.GameMode = savedMode;
	InitialValues::g_b73e40 = Wstring("");
	InitialValues::g_b76ac4 = Wstring("");
	unlink("wolinfoMD.ini");
}

int Checked = 0;
std::intptr_t Answer_Check(void * window, unsigned message, std::uintptr_t, std::intptr_t)
{
	return window == W23dStage::Item(0x6F9) && message == 0xF0 ? Checked : 0;
}

std::vector<std::pair<void *, void const *>> Validated;
int On_Validate(void * window, void const * rect)
{
	Validated.emplace_back(window, rect);
	return 1;
}

// VERIFIES 0x79AE00
void TestAutoLoginQuery()
{
	W23dStage::Install();
	W23dStage::Answer = &Answer_Check;
	Platform::ValidateRectHandler = &On_Validate;
	void * const dialog = &W23dStage::Windows[2];
	OwnerDraw::SimpleDialogControl control;

	// WM_INITDIALOG keeps the control (the init data's +4) as DWL_USER.
	unsigned char block[16] = {};
	block[0] = 0x2F;
	block[1] = 0x01;
	OwnerDraw::DialogControl * const pointer = &control;
	std::memcpy(block + 4, &pointer, sizeof(pointer));
	Check("auto login: WM_INITDIALOG 0", WOL::Auto_Login_Query_Proc(dialog, 0x110, 0, reinterpret_cast<std::intptr_t>(block)) == 0);
	Check("auto login: the control kept", W23dStage::Values[2] == reinterpret_cast<std::intptr_t>(pointer));

	Check("auto login: WM_ERASEBKGND 1", WOL::Auto_Login_Query_Proc(dialog, 0x14, 0, 0) == 1);
	Validated.clear();
	Check("auto login: WM_PAINT 1", WOL::Auto_Login_Query_Proc(dialog, 0xF, 0, 0) == 1);
	Check("auto login: WM_PAINT validates the whole window", !Validated.empty()
		&& Validated.back() == std::pair<void *, void const *>(dialog, nullptr));
	Check("auto login: other messages 0", WOL::Auto_Login_Query_Proc(dialog, 0x200, 0, 0) == 0
		&& WOL::Auto_Login_Query_Proc(dialog, 0x111, 3, 0) == 0 && !control.Done);

	// OK: the nick written as the auto log-in persona, ended with 1.
	Write_File("[Ask]\nAutoLogin=yes\n");
	InitialValues::g_b73e40 = Wstring("neo");
	Check("auto login: OK 0", WOL::Auto_Login_Query_Proc(dialog, 0x111, 1, 0) == 0);
	Check("auto login: OK: the persona, ended with 1", control.Done && control.ResultValue == 1
		&& std::strcmp(WOL::Auto_Login_Persona().PeekBuffer(), "neo") == 0 && WOL::Ask_Auto_Login());

	// Cancel: the question kept unless "don't ask" (0x6F9) is checked;
	// ended with 2 (the notification code in the high word ignored).
	control.Done = false;
	Checked = 1;
	Check("auto login: Cancel 0", WOL::Auto_Login_Query_Proc(dialog, 0x111, 0x10002, 0) == 0);
	Check("auto login: Cancel, checked: not asked again, ended with 2", control.Done && control.ResultValue == 2
		&& !WOL::Ask_Auto_Login() && Has(Read_File(), "AutoLogin=no"));
	control.Done = false;
	Checked = 0;
	WOL::Auto_Login_Query_Proc(dialog, 0x111, 2, 0);
	Check("auto login: Cancel, unchecked: asked again", control.Done && control.ResultValue == 2 && WOL::Ask_Auto_Login()
		&& std::strcmp(WOL::Auto_Login_Persona().PeekBuffer(), "neo") == 0);
	Checked = 2;
	control.Done = false;
	WOL::Auto_Login_Query_Proc(dialog, 0x111, 2, 0);
	Check("auto login: Cancel, indeterminate (2): asked again", control.Done && WOL::Ask_Auto_Login());

	Platform::ValidateRectHandler = nullptr;
	InitialValues::g_b73e40 = Wstring("");
	W23dStage::Remove();
	unlink("wolinfoMD.ini");
}

} // namespace

// No rectangle answered: a zero one written (the paint reads its stack
// otherwise, FIX PaintRectsUnset).
static int Zero_Rect(void *, LTRBStruct * rect)
{
	*rect = LTRBStruct{};
	return 0;
}

int main()
{
	mkdir("w23u_wolmain_test.d", 0755);
	if (chdir("w23u_wolmain_test.d") != 0) {
		std::printf("FAIL cannot enter w23u_wolmain_test.d\n");
		return 1;
	}
	TestAskFile();
	TestReadOptions();
	TestApplyOptions();
	TestTermSinkModule();
	TestLogOut();
	TestShutDown();
	// What the dialogs' paint (WM_PAINT: OwnerDraw::Paint) reads unchecked
	// and the game always has, lent in both builds: the rectangles (FIX
	// PaintRectsUnset), the screens (FIX PaintNoScreen) and the background
	// picture "dbak6440.pcx" (FIX PaintNoPicture).
	Platform::ClientRectHandler = &Zero_Rect;
	Platform::WindowRectHandler = &Zero_Rect;
	static BSurface lentScreen(640, 480);
	static BSurface lentPrimary(640, 480);
	static BSurface lentPicture(640, 480);
	Surface * const savedScreen = DSurface::Alternate;
	Surface * const savedPrimary = DSurface::Primary;
	DSurface::Alternate = &lentScreen;
	DSurface::Primary = &lentPrimary;
	PCX::Entry lentEntry;
	lentEntry.Surface = &lentPicture;
	PCX::Instance.Pictures.Insert(Wstring("dbak6440.pcx"), lentEntry);
	TestOfferMatchBuddy();
	TestAutoLoginQuery();
	PCX::Entry lentOut;
	PCX::Instance.Pictures.Remove(Wstring("dbak6440.pcx"), &lentOut);
	DSurface::Alternate = savedScreen;
	DSurface::Primary = savedPrimary;
	Platform::ClientRectHandler = nullptr;
	Platform::WindowRectHandler = nullptr;
	unlink("wolinfoMD.ini");
	if (chdir("..") == 0) {
		rmdir("w23u_wolmain_test.d");
	}
	if (failures == 0) {
		std::printf("w23u_wolmain_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
