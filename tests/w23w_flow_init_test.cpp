// VERIFIES 0x77B900
// VERIFIES 0x77BC10
// VERIFIES 0x7AC9D0
// VERIFIES 0x7A2F30
// VERIFIES 0x7A2EA0
// VERIFIES 0x7AC670
// VERIFIES 0x7AC680
// VERIFIES 0x780110
// VERIFIES 0x785370
// VERIFIES 0x786390
// VERIFIES 0x779730
// VERIFIES 0x779B50
// VERIFIES 0x779C90
// VERIFIES 0x779DD0
// VERIFIES 0x779F10
// VERIFIES 0x77A4A0
// VERIFIES 0x77A700
// VERIFIES 0x797640
// VERIFIES 0x786EF0
//
// The online code's start and the login's small pieces (wave 23w, fork
// C1), expected values by hand from the disassembly: the Servers and
// QuickLadders initializers (an empty list; 128 buckets, nothing in
// them); the list's Peek (the element's address, out of range false and
// left); the sink module's set-up, the connection helper (the container
// asked, the point found, Advise with the sink; each released; the first
// failure answered) and the two pointer releases; Reset_State (each
// global its value); Create_Objects (each missing object its message box
// and -2, an old chat object TXT_APIWRONGVERSION, else RegPath told and
// the registry's SKU, 1); Initialize (once only; the SKU byte, ProductSKU
// 0x2900 more, the events made); the wolinfoMD.ini settings (read without
// making the file, written making it); the server list's wait (each event's
// answer, the dialog closed, AwaitingConnection given back); the login
// errors (the box kind and the support page).
#include "w24u_b_standins.h"
#include "file/cdfileclass.h"
#include "game/initialvalues.h"
#include "ini/cciniclass.h"
#include "platform/com.h"
#include "platform/process.h"
#include "platform/registry.h"
#include "platform/window.h"
#include "runtime/pending.h"
#include "session/playerprofile.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/ui.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w22w_box.h"
#include "winsock/firewallhelperclass.h"
#include "wol/channellist.h"
#include "wol/channelusers.h"
#include "wol/eventsinks.h"
#include "wol/flowinit.h"
#include "wol/flowlogin.h"
#include "wol/ladders.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"
#include "wol/matchrequest.h"
#include "wol/shell.h"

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

// The connection point and its container.
struct Point : WOL::ConnectionPoint
{
	std::vector<void *> Sinks;
	long AdviseAnswer = 0;
	int Releases = 0;
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const &, void **) override { return 0x80004002; }
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return 1; }
	unsigned long OPENYR_SYSTEM_CALL Release() override
	{
		++Releases;
		return 0;
	}
	long OPENYR_SYSTEM_CALL GetConnectionInterface(ClassID *) override { return 0; }
	long OPENYR_SYSTEM_CALL GetConnectionPointContainer(void **) override { return 0; }
	long OPENYR_SYSTEM_CALL Advise(void * sink, unsigned long * cookie) override
	{
		Sinks.push_back(sink);
		*cookie = 100 + static_cast<unsigned long>(Sinks.size());
		return AdviseAnswer;
	}
	long OPENYR_SYSTEM_CALL Unadvise(unsigned long) override { return 0; }
	long OPENYR_SYSTEM_CALL EnumConnections(void **) override { return 0; }
};

struct Container : WOL::ConnectionPointContainer
{
	Point Points;
	std::vector<ClassID> Asked;
	long FindAnswer = 0;
	int Releases = 0;
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const &, void **) override { return 0x80004002; }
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

long Answer_Container(Container & container, void const * interfaceId, void ** out)
{
	if (Platform_SameId(*static_cast<ClassID const *>(interfaceId), WOL::IID_IConnectionPointContainer)) {
		*out = static_cast<WOL::ConnectionPointContainer *>(&container);
		return 0;
	}
	return 0x80004002;
}

struct Chat : W19nFakeChat
{
	Container Points;
	unsigned long Version = 0x10010;
	std::vector<std::string> Attributes;
	std::vector<unsigned long> SKUs;
	std::vector<std::string> ServerAsks;
	long OPENYR_SYSTEM_CALL QueryInterface(void const * interfaceId, void ** out) override
	{
		return Answer_Container(Points, interfaceId, out);
	}
	long OPENYR_SYSTEM_CALL GetVersion(unsigned long * version) override
	{
		*version = Version;
		return 0;
	}
	long OPENYR_SYSTEM_CALL SetAttributeValue(char * name, char * value) override
	{
		Attributes.push_back(std::string(name) + "=" + value);
		return 0;
	}
	long OPENYR_SYSTEM_CALL SetProductSKU(unsigned long sku) override
	{
		SKUs.push_back(sku);
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestServerList(unsigned long sku, unsigned long version, char * login, char * password, int timeout) override
	{
		char line[128];
		std::snprintf(line, sizeof(line), "%lx %lx %s %s %d", sku, version, login, password, timeout);
		ServerAsks.emplace_back(line);
		return 0;
	}
};

struct NetUtil : W21w::NetUtil
{
	Container Points;
	long OPENYR_SYSTEM_CALL QueryInterface(void const * interfaceId, void ** out) override
	{
		return Answer_Container(Points, interfaceId, out);
	}
};

struct Download : W21w::Download
{
	Container Points;
	long OPENYR_SYSTEM_CALL QueryInterface(void const * interfaceId, void ** out) override
	{
		return Answer_Container(Points, interfaceId, out);
	}
};

Chat * MadeChat = nullptr;
NetUtil * MadeNetUtil = nullptr;
Download * MadeDownload = nullptr;

long Make_Chat(ClassID const &, void ** out)
{
	*out = static_cast<WOL::IChat *>(MadeChat);
	return 0;
}
long Make_NetUtil(ClassID const &, void ** out)
{
	*out = static_cast<WOL::INetUtil *>(MadeNetUtil);
	return 0;
}
long Make_Download(ClassID const &, void ** out)
{
	*out = static_cast<WOL::IDownload *>(MadeDownload);
	return 0;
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
		char buffer[512];
		std::size_t const read = std::fread(buffer, 1, sizeof(buffer), file);
		text.assign(buffer, read);
		std::fclose(file);
	}
	return text;
}

void TestInitializers()
{
	Check("initializer: Servers empty", WOL::Servers.Count == 0 && WOL::Servers.Capacity == 0 && WOL::Servers.Items == nullptr);
	Check("initializer: QuickLadders 128 buckets, empty", WOL::QuickLadders.TableSize == 128 && WOL::QuickLadders.Count == 0
		&& WOL::QuickLadders.Table != nullptr && WOL::QuickLadders.Table[127] == nullptr);
}

void TestPeek()
{
	WOL::TServer server;
	std::strcpy(server.name, "a:one");
	WOL::Servers.Insert(server, 0);
	std::strcpy(server.name, "b:two");
	WOL::Servers.Insert(server, 1);
	WOL::TServer * found = nullptr;
	Check("peek: the address", WOL::Servers.Peek(&found, 1) && found == WOL::Servers.Items + 1
		&& std::strcmp(found->name, "b:two") == 0);
	WOL::TServer * const kept = found;
	Check("peek: past the end", !WOL::Servers.Peek(&found, 2) && found == kept);
	Check("peek: negative", !WOL::Servers.Peek(&found, -1) && found == kept);
	WOL::Servers.Count = 0;
}

void TestHelpers()
{
	Check("module: none", WOL::Init_Sink_Module(nullptr, nullptr, nullptr) == 0);
	WOL::SinkModule module;
	module.Words14[0] = 9;
	module.Word68 = 9;
	module.Words74[3] = 9;
	module.Word64 = 0x300;
	char instance = 0;
	Check("module: set up", WOL::Init_Sink_Module(&module, nullptr, &instance) == 0 && module.Instance == &instance
		&& module.ResourceInstance == &instance && module.TypeLibInstance == &instance && module.ObjectMap == nullptr
		&& module.Words14[0] == 0 && module.Word68 == 0 && module.Byte6C == 1 && module.Words74[3] == 0
		&& module.Word64 == 0x300);

	WOL::ConnectionPoint * none = nullptr;
	WOL::Release_Pointer(&none);
	Point point;
	WOL::ConnectionPoint * held = &point;
	WOL::Release_Pointer(&held);
	Container container;
	WOL::ConnectionPointContainer * heldContainer = &container;
	WOL::Release_Pointer(&heldContainer);
	Check("release: once each, none for null", point.Releases == 1 && container.Releases == 1);

	Download download;
	char sink = 0;
	unsigned long cookie = 0;
	Check("advise: connected", WOL::Advise_Sink(&download, &sink, WOL::IID_IDownloadEvent, &cookie) == 0 && cookie == 101
		&& download.Points.Points.Sinks == std::vector<void *>{&sink}
		&& Platform_SameId(download.Points.Asked.at(0), WOL::IID_IDownloadEvent)
		&& download.Points.Releases == 1 && download.Points.Points.Releases == 1);
	download.Points.FindAnswer = 0x80040200;
	Check("advise: no point", WOL::Advise_Sink(&download, &sink, WOL::IID_IDownloadEvent, &cookie) == 0x80040200
		&& download.Points.Points.Sinks.size() == 1 && download.Points.Releases == 2 && download.Points.Points.Releases == 1);
}

void TestResetState()
{
	CCINIClass rules;
	CCINIClass * const savedRules = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	SessionClass & session = SessionClass::Instance;
	WOL::LobbyChannels.Count = 3;
	WOL::TeamQueries.Insert(Wstring("t"), 0);
	WOL::Buddies.Insert(Wstring("b"), 0);
	WOL::ChannelListRequests.Insert(4, 0);
	WOL::MatchState = 7;
	WOL::MatchTimeout = 5;
	WOL::ServerIndex = 4;
	WOL::AwaitingConnection = true;
	WOL::ErrorText[0] = u'x';
	WOL::Chat = reinterpret_cast<WOL::IChat *>(&session);
	char mark = 0;
	WOL::Events[3] = &mark;
	WOL::ResetWord84A1BC = 0;
	WOL::ResetSlots[5] = 3;
	WOL::CurrentMangler = 2;
	session.GameMode = 4;
	session.unknown_0C = 3;
	WOL::Reset_State();
	Check("reset: a quick match tournament", WOL::ActiveLadders == &WOL::QuickLadders && WOL::GameSKU == 0x2300
		&& WOL::GameSKUCopy == 0x2300);
	Check("reset: the lists", WOL::LobbyChannels.Count == 0 && WOL::TeamQueries.Count == 0 && WOL::Buddies.Count == 0
		&& WOL::ChannelListRequests.Count == 0 && WOL::Teams.Count == 0);
	Check("reset: the state", WOL::MatchState == 1 && WOL::MatchTimeout == -1 && WOL::ServerIndex == 0
		&& !WOL::AwaitingConnection && WOL::ErrorText[0] == 0 && WOL::Chat == nullptr && WOL::Events[3] == nullptr
		&& WOL::ResetWord84A1BC == -1 && WOL::ResetSlots[5] == -1 && WOL::ResetWordB76E38 == 1 && WOL::CurrentMangler == 0);
	Check("reset: the lobby names, the profile", WOL::LobbyNames[0] != nullptr
		&& std::u16string(WOL::LobbyNames[0]) == u"L1" && std::u16string(WOL::LobbyNames[7]) == u"L8"
		&& WOL::HeldProfile.Pointer != nullptr);
	Check("reset: the world domination state in a day", WOL::NextWDTStateTime > static_cast<int>(std::time(nullptr)) + 86000);
	session.GameMode = 0;
	session.unknown_0C = 0;
	WOL::ProductSKU = 0x2907;
	WOL::Reset_State();
	Check("reset: else Ladders", WOL::ActiveLadders == &WOL::Ladders && WOL::GameSKU == 0x2907);
	CCINIClass::INI_Rules = savedRules;
}

void TestCreateObjects()
{
	CCINIClass rules;
	CCINIClass * const savedRules = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	Platform_ClearComClasses();
	{
		W22wBox::Scope box;
		Check("objects: no chat object", WOL::Create_Objects(nullptr) == -2 && WOL::Chat == nullptr
			&& box.Texts() == std::vector<std::u16string>{u"api missing"} && WOL::ModulePointer == &WOL::Module
			&& WOL::Module.Size == 0x84 && WOL::Module.Word64 == 0x300 && WOL::Module.Byte6C == 1);
	}
	Chat chat;
	MadeChat = &chat;
	Platform_RegisterComClass(WOL::CLSID_Chat, &Make_Chat);
	// The sinks are made for real since wave 24w (the seams 0x7853FA and
	// 0x7854D8 closed): each Create_Objects makes new ones, one module lock
	// each (left made: the fakes keep no references).
	int const locks = WOL::SinkModuleLocks;
	chat.Points.Points.AdviseAnswer = 1;
	{
		W22wBox::Scope box;
		Check("objects: the chat sink not connected", WOL::Create_Objects(nullptr) == -2 && WOL::Chat == &chat
			&& WOL::ChatSink != nullptr && WOL::SinkModuleLocks == locks + 1
			&& chat.Points.Points.Sinks == std::vector<void *>{static_cast<WOL::IChatEvent *>(WOL::ChatSink)}
			&& box.Texts().size() == 1);
	}
	chat.Points.Points.AdviseAnswer = 0;
	{
		W22wBox::Scope box;
		Check("objects: no net-util object", WOL::Create_Objects(nullptr) == -2 && WOL::ChatCookie == 102
			&& WOL::NetUtil == nullptr && box.Texts().size() == 1);
	}
	NetUtil netUtil;
	MadeNetUtil = &netUtil;
	Platform_RegisterComClass(WOL::CLSID_NetUtil, &Make_NetUtil);
	{
		W22wBox::Scope box;
		Check("objects: no download object", WOL::Create_Objects(nullptr) == -2 && WOL::NetUtil == &netUtil
			&& WOL::NetUtilSink != nullptr
			&& netUtil.Points.Points.Sinks == std::vector<void *>{static_cast<WOL::INetUtilEvent *>(WOL::NetUtilSink)}
			&& WOL::Download == nullptr
			&& box.Texts().size() == 1);
	}
	Download download;
	MadeDownload = &download;
	Platform_RegisterComClass(WOL::CLSID_Download, &Make_Download);
	chat.Version = 0x1000F;
	{
		W22wBox::Scope box;
		Check("objects: an old chat object", WOL::Create_Objects(nullptr) == -2 && WOL::Download == &download
			&& WOL::DownloadSink != nullptr && download.Points.Points.Sinks.size() == 1
			&& box.Texts() == std::vector<std::u16string>{u"api old"} && chat.Attributes.empty());
	}
	chat.Version = 0x10010;
	{
		W22wBox::Scope box;
		Check("objects: all made, no SKU", WOL::Create_Objects(nullptr) == 1 && box.Boxes.empty()
			&& chat.Attributes == std::vector<std::string>{"RegPath=SOFTWARE\\Westwood\\Yuri's Revenge"} && chat.SKUs.empty());
	}
	unsigned const sku = 0x2912;
	Platform::Registry_Set_Value(Platform::RegistryLocalMachine, "SOFTWARE\\Westwood\\Yuri's Revenge", "SKU",
		Platform::RegistryDword, &sku, 4);
	Check("objects: the registry's SKU told", WOL::Create_Objects(nullptr) == 1 && chat.SKUs == std::vector<unsigned long>{0x2912});

	// Initialize: once only.
	WOL::InternetStarted = true;
	WOL::Events[2] = nullptr;
	Check("initialize: started already", WOL::Initialize() == 1 && WOL::Events[2] == nullptr);
	WOL::InternetStarted = false;
	Check("initialize: started", WOL::Initialize() == 1 && WOL::InternetStarted && WOL::SKUByte == 0x12
		&& WOL::ProductSKU == 0x2912 && WOL::AwaitingConnection && WOL::Events[0] != nullptr && WOL::Events[17] != nullptr
		&& WOL::Events[0] != WOL::Events[17] && WOL::Chat == &chat);
	WOL::InternetStarted = false;
	Platform::Registry_Clear();
	Platform_ClearComClasses();
	WOL::Chat = nullptr;
	WOL::NetUtil = nullptr;
	WOL::Download = nullptr;
	WOL::AwaitingConnection = false;
	CCINIClass::INI_Rules = savedRules;
}

void TestSettings()
{
	unlink("wolinfoMD.ini");
	Check("settings: no file: no question, not made", !WOL::Ask_Auto_Login() && access("wolinfoMD.ini", F_OK) != 0);
	Check("settings: no file: no persona", WOL::Auto_Login_Persona().Length() == 0
		&& WOL::Last_Valid_Persona().Length() == 0 && access("wolinfoMD.ini", F_OK) != 0);
	Write_File("[Ask]\nAutoLogin=no\n");
	Check("settings: asked no", !WOL::Ask_Auto_Login());
	Write_File("[DefaultPersona]\nAutoLogin=bob\nLastValid=amy\n");
	Check("settings: asked by default", WOL::Ask_Auto_Login());
	Check("settings: the personas", std::strcmp(WOL::Auto_Login_Persona().PeekBuffer(), "bob") == 0
		&& std::strcmp(WOL::Last_Valid_Persona().PeekBuffer(), "amy") == 0);
	Wstring carl("carl");
	WOL::Set_Auto_Login_Persona(carl);
	Check("settings: written, the rest kept", std::strcmp(WOL::Auto_Login_Persona().PeekBuffer(), "carl") == 0
		&& std::strcmp(WOL::Last_Valid_Persona().PeekBuffer(), "amy") == 0);
	Wstring eve("eve");
	WOL::Set_Last_Valid_Persona(eve);
	Check("settings: the last valid written", std::strcmp(WOL::Last_Valid_Persona().PeekBuffer(), "eve") == 0
		&& std::strcmp(WOL::Auto_Login_Persona().PeekBuffer(), "carl") == 0);
	unlink("wolinfoMD.ini");
	WOL::Set_Last_Valid_Persona(eve);
	Check("settings: the last valid: the file made, nothing in it", access("wolinfoMD.ini", F_OK) == 0 && Read_File().empty());
	unlink("wolinfoMD.ini");
	Wstring dan("dan");
	WOL::Set_Auto_Login_Persona(dan);
	// Quirk: the file just made is still open for reading when saved.
	Check("settings: the file made, nothing in it", access("wolinfoMD.ini", F_OK) == 0 && Read_File().empty());
	WOL::Set_Auto_Login_Persona(dan);
	Check("settings: then written", Read_File().find("AutoLogin=dan") != std::string::npos
		&& std::strcmp(WOL::Auto_Login_Persona().PeekBuffer(), "dan") == 0);
	unlink("wolinfoMD.ini");
}

void TestProfileSetters()
{
	WideWstring const none;
	PlayerProfile profile(Wstring("east"), 0, false, 0, 0, 0, 0, 0, 0, 0, 0, false, none, none);
	WOL::Set_Profile_Server(profile, Wstring("east"));
	Check("server: the same: unchanged", !profile.Changed);
	WOL::Set_Profile_Server(profile, Wstring("west"));
	Check("server: another: taken", profile.Changed && std::strcmp(profile.Server.PeekBuffer(), "west") == 0);
	profile.Changed = false;
	WOL::Set_Profile_Locale(profile, 0, 3);
	Check("locale: none for none: unchanged", !profile.Changed && profile.Locale == 0);
	WOL::Set_Profile_Locale(profile, 5, 1);
	Check("locale: the first taken", profile.Changed && profile.Locale == 5 && profile.State == 1);
	profile.Changed = false;
	profile.LocaleVerified = true;
	WOL::Set_Profile_Locale(profile, 6, 0);
	Check("locale: a less sure one refused", !profile.Changed && profile.Locale == 5);
	WOL::Set_Profile_Locale(profile, 6, 3);
	Check("locale: state 3 taken, unverified", profile.Changed && profile.Locale == 6 && profile.State == 3
		&& !profile.LocaleVerified);
	profile.Changed = false;
	WOL::Set_Profile_Locale(profile, 6, 1);
	Check("locale: the same, not 2: unchanged", !profile.Changed && !profile.LocaleVerified);
	WOL::Set_Profile_Locale(profile, 6, 2);
	Check("locale: the same with 2: verified", profile.Changed && profile.LocaleVerified && profile.State == 3);
	profile.Changed = false;
	WOL::Set_Profile_Locale(profile, 6, 2);
	Check("locale: verified once", !profile.Changed);
}

std::deque<unsigned> Waits;
std::vector<unsigned> Timeouts;
std::vector<int> Resets;
char EventMarks[18];
unsigned On_Wait(void * const *, unsigned count, unsigned milliseconds)
{
	Timeouts.push_back(milliseconds);
	if (Waits.empty() || count != 18) {
		return 0; // the abort ends any runaway case
	}
	unsigned const result = Waits.front();
	Waits.pop_front();
	return result;
}
std::deque<int> Errors;
bool On_Reset(void * event)
{
	int index = -1;
	for (int i = 0; i < 18; ++i) {
		if (event == &EventMarks[i]) {
			index = i;
		}
	}
	Resets.push_back(index);
	if (index == 9 && !Errors.empty()) {
		Errors.pop_front();
	}
	return true;
}

int Run_List(std::vector<unsigned> results, unsigned skuBits)
{
	Waits.assign(results.begin(), results.end());
	Timeouts.clear();
	Resets.clear();
	return WOL::Request_Server_List(skuBits);
}

void TestServerList()
{
	Chat chat;
	WOL::Chat = &chat;
	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &EventMarks[i];
	}
	WOL::WaitEventsHandler = &On_Wait;
	WOL::ResetEventHandler = &On_Reset;
	WOL::SKUByte = 0x12;
	WOL::ProductSKU = 0x2912;
	WOL::Servers.Count = 2;
	WOL::ServerIndex = 3;
	WOL::AwaitingConnection = false;
	WOL::ConnectError = 0x4012F;
	int const pumps = MessagePumpCount;
	Check("servers: the list and the message: 0", Run_List({0x102, 1, 9}, 0x2900) == 0
		&& chat.ServerAsks == std::vector<std::string>{"2912 10001 TibSun TibPass99 30"}
		&& chat.SKUs == std::vector<unsigned long>{0x2912} && Resets == std::vector<int>{1, 9}
		&& Timeouts == std::vector<unsigned>{50, 50, 50} && MessagePumpCount - pumps >= 1);
	Check("servers: the state", WOL::Servers.Count == 0 && WOL::ServerIndex == 0 && !WOL::AwaitingConnection);
	Check("servers: the message first", Run_List({9, 4, 1}, 0) == 0 && chat.ServerAsks.back() == "12 10001 TibSun TibPass99 30");
	Check("servers: event 8: 2", Run_List({8}, 0) == 2);
	WOL::AwaitingConnection = true;
	Check("servers: the abort: 1, the flag given back", Run_List({1, 0}, 0) == 1 && WOL::AwaitingConnection);
	WOL::AwaitingConnection = false;
	WOL::ConnectError = 0x80040070;
	Check("servers: another error waited past", Run_List({9, 0}, 0) == 1 && Resets == std::vector<int>{9, 0});
	WOL::ConnectError = 0x80040068;
	{
		W22wBox::Scope box;
		Check("servers: can't connect", Run_List({9}, 0) == 1 && box.Texts() == std::vector<std::u16string>{u"no connect"}
			&& box.Boxes[0].Dialog == 0xD0);
	}
	WOL::ConnectError = 0x8004006B;
	Check("servers: 0x8004006B waited past", Run_List({9, 8}, 0) == 2);
	WOL::ConnectError = 0x8004006D;
	{
		W22wBox::Scope box;
		Check("servers: 0x8004006D can't connect", Run_List({9}, 0) == 1 && box.Boxes.size() == 1);
	}
	WOL::WaitEventsHandler = nullptr;
	WOL::ResetEventHandler = nullptr;
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	WOL::Chat = nullptr;
}

std::vector<std::string> Started;
// The WOL shell's start: no flags, a zeroed start-up information, the
// thread's handle not asked for ("?" in front otherwise).
void * On_Create(char const * application, char const * commandLine, unsigned flags, bool ownStartupInfo,
	void ** thread)
{
	Started.push_back(std::string(flags == 0 && !ownStartupInfo && thread == nullptr ? "" : "?") + application + "|"
		+ commandLine);
	static char process = 0;
	return &process;
}
int On_Find(char const *, char const *, char * program)
{
	std::strcpy(program, "browser.exe");
	return 42;
}

void TestLoginError()
{
	std::u16string const error = u"bad login";
	std::memcpy(WOL::ErrorText, error.c_str(), (error.size() + 1) * sizeof(char16_t));
	WOL::ShellFindExecutableHandler = &On_Find;
	Platform::CreateProcessHandler = &On_Create;
	WOL::SKUByte = 7;
	WOL::LoginResult = static_cast<int>(0x80040001u);
	{
		W22wBox::Scope box;
		Check("login error: shown", !WOL::Show_Login_Error() && box.Texts() == std::vector<std::u16string>{error}
			&& box.Boxes[0].Dialog == 0xD0);
	}
	WOL::LoginResult = static_cast<int>(0x80040073u);
	{
		W22wBox::Scope box;
		Check("login error: 0x80040073 only shown", !WOL::Show_Login_Error() && box.Boxes.size() == 1);
	}
	WOL::LoginResult = static_cast<int>(0x80040075u);
	{
		W22wBox::Scope box(7);
		Check("login error: asked, no", WOL::Show_Login_Error() && box.Boxes[0].Dialog == 0x126 && Started.empty());
	}
	char const * const pages[][2] = {{"72", "banned"}, {"74", "disabled"}, {"75", "serialbanned"}, {"76", "serialdup"},
		{"77", "serialunknown"}, {"78", "skuserialmismatch"}};
	for (auto const & page : pages) {
		WOL::LoginResult = static_cast<int>(0x80040000u + std::stoul(page[0], nullptr, 16));
		Started.clear();
		W22wBox::Scope box(6);
		bool const answer = WOL::Show_Login_Error();
		std::string const expected = std::string("browser.exe|[open] http://apiregister.westwood.com/support/") + page[1]
			+ "_7.html";
		Check(page[1], answer && Started == std::vector<std::string>{expected} && box.Boxes.size() == 1);
	}
	WOL::ShellFindExecutableHandler = nullptr;
	Platform::CreateProcessHandler = nullptr;
	WOL::ErrorText[0] = 0;
}

} // namespace

int main()
{
	TestInitializers();
	mkdir("w23w_flow_init_test.d", 0755);
	if (chdir("w23w_flow_init_test.d") != 0) {
		std::printf("FAIL cannot enter w23w_flow_init_test.d\n");
		return 1;
	}
	W20wStrings::Scope strings({{"TXT_LOB_1", u"L1"}, {"TXT_LOB_8", u"L8"}, {"TXT_APIMISSING", u"api missing"},
		{"TXT_APIWRONGVERSION", u"api old"}, {"TXT_CANT_CONNECT", u"no connect"}, {"TXT_NOBROWSER", u"no browser"}});
	TestPeek();
	TestHelpers();
	TestResetState();
	TestCreateObjects();
	TestSettings();
	TestProfileSetters();
	TestServerList();
#ifndef _WIN32
	// Not on Windows (wave 28d): there the call is the real one (a null window, or real sockets).
	TestLoginError();
#endif
	unlink("wolinfoMD.ini");
	if (chdir("..") == 0) {
		rmdir("w23w_flow_init_test.d");
	}
	if (failures == 0) {
		std::printf("w23w_flow_init_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
