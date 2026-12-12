// VERIFIES 0x787010
//
// The log-in (wave 24w, fork L1), expected values by hand from the
// disassembly: the channels cleared and the server list asked for (SKU
// bits 0x2900, 0x2300 for game kind 3); an abort answers -2 and event 8
// -1, AwaitingConnection set. The auto log-in (online options 0): the
// persona found among the stored nicks ignoring case is the nick with its
// password (not mangled) and its profile's server (game kind 3) is
// connected to: 1. The log-in dialog: 0x10F with bit 1 clear (the last
// valid persona as the nick, the password field focused, the auto log-in
// persona cleared), cancelled: 0 with no error shown; 0x11D with bit 1
// set (HeldProfile): its server connected to (1); a ServerIndex past the
// list taken as 1; without a server (ServerIndex 0) the log-in error
// shown and 0.
#include "w24u_b_standins.h"
#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "map/mapclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/registry.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/refcountptr.h"
#include "runtime/wstring.h"
#include "session/playerprofile.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/ownerdraw.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w22w_box.h"
#include "w23d_stage.h"
#include "wol/channellist.h"
#include "wol/channelusers.h"
#include "wol/flowinit.h"
#include "wol/flowlogin.h"
#include "wol/lists.h"
#include "wol/login.h"
#include "wol/matchrequest.h"

#include <algorithm>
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

struct Mode : MPGameModeClass
{
	int FirstValidMapIndex() override { return 0; }
	void PopulateTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void DrawTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void PopulateTeamDropdownForPlayer(void *, int) override {}
	int RandomHumanCountryIndex() override { return 0; }
	int RandomAICountryIndex() override { return 0; }
	bool StartingPositionsToHouseBaseCells(char) override { return false; }
};

char StoredNick[] = "ACE";
char StoredPassword[] = "pw345678";

struct Chat : W21w::Chat
{
	std::vector<unsigned long> ListAsks;
	std::vector<std::string> Connections;
	std::vector<int> SetLocales;
	long OPENYR_SYSTEM_CALL RequestServerList(unsigned long sku, unsigned long, char *, char *, int) override
	{
		ListAsks.push_back(sku);
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestConnection(WOL::TServer * server, int, int mangle) override
	{
		Connections.push_back(std::string(server->name) + "/" + server->login + "/" + server->password + "/"
			+ std::to_string(mangle));
		return 0;
	}
	long OPENYR_SYSTEM_CALL SetClientVersion(unsigned long) override { return 0; }
	long OPENYR_SYSTEM_CALL RequestSetLocale(int locale) override
	{
		SetLocales.push_back(locale);
		return 0;
	}
	long OPENYR_SYSTEM_CALL GetNick(int slot, char ** nick, char ** password) override
	{
		if (slot != 3) {
			return 1;
		}
		*nick = StoredNick;
		*password = StoredPassword;
		return 0;
	}
};

// The hidden surface the dialog frame is drawn on (as
// tests/w23w_buddy_test.cpp's), counting the frames: each starts with a
// fill.
struct Frame : BSurface
{
	Frame()
		: BSurface(64, 48)
	{
	}
	bool Fill(unsigned) override
	{
		++Fills;
		return true;
	}
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
	int Fills = 0;
};

void Frame_Setup(Frame & hidden)
{
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	static RectangleStruct none{0, 0, 0, 0};
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	OwnerDraw::FrameLoaded = true;
	Platform::ClientRectHandler = [](void *, LTRBStruct *) { return 0; };
	DSurface::Hidden = &hidden;
}

Frame * Hidden = nullptr;

WOL::TServer Records[3];
char EventMarks[18];
std::deque<unsigned> Waits;
int IndexAfterList = 0; // ServerIndex set by the list's arrival (a sink would)

// Event 1 brings the list (the records shown), 9 the message of the day.
unsigned On_Wait(void * const *, unsigned count, unsigned)
{
	if (Waits.empty() || count != 18) {
		return 0; // the abort ends any runaway case
	}
	unsigned const result = Waits.front();
	Waits.pop_front();
	if (result == 1) {
		WOL::Servers.Count = 3;
		WOL::Servers.Capacity = 3;
		WOL::Servers.Items = Records;
		WOL::ServerIndex = IndexAfterList;
	}
	if (result == 9) {
		WOL::ConnectError = 0x4012F;
	}
	return result;
}

bool On_Reset(void *)
{
	return true;
}

void Set_Options(unsigned options)
{
	Platform::Registry_Clear();
	Platform::Registry_Set_Value(Platform::RegistryLocalMachine, "SOFTWARE\\Westwood\\WOLAPI", "Options",
		Platform::RegistryDword, &options, 4);
}

void Write_Profile_File(char const * text)
{
	std::FILE * const file = std::fopen("wolinfoMD.ini", "w");
	std::fputs(text, file);
	std::fclose(file);
}

void Prepare(std::vector<unsigned> const & waits)
{
	Waits.assign(waits.begin(), waits.end());
	for (WOL::TServer & record : Records) {
		record.login[0] = 0;
		record.password[0] = 0;
	}
	WOL::Channels.Count = 5;
	WOL::LobbyChannels.Count = 4;
	WOL::ChannelJoinPending = 1;
	WOL::LoginResult = 7;
	WOL::AwaitingConnection = false;
}

void Test_List_Failures(Chat & chat)
{
	SessionClass::Instance.unknown_0C = 4;
	Set_Options(1);
	Prepare({0});
	int answer = WOL::Log_In();
	Check("list abort: -2", answer == -2);
	Check("list abort: asked with 0x2900", chat.ListAsks == std::vector<unsigned long>{0x2900});
	Check("list abort: cleared", WOL::Channels.Count == 0 && WOL::LobbyChannels.Count == 0 && WOL::ChannelJoinPending == 0
		&& WOL::LoginResult == 0);
	Check("list abort: AwaitingConnection set", WOL::AwaitingConnection);
	Prepare({8});
	answer = WOL::Log_In();
	Check("list event 8: -1", answer == -1 && WOL::AwaitingConnection);
	Check("list failures: nothing connected", chat.Connections.empty());
}

void Test_Auto_Login(Chat & chat)
{
	SessionClass & session = SessionClass::Instance;
	session.unknown_0C = 3;
	session.PortSettingsRead = true;
	Set_Options(0); // bit 0 clear: the auto log-in; bit 1 clear: the file's profile
	Write_Profile_File("[DefaultPersona]\nAutoLogin=Ace\n\n[ace]\nServer=east.example\nLocale=4\nCountry=1\nColor=5\n");
	InitialValues::g_b73e40 = "Old";
	InitialValues::g_b7778c = "oldpw";
	WOL::MangleNick = 1;
	chat.ListAsks.clear();
	Prepare({1, 9, 2, 14});
	int const answer = WOL::Log_In();
	Check("auto: 1", answer == 1);
	Check("auto: asked with 0x2300", chat.ListAsks == std::vector<unsigned long>{0x2300});
	Check("auto: the stored nick and password", InitialValues::g_b73e40 == "ACE" && InitialValues::g_b7778c == "pw345678"
		&& WOL::MangleNick == 0);
	Check("auto: the profile's server", WOL::ServerIndex == 2
		&& chat.Connections == std::vector<std::string>{"USA:east.example/ACE/pw345678/0"});
	Check("auto: the profile's locale sent", chat.SetLocales == std::vector<int>{4});
	Check("auto: no dialog", W23dStage::Opened.empty());
	std::remove("wolinfoMD.ini");
	session.unknown_0C = 4;
}

decltype(Platform::CreateDialogIndirectHandler) StageCreate = nullptr;

void * Create_And_Init(void * instance, void const * dialogTemplate, void * parent, Platform::DialogProc proc,
	std::intptr_t param)
{
	void * const window = StageCreate(instance, dialogTemplate, parent, proc, param);
	proc(window, 0x110, 0, param);
	return window;
}

std::vector<void *> Focused;

// The log-in dialog made (the waiting dialog 0xC4 is made before it):
// its template when it was the only one besides those, its procedure
// Login_Proc; and whether it was destroyed.
unsigned Login_Template()
{
	unsigned found = 0;
	int count = 0;
	for (W23dStage::Made const & made : W23dStage::Opened) {
		if (made.Template != 0xC4) {
			found = made.Proc == &WOL::Login_Proc ? made.Template : 1;
			++count;
		}
	}
	return count == 1 ? found : 0;
}

bool Login_Destroyed()
{
	for (std::size_t i = 0; i < W23dStage::Opened.size(); ++i) {
		if (W23dStage::Opened[i].Template != 0xC4) {
			void * const window = &W23dStage::Windows[i % W23dStage::Count];
			return std::find(W23dStage::Destroyed.begin(), W23dStage::Destroyed.end(), window) != W23dStage::Destroyed.end();
		}
	}
	return false;
}

bool Was_Focused(int id)
{
	return std::find(Focused.begin(), Focused.end(), W23dStage::Item(id)) != Focused.end();
}

// The stage with the dialog pressing `id` at the first pump round.
void Stage(int id)
{
	W23dStage::Install([id](int round) {
		if (round == 0) {
			W23dStage::Press(id);
		}
	});
	StageCreate = Platform::CreateDialogIndirectHandler;
	Platform::CreateDialogIndirectHandler = &Create_And_Init;
	Focused.clear();
	Platform::FocusHandler = [](void * window) -> void * {
		Focused.push_back(window);
		return nullptr;
	};
}

void Test_Dialog_Cancelled(Chat & chat)
{
	Set_Options(1); // bit 0 set: no auto log-in; bit 1 clear: dialog 0x10F
	Write_Profile_File("[DefaultPersona]\nAutoLogin=Ace\nLastValid=Bob\n");
	InitialValues::g_b73e40 = "";
	InitialValues::g_b7778c = "";
	chat.Connections.clear();
	Stage(0x686);
	Prepare({1, 9});
	W22wBox::Scope box;
	int const fills = Hidden->Fills;
	int const answer = WOL::Log_In();
	Check("cancel: 0", answer == 0);
	Check("cancel: the frame drawn", Hidden->Fills > fills);
	Check("cancel: dialog 0x10F with Login_Proc", Login_Template() == 0x10F);
	Check("cancel: the last valid persona", InitialValues::g_b73e40 == "Bob");
	Check("cancel: the password field focused", Was_Focused(0x72C) && !Was_Focused(0x628));
	Check("cancel: the dialog ended", Login_Destroyed());
	Check("cancel: no error shown", box.Texts().empty());
	Check("cancel: AwaitingConnection set", WOL::AwaitingConnection);
	Check("cancel: the auto log-in persona cleared", WOL::Auto_Login_Persona().Length() == 0);
	Check("cancel: nothing connected", chat.Connections.empty());
	Platform::CreateDialogIndirectHandler = StageCreate;
	W23dStage::Remove();
	std::remove("wolinfoMD.ini");
}

void Test_Dialog_Connected(Chat & chat)
{
	Set_Options(3); // bit 0 set; bit 1 set: dialog 0x11D, HeldProfile
	auto * const held = new PlayerProfile();
	held->Server = "west.example";
	held->Locale = 6;
	held->Country = 1;
	held->Color = 5;
	WOL::HeldProfile.Assign(held);
	InitialValues::g_b73e40 = "Cid";
	InitialValues::g_b7778c = "pw111111";
	chat.Connections.clear();
	Stage(0x539);
	Prepare({1, 9, 2, 14});
	int answer = WOL::Log_In();
	Check("log in: 1", answer == 1);
	Check("log in: dialog 0x11D", Login_Template() == 0x11D && Login_Destroyed());
	Check("log in: the nick field focused", Was_Focused(0x628) && !Was_Focused(0x72C));
	Check("log in: the profile's server", WOL::ServerIndex == 1
		&& chat.Connections == std::vector<std::string>{"EU:west.example/Cid/pw111111/0"});
	Check("log in: AwaitingConnection cleared", !WOL::AwaitingConnection);
	Platform::CreateDialogIndirectHandler = StageCreate;
	W23dStage::Remove();

	// No server in the profile, ServerIndex past the list: -1, then 1.
	held->Server = "";
	chat.Connections.clear();
	IndexAfterList = 7;
	Stage(0x539);
	Prepare({1, 9, 2, 14});
	answer = WOL::Log_In();
	Check("past the list: 1", answer == 1);
	Check("past the list: server 1", WOL::ServerIndex == 1 && chat.Connections.size() == 1
		&& chat.Connections[0].rfind("EU:west.example/", 0) == 0);
	Platform::CreateDialogIndirectHandler = StageCreate;
	W23dStage::Remove();

	// ServerIndex 0 (as the list's request leaves it): nothing connected.
	held->Server = "";
	IndexAfterList = 0;
	chat.Connections.clear();
	std::memcpy(WOL::ErrorText, u"login error", sizeof(u"login error"));
	Stage(0x539);
	Prepare({1, 9});
	{
		W22wBox::Scope box;
		answer = WOL::Log_In();
		Check("no server: 0", answer == 0);
		Check("no server: the log-in error", box.Texts() == std::vector<std::u16string>{u"login error"});
	}
	Check("no server: nothing connected, AwaitingConnection set", chat.Connections.empty() && WOL::AwaitingConnection);
	Platform::CreateDialogIndirectHandler = StageCreate;
	W23dStage::Remove();
	WOL::HeldProfile.Assign(nullptr);
}

} // namespace

int main()
{
	mkdir("w24w_login_flow_test.d", 0755);
	if (chdir("w24w_login_flow_test.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	std::remove("wolinfoMD.ini");
	RulesClass rules;
	RulesClass::Instance = &rules;
	CCINIClass rulesIni;
	rulesIni.WriteString("Countries", "0", "Americans");
	rulesIni.WriteString("Countries", "1", "Russians");
	CCINIClass::INI_Rules = &rulesIni;
	static Mode first;
	first.MPModeIndex = 1;
	MPGameModeClass::ModeList()->Clear();
	MPGameModeClass::ModeList()->AddItem(&first);
	std::vector<CellClass *> cells(0x40000, nullptr);
	CellClass ** const savedCells = MapClass::Instance.Cells.Items;
	MapClass::Instance.Cells.Items = cells.data();

	std::strcpy(Records[0].name, "Ladder:ladder.example");
	std::strcpy(Records[1].name, "EU:west.example");
	std::strcpy(Records[2].name, "USA:east.example");
	W20wStrings::Scope strings({{"TXT_FETCHING_SERVLIST", u"fetching"}, {"TXT_CANT_CONNECT", u"no connect"},
		{"TXT_CONNECTING_SERVER", u"connecting"}, {"TXT_WDT_NET_ERR", u"net error"}});
	Frame hidden;
	Hidden = &hidden;
	Frame_Setup(hidden);
	WOL::InternetStarted = true;
	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &EventMarks[i];
	}
	WOL::WaitEventsHandler = &On_Wait;
	WOL::ResetEventHandler = &On_Reset;
	{
		Chat chat;
		Test_List_Failures(chat);
		Test_Auto_Login(chat);
		Test_Dialog_Cancelled(chat);
		Test_Dialog_Connected(chat);
	}
	WOL::WaitEventsHandler = nullptr;
	WOL::ResetEventHandler = nullptr;
	WOL::InternetStarted = false;
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	WOL::Servers.Count = 0;
	WOL::Servers.Capacity = 0;
	WOL::Servers.Items = nullptr;
	Platform::Registry_Clear();
	Platform::ClientRectHandler = nullptr;
	DSurface::Hidden = nullptr;
	MapClass::Instance.Cells.Items = savedCells;
	MPGameModeClass::ModeList()->Clear();
	CCINIClass::INI_Rules = nullptr;
	RulesClass::Instance = nullptr;
	if (chdir("..") != 0) {
		return 1;
	}
	if (failures == 0) {
		std::printf("w24w_login_flow_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
