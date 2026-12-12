// VERIFIES 0x787770
//
// The chat lobby screen (wave 24w, fork L1), expected values by hand from
// the disassembly. Not logged in (PumpHeld) with the log-in aborted: its
// answer (-2) at once, the tour's team sent first (game kind 3 at mode 4)
// and the battle lists filled, ChatMuted and GamePhase cleared. The
// channel list refused, with a dialog given: no dialog made, the squad
// asked for (SquadRequests one more, 0xB77DE0 set), the buddy lists
// emptied and asked for again, 0x84A1BC 0x29, the error text shown, 0;
// in the tour the teams emptied, otherwise the next buddy looked for
// first (a channel list of type 0x29 with pings asked for). The lobby
// joined (dialog 0x113 made with Lobby_Proc, the message of the day a
// line at a time and a line feed, the waiting dialog's texts): a game
// started (event 7) leaves the channel, answers 1 and sets ChatMuted; a
// second lobby asked for meanwhile (JoinLobbyNow) disables the eleven
// buttons and posts 0x593 again; event 15 closes the lobby, leaves the
// channel, answers 2 with the error text dropped; an error at the join
// (event 5) closes it and shows the error text. The lobby's procedure is
// the real one since wave 25a (no seam): WM_SETFOCUS focuses the chat box.
#include "w24u_b_standins.h"
#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "map/mapclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/postmessage.h"
#include "platform/registry.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/wstring.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "w20w_chatlist.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w22w_box.h"
#include "w23d_stage.h"
#include "winsock/winsockinterfaceclass.h"
#include "wol/channellist.h"
#include "wol/channelusers.h"
#include "wol/dictionaries.h"
#include "wol/eventsinks.h"
#include "wol/flowinit.h"
#include "wol/lists.h"
#include "wol/lobbyscreen.h"
#include "wol/sinkjoin.h"
#include "w24m_g1_standins.h" // a mouse and a glyphless game font (FIX MessageBoxMouseNull, ChatTextFontNull)

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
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

struct Chat : W21w::Chat
{
	std::vector<unsigned long> ServerLists;
	std::vector<std::string> ListAsks; // "type/ping"
	long ListAnswer = 0;
	std::vector<std::string> Joins; // "name/key"
	std::vector<unsigned long> Squads;
	std::vector<int> SetTeams;
	int BuddyAsks = 0;
	long OPENYR_SYSTEM_CALL RequestServerList(unsigned long sku, unsigned long, char *, char *, int) override
	{
		ServerLists.push_back(sku);
		return 0;
	}
	long OPENYR_SYSTEM_CALL SetClientVersion(unsigned long) override { return 0; }
	long OPENYR_SYSTEM_CALL RequestChannelList(int type, int ping) override
	{
		ListAsks.push_back(std::to_string(type) + "/" + std::to_string(ping));
		return ListAnswer;
	}
	long OPENYR_SYSTEM_CALL RequestChannelJoin(WOL::TChannel * channel) override
	{
		Joins.push_back(std::string(channel->name) + "/" + channel->key);
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestSquadInfo(unsigned long id) override
	{
		Squads.push_back(id);
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestSetTeam(int team) override
	{
		SetTeams.push_back(team);
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestBuddyList() override
	{
		++BuddyAsks;
		return 0;
	}
};

// The hidden surface the dialog frame is drawn on (as
// tests/w24w_login_flow_test.cpp's), counting the frames.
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
char EventMarks[18];
std::deque<unsigned> Waits;
std::vector<unsigned> WaitTimes;
std::vector<int> EventsSet;

// 0x102 (a time-out) stands for a second lobby asked for meanwhile, as
// the chat sink would (JoinLobbyNow).
unsigned On_Wait(void * const *, unsigned count, unsigned milliseconds)
{
	if (Waits.empty() || count != 18) {
		return 0; // the abort ends any runaway case
	}
	unsigned const result = Waits.front();
	Waits.pop_front();
	WaitTimes.push_back(milliseconds);
	if (result == 0x102) {
		WOL::JoinLobbyNow = 1;
	}
	return result;
}

bool On_Reset(void *)
{
	return true;
}

bool On_Set(void * event)
{
	for (int i = 0; i < 18; ++i) {
		if (event == &EventMarks[i]) {
			EventsSet.push_back(i);
		}
	}
	return true;
}

void Set_Options(unsigned options)
{
	Platform::Registry_Clear();
	Platform::Registry_Set_Value(Platform::RegistryLocalMachine, "SOFTWARE\\Westwood\\WOLAPI", "Options",
		Platform::RegistryDword, &options, 4);
}

std::vector<void *> Focused;
std::vector<std::pair<void *, unsigned>> Posts;
std::vector<std::u16string> Statuses; // the waiting dialog's texts (0x4B2)
W20wChat::Box Output;

void Stage()
{
	W23dStage::Install();
	Focused.clear();
	Platform::FocusHandler = [](void * window) -> void * {
		Focused.push_back(window);
		return nullptr;
	};
	Platform::DialogItemHandler = [](void *, int id) -> void * {
		return id == 0x53F ? static_cast<void *>(&Output) : W23dStage::Item(id);
	};
	Posts.clear();
	Platform::PostMessageHandler = [](void * window, unsigned message, std::uintptr_t, std::intptr_t) {
		Posts.emplace_back(window, message);
		return 1;
	};
	Statuses.clear();
	W23dStage::Answer = [](void *, unsigned message, std::uintptr_t, std::intptr_t lParam) -> std::intptr_t {
		if (message == 0x4B2) {
			std::u16string text;
			for (auto const * c = reinterpret_cast<WideChar const *>(lParam); c != nullptr && *c != 0; ++c) {
				text.push_back(static_cast<char16_t>(*c));
			}
			Statuses.push_back(text);
		}
		return 0;
	};
	Output.Items.clear();
	WaitTimes.clear();
	EventsSet.clear();
}

void Unstage()
{
	Platform::PostMessageHandler = nullptr;
	W23dStage::Remove();
}

bool Opened_Lobby()
{
	for (W23dStage::Made const & made : W23dStage::Opened) {
		if (made.Template == 0x113) {
			return true;
		}
	}
	return false;
}

bool Was_Destroyed(void * window)
{
	return std::find(W23dStage::Destroyed.begin(), W23dStage::Destroyed.end(), window) != W23dStage::Destroyed.end();
}

bool Was_Focused(void * window)
{
	return std::find(Focused.begin(), Focused.end(), window) != Focused.end();
}

void Fill_Buddies()
{
	WOL::Buddies.Insert(Wstring("pal"), 0);
	WOL::BuddyFinds.Insert(Wstring("pal"), 0);
	WOL::BuddyStates.Insert(Wstring("pal"), 1);
	WOL::BuddyChannels.Insert(Wstring("pal"), WOL::TChannel{});
	WOL::Teams.Insert(Wstring("pal"), 2);
}

void Test_Log_In_Aborted(Chat & chat)
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 4;
	session.unknown_0C = 3;
	session.idxSide = 1;
	session.ScoreSurvivor = 0;
	std::memcpy(session.Scores[0].Name, u"Ace", sizeof(u"Ace"));
	std::strcpy(session.Handle, "ace");
	WOL::ChatMuted = true;
	WOL::GamePhase = 5;
	WOL::PumpHeld = true;
	WOL::BattlesFilled = false;
	WOL::SquadRequests = 4;
	Set_Options(1);
	Stage();
	Waits.assign({0});
	int const answer = WOL::Chat_Lobby_Screen(nullptr, false);
	Check("log-in aborted: -2", answer == -2);
	Check("log-in aborted: ChatMuted and GamePhase cleared", !WOL::ChatMuted && WOL::GamePhase == 0);
	Check("log-in aborted: the tour team sent first", chat.SetTeams == std::vector<int>{1});
	Check("log-in aborted: the battle lists filled", WOL::BattlesFilled && WOL::BattlesB73BD8.Count == 3
		&& WOL::BattlesB76510.Count == 3);
	Check("log-in aborted: the log-in asked for the servers", chat.ServerLists == std::vector<unsigned long>{0x2300});
	Check("log-in aborted: no lobby", !Opened_Lobby() && WOL::SquadRequests == 4 && chat.Squads.empty()
		&& chat.ListAsks.empty());
	Unstage();
	WOL::PumpHeld = false;
	chat.SetTeams.clear();
}

void Test_List_Refused(Chat & chat)
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 4;
	session.unknown_0C = 3;
	session.idxSide = 0;
	WOL::ChatMuted = false;
	Fill_Buddies();
	WOL::ResetWordB77DE0 = 0;
	WOL::ResetWord84A1BC = 0;
	chat.ListAnswer = 1;
	std::memcpy(WOL::ErrorText, u"no lobby", sizeof(u"no lobby"));
	Stage();
	void * const given = &W23dStage::Windows[7];
	int answer = 0;
	{
		W20wChat::Scope boxes;
		W20wChat::Boxes() = {&Output};
		W22wBox::Scope box;
		answer = WOL::Chat_Lobby_Screen(given, false);
		Check("refused: the error text shown", box.Texts() == std::vector<std::u16string>{u"no lobby"});
	}
	Check("refused: 0", answer == 0);
	Check("refused: no dialog made", W23dStage::Opened.empty());
	Check("refused: the squad asked for", WOL::SquadRequests == 5 && WOL::ResetWordB77DE0 == 1
		&& chat.Squads == std::vector<unsigned long>{0});
	Check("refused: the buddy lists emptied and asked for", WOL::Buddies.Count == 0 && WOL::BuddyFinds.Count == 0
		&& WOL::BuddyStates.Count == 0 && WOL::BuddyChannels.Count == 0 && chat.BuddyAsks == 1);
	Check("refused: 0x84A1BC", WOL::ResetWord84A1BC == 0x29);
	Check("refused: only the lobby list asked for", chat.ListAsks == std::vector<std::string>{"0/0"});
	Check("refused: the abort set", EventsSet == std::vector<int>{WOL::EventAbort});
	Check("refused: the tour's teams emptied", WOL::Teams.Count == 0 && chat.SetTeams == std::vector<int>{0});
	Check("refused: ChatMuted left clear", !WOL::ChatMuted);
	Unstage();

	// Not the tour (game kind 4): the next buddy looked for first.
	session.GameMode = 0;
	session.unknown_0C = 4;
	Fill_Buddies();
	chat.ListAsks.clear();
	chat.SetTeams.clear();
	WOL::ErrorText[0] = 0;
	Stage();
	{
		W20wChat::Scope boxes;
		W22wBox::Scope box;
		answer = WOL::Chat_Lobby_Screen(given, false);
		Check("no tour: no error text, none shown", box.Texts().empty());
	}
	Check("no tour: 0", answer == 0);
	Check("no tour: the buddy channel list first", chat.ListAsks == std::vector<std::string>{"41/1", "0/0"});
	Check("no tour: the teams kept, no team sent", WOL::Teams.Count == 1 && chat.SetTeams.empty());
	Unstage();
	WOL::Clear_Table(WOL::Teams);
	chat.ListAnswer = 0;
}

void Lobby_Setup(Chat & chat)
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;
	session.unknown_0C = 1;
	static WOL::TChannel lobbies[1];
	std::strcpy(lobbies[0].name, "Lob_41_0");
	lobbies[0].currentUsers = 3;
	WOL::LobbyChannels.Count = 1;
	WOL::LobbyChannels.Capacity = 1;
	WOL::LobbyChannels.Items = lobbies;
	WOL::LobbyNumber = 0;
	WOL::JoiningChannel = WOL::TChannel{};
	WOL::Channel = WOL::TChannel{};
	WOL::ChannelJoinPending = 0;
	WOL::ChannelListRequests.Clear(); // the sink would take the request off
	WOL::Channels.Count = 0;
	WOL::JoinLobbyNow = 0;
	chat.ListAsks.clear();
	chat.Joins.clear();
	chat.Leaves = 0;
	Stage();
}

void Test_Game_Started(Chat & chat)
{
	Lobby_Setup(chat);
	InitialValues::g_b73ae0 = "Hello\nWorld";
	WOL::unknown_84A210 = 0x200;
	WOL::ResetWordB77DBC = 9;
	WOL::GameStartSent = true;
	std::memcpy(WOL::ErrorText, u"old", sizeof(u"old"));
	Waits.assign({3, 2, 0x102, 7});
	int const fills = Hidden->Fills;
	int const before = static_cast<int>(std::time(nullptr));
	int answer = 0;
	{
		W20wChat::Scope boxes;
		W20wChat::Boxes() = {&Output};
		W22wBox::Scope box;
		answer = WOL::Chat_Lobby_Screen(nullptr, false);
		Check("started: no error shown", box.Texts().empty());
	}
	int const after = static_cast<int>(std::time(nullptr));
	void * const lobby = &W23dStage::Windows[0];
	Check("started: 1, ChatMuted set", answer == 1 && WOL::ChatMuted);
	Check("started: the frame drawn", Hidden->Fills > fills);
	Check("started: 0x113 with Lobby_Proc, then the waiting dialog", W23dStage::Opened.size() == 2
		&& W23dStage::Opened[0].Template == 0x113 && W23dStage::Opened[0].Proc == &WOL::Lobby_Proc
		&& W23dStage::Opened[1].Template == 0xC4);
	Check("started: the message of the day a line at a time", Output.Items.size() == 3
		&& Output.Items[0].Text == u"Hello" && Output.Items[1].Text == u"World");
	Check("started: the message of the day released", InitialValues::g_b73ae0.Length() == 0);
	Check("started: the waiting texts", Statuses == std::vector<std::u16string>{u"login complete", u"requesting",
		u"requesting", u"joining", u"joining"});
	Check("started: the list asked for and the lobby joined once", chat.ListAsks == std::vector<std::string>{"0/0"}
		&& chat.Joins == std::vector<std::string>{"Lob_41_0/zotclot9"});
	Check("started: the waits", WaitTimes == std::vector<unsigned>{100, 100, 20, 20});
	Check("started: 0x593 posted at the join and for the second lobby", Posts.size() == 2
		&& Posts[0] == std::make_pair(lobby, 0x593u) && Posts[1] == std::make_pair(lobby, 0x593u));
	std::vector<W23dStage::Call> const enables = W23dStage::Calls('E');
	std::vector<int> disabled;
	bool allOff = true;
	for (W23dStage::Call const & call : enables) {
		disabled.push_back(static_cast<int>(reinterpret_cast<std::uintptr_t>(call.Window) - 0x10000));
		allOff = allOff && call.WParam == 0;
	}
	Check("started: the eleven buttons disabled", allOff
		&& disabled == std::vector<int>{0x53D, 0x6EE, 0x62D, 0x62B, 0x689, 0x688, 0x7A3, 0x7A6, 0x61F, 0x5C2, 0x686});
	bool shown = false;
	for (W23dStage::Call const & call : W23dStage::Calls('W')) {
		shown = shown || (call.Window == lobby && call.WParam == 1);
	}
	Check("started: the lobby shown and focused", shown && Was_Focused(Game::hWnd) && Was_Focused(lobby)
		&& Was_Focused(W23dStage::Item(0x540)));
	Check("started: the stamps", WOL::ResetWordB77DBC == 0 && WOL::ResetWordB77DB8 >= before
		&& WOL::ResetWordB77DB8 <= after);
	Check("started: 0x84A210's low byte 1", WOL::unknown_84A210 == 0x201);
	Check("started: JoinLobbyNow cleared", WOL::JoinLobbyNow == 0);
	Check("started: the channel left, the start mark and error text cleared", chat.Leaves == 1 && !WOL::GameStartSent
		&& WOL::ErrorText[0] == 0);
	Check("started: every dialog closed", Was_Destroyed(lobby) && Was_Destroyed(&W23dStage::Windows[1])
		&& UI::DialogCount == 0);
	// The dialog's procedure is the real one (wol/lobbyproc.cpp, no seam):
	// WM_SETFOCUS gives the chat box (0x540) the focus.
	Focused.clear();
	Check("started: the real procedure focuses the chat box", W23dStage::Opened[0].Proc(lobby, 0x7, 0, 0) == 0
		&& Focused == std::vector<void *>{W23dStage::Item(0x540)});
	Unstage();
	WOL::ChatMuted = false;
}

void Test_Ended(Chat & chat)
{
	Lobby_Setup(chat);
	std::memcpy(WOL::ErrorText, u"stale", sizeof(u"stale"));
	Waits.assign({3, 2, 15});
	int answer = 0;
	{
		W20wChat::Scope boxes;
		W20wChat::Boxes() = {&Output};
		W22wBox::Scope box;
		answer = WOL::Chat_Lobby_Screen(nullptr, true);
		Check("ended: the error text dropped", box.Texts().empty() && WOL::ErrorText[0] == 0);
	}
	Check("ended: 2, ChatMuted clear", answer == 2 && !WOL::ChatMuted);
	Check("ended: the lobby closed, the channel left", Was_Destroyed(&W23dStage::Windows[0]) && chat.Leaves == 1
		&& UI::DialogCount == 0);
	Check("ended: 0x593 posted once", Posts.size() == 1);
	Unstage();

	// An error at the join: the lobby closed, the error shown.
	Lobby_Setup(chat);
	std::memcpy(WOL::ErrorText, u"join failed", sizeof(u"join failed"));
	Waits.assign({3, 5});
	{
		W20wChat::Scope boxes;
		W20wChat::Boxes() = {&Output};
		W22wBox::Scope box;
		answer = WOL::Chat_Lobby_Screen(nullptr, false);
		Check("join error: the error text shown", box.Texts() == std::vector<std::u16string>{u"join failed"});
	}
	Check("join error: 0", answer == 0 && !WOL::ChatMuted);
	Check("join error: the lobby closed, the channel left, nothing posted", Was_Destroyed(&W23dStage::Windows[0])
		&& chat.Leaves == 1 && Posts.empty() && UI::DialogCount == 0);
	Unstage();
	WOL::ErrorText[0] = 0;
	WOL::LobbyChannels.Count = 0;
	WOL::LobbyChannels.Capacity = 0;
	WOL::LobbyChannels.Items = nullptr;
	WOL::ChannelListRequests.Clear();
}

} // namespace

int main()
{
	// Init_Network writes RA2MD.INI where the test runs: a directory of its own.
	mkdir("w24w_lobbyscreen_flow_test.d", 0755);
	if (chdir("w24w_lobbyscreen_flow_test.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	std::remove("wolinfoMD.ini");
	RulesClass rules;
	RulesClass::Instance = &rules;
	CCINIClass rulesIni;
	rulesIni.WriteString("Countries", "0", "Americans");
	CCINIClass::INI_Rules = &rulesIni;
	static Mode first;
	first.MPModeIndex = 1;
	MPGameModeClass::ModeList()->Clear();
	MPGameModeClass::ModeList()->AddItem(&first);
	std::vector<CellClass *> cells(0x40000, nullptr);
	CellClass ** const savedCells = MapClass::Instance.Cells.Items;
	MapClass::Instance.Cells.Items = cells.data();

	W20wStrings::Scope strings({{"TXT_FETCHING_SERVLIST", u"fetching"}, {"TXT_CANT_CONNECT", u"no connect"},
		{"TXT_CONNECTING_SERVER", u"connecting"}, {"GUI:LoginComplete", u"login complete"},
		{"TXT_REQ_CHANLIST", u"requesting"}, {"TXT_JOINLOB", u"joining"}});
	Frame hidden;
	Hidden = &hidden;
	Frame_Setup(hidden);
	WOL::InternetStarted = true;
	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &EventMarks[i];
	}
	WOL::WaitEventsHandler = &On_Wait;
	WOL::ResetEventHandler = &On_Reset;
	Platform::SetEventHandler = &On_Set;
	{
		Chat chat;
		Test_Log_In_Aborted(chat);
		Test_List_Refused(chat);
		Test_Game_Started(chat);
		Test_Ended(chat);
	}
	WOL::WaitEventsHandler = nullptr;
	WOL::ResetEventHandler = nullptr;
	Platform::SetEventHandler = nullptr;
	WOL::InternetStarted = false;
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	delete WinsockInterfaceClass::Instance;
	WinsockInterfaceClass::Instance = nullptr;
	Platform::Registry_Clear();
	Platform::ClientRectHandler = nullptr;
	DSurface::Hidden = nullptr;
	MapClass::Instance.Cells.Items = savedCells;
	MPGameModeClass::ModeList()->Clear();
	CCINIClass::INI_Rules = nullptr;
	RulesClass::Instance = nullptr;
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.unknown_0C = 0;
	if (chdir("..") != 0) {
		return 1;
	}
	if (failures == 0) {
		std::printf("w24w_lobbyscreen_flow_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
