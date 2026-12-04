// The chat lobby dialog's procedure (WOL::Lobby_Proc, 0x78AC10, in the
// ledger since wave 25b; wave 25a, fork A): its WM_COMMAND branches,
// on the stage of tests/w25w_lobbyproc_stage.h. The action button 0x3ED
// (outside a channel, an empty line, to the channel, to the selected
// users); the quick lobby list 0x53D (another lobby asked for only on a
// click of a lobby that is neither the one the player is in nor the one
// being joined); the chat box 0x540 (another notification only reads the
// box; the page command with a name, a long name, none, no message; the
// reply command long and short, without a message, without a pager; the
// buddy and clan filters toggled and told; the online command; a line
// outside a channel, to the channel, to the selected users); 0x547, 0x5C0
// and 0x686 end the lobby and 0x689 too with the session's 5 and 4; the
// refresh button 0x55D (off, its 3 s timer, the games asked for; a refusal
// sets the abort and error events); the find page 0x5C2 (dialog 0xCF with
// Find_Page_Proc, input locked while it runs, then the scenario's lock);
// the squad message 0x608; the options 0x61F (OK takes the dialog's
// answers and writes them, Cancel keeps the options; both apply them); the
// create button 0x62B (the controls off around Create_Game, the creation
// dialog 0xC3 cancelled); the join button 0x62D and the game list 0x6EE
// (no game, an index outside Channels, a full game reported once, a game
// joined: the join button's copy gives the controls back before it leaves
// for the game, the double click's after; a join refused); the observer
// choices 0x75F and 0x760; the sort headers 0x765 to 0x76C; the browser
// pages 0x688, 0x7A3 and 0x7A6; another command. Expected values by hand
// from the disassembly (/tmp/w25w_a_lobby.asm).
// VERIFIES 0x78AC10
// VERIFIES 0x78CA00
#include "w25w_lobbyproc_stage.h"
#include "game/buildinfo.h"
#include "ini/cciniclass.h"
#include "map/mapclass.h"
#include "platform/wintimer.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "wol/channelusers.h"
#include "wol/chatfilter.h"
#include "wol/eventsinks.h"
#include "wol/setupprocs.h"
#include "wol/sinkjoin.h"
#include "wol/wolmain.h"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {

using W25wLobby::Check;
using W25wLobby::Output;

int const PrivateColor = 0xFF8080;
int const PrivateActionColor = 0xFF00FF;
int const ActionColor = 0x3050FF;
int const ChatColor = 0x40FFFF;

W25wLobby::Chat * TheChat = nullptr;

std::intptr_t Command(void * dialog, int id, unsigned code = 0)
{
	return WOL::Lobby_Proc(dialog, 0x111, static_cast<std::uintptr_t>(id) | static_cast<std::uintptr_t>(code) << 16,
		reinterpret_cast<std::intptr_t>(W23dStage::Item(id)));
}

// The last line of the chat output and its colour.
bool Last_Line(char16_t const * text, int color)
{
	return !Output.Items.empty() && Output.Items.back().Text == text && Output.Items.back().Color == color;
}

template<class Body>
void Case(Body && body)
{
	void * const dialog = W25wLobby::Stage();
	{
		W20wChat::Scope boxes;
		W20wChat::Boxes() = {&Output};
		body(dialog);
	}
	W25wLobby::Unstage();
	TheChat->Forget();
}

// The seven controls the lobby turns off around a join or a game made.
std::vector<std::pair<int, int>> Seven(int enable)
{
	return {{0x689, enable}, {0x688, enable}, {0x7A3, enable}, {0x7A6, enable}, {0x61F, enable}, {0x5C2, enable},
		{0x686, enable}};
}

std::vector<std::pair<int, int>> Join_Enables(int last)
{
	std::vector<std::pair<int, int>> expected{{0x62B, 0}, {0x62D, 0}};
	for (auto const & pair : Seven(0)) {
		expected.push_back(pair);
	}
	expected.emplace_back(0x62B, 1);
	for (auto const & pair : Seven(1)) {
		expected.push_back(pair);
	}
	expected.emplace_back(0x62D, last);
	return expected;
}

// The users: bob (index 0) and al.
void Fill_Users()
{
	WOL::Users.Clear();
	WOL::Users.Insert(W25wLobby::User("bob"), 0);
	WOL::Users.Insert(W25wLobby::User("al"), 1);
}

void Test_Action()
{
	Case([](void * dialog) {
		WOL::Channel.name[0] = 0;
		W25wLobby::EditText = u"waves";
		Check("action: 0", Command(dialog, 0x3ED) == 0);
		Check("action outside a channel: the box emptied, focused and repainted", W25wLobby::EditText.empty()
			&& W25wLobby::Focused == std::vector<void *>{W23dStage::Item(0x540)}
			&& W25wLobby::Calls_To('I', 0x540).size() == 1 && W25wLobby::Calls_To('I', 0x540)[0].WParam == 0);
		Check("action outside a channel: TXT_NOT_IN_CHAN", Output.Items.size() == 1 && Last_Line(u"not in channel", -1)
			&& TheChat->PublicActions.empty());
		std::strcpy(WOL::Channel.name, "Lob_41_0");
		Command(dialog, 0x3ED);
		Check("action: an empty line: TXT_ENTER_MESSAGE", Last_Line(u"enter a message", -1)
			&& TheChat->PublicActions.empty());
		W25wLobby::EditText = u"waves";
		Command(dialog, 0x3ED);
		Check("action: to the channel", TheChat->PublicActions == std::vector<std::u16string>{u"waves"}
			&& Last_Line(u"ace waves", ActionColor));
		Fill_Users();
		W25wLobby::Selected = {1};
		W25wLobby::EditText = u"bows";
		Command(dialog, 0x3ED);
		Check("action: to the selected users", TheChat->PrivateActions.size() == 1
			&& TheChat->PrivateActions[0].Users == std::vector<std::string>{"al"}
			&& TheChat->PrivateActions[0].Text == u"bows" && Last_Line(u"ace bows", PrivateActionColor));
		WOL::Users.Clear();
	});
}

void Test_Lobby_List()
{
	static WOL::TChannel lobbies[3];
	std::strcpy(lobbies[0].name, "Lob_41_0"); // the one the player is in
	std::strcpy(lobbies[1].name, "Lob_41_3");
	std::strcpy(lobbies[2].name, "Lob_41_5"); // the one being joined
	WOL::LobbyChannels.Count = 3;
	WOL::LobbyChannels.Capacity = 3;
	WOL::LobbyChannels.Items = lobbies;
	WOL::JoiningChannel = WOL::TChannel{};
	std::strcpy(WOL::JoiningChannel.name, "Lob_41_5");
	Case([](void * dialog) {
		WOL::JoinLobbyNow = 0;
		WOL::LobbyNumber = 0;
		auto const nothing = [] {
			return WOL::JoinLobbyNow == 0 && WOL::LobbyNumber == 0 && W25wLobby::Sets.empty();
		};
		Check("lobby list: 0", Command(dialog, 0x53D, 1) == 0);
		Check("lobby list: no selection, nothing", nothing());
		W25wLobby::Selection[0x53D] = 0;
		W25wLobby::ItemData[0x53D] = {1};
		Command(dialog, 0x53D, 2);
		Check("lobby list: a double click, nothing", nothing());
		for (std::intptr_t const data : {-1, -2, 3, 0, 2}) {
			W25wLobby::ItemData[0x53D] = {data};
			Command(dialog, 0x53D, 1);
		}
		Check("lobby list: no lobby, outside the list, this lobby, the one joined: nothing", nothing());
		W25wLobby::ItemData[0x53D] = {1};
		W23dStage::Log.clear();
		Command(dialog, 0x53D, 1);
		Check("lobby list: another lobby asked for", WOL::JoinLobbyNow == 1 && WOL::LobbyNumber == 3
			&& W25wLobby::Sets == std::vector<int>{9});
		Check("lobby list: the list's selection and data asked", W25wLobby::Sends(0x188).size() == 1
			&& W25wLobby::Sends(0x199).size() == 1);
	});
	WOL::JoinLobbyNow = 0;
	WOL::LobbyNumber = 0;
	WOL::LobbyChannels.Count = 0;
	WOL::LobbyChannels.Capacity = 0;
	WOL::LobbyChannels.Items = nullptr;
	WOL::JoiningChannel = WOL::TChannel{};
}

void Enter(void * dialog, char16_t const * line)
{
	W25wLobby::EditText = line;
	Command(dialog, 0x540, 0x501);
}

void Test_Chat_Box()
{
	Case([](void * dialog) {
		W25wLobby::EditText = u"hello";
		Check("chat box: another notification 0", Command(dialog, 0x540, 0x300) == 0);
		Check("chat box: another notification: the box read, nothing more", W25wLobby::EditText == u"hello"
			&& Output.Items.empty() && TheChat->PublicSays.empty() && W25wLobby::Sends(0x0E).size() == 1);
		Enter(dialog, u"");
		Check("chat box: an empty line: the box emptied, nothing more", Output.Items.empty()
			&& W25wLobby::Sends(0x4B2).size() == 1 && W25wLobby::Sends(0x4B2)[0].Id == 0x540);

		Enter(dialog, u"/page bob hi there");
		Check("page: sent and shown", TheChat->Pages.size() == 1 && TheChat->Pages[0].first == "bob"
			&& TheChat->Pages[0].second == u"hi there" && Last_Line(u"[ace > bob] hi there", PrivateColor)
			&& W25wLobby::EditText.empty());
		Enter(dialog, u"/page abcdefghijkl hi");
		Check("page: an eleventh character: TXT_NAME_TOO_LONG", Last_Line(u"too long", -1) && TheChat->Pages.size() == 1);
		Enter(dialog, u"/page   ");
		Check("page: no name: TXT_NO_NAME_SPECIFIED", Last_Line(u"no name", -1));
		Enter(dialog, u"/PAGE bob ");
		Check("page: no message: TXT_CANT_SEND_BLANK_PAGE", Last_Line(u"blank page", -1) && TheChat->Pages.size() == 1);
		std::size_t const lines = Output.Items.size();

		std::strcpy(WOL::LastPagerName, "pal");
		Enter(dialog, u"/r  hey");
		Check("reply: the short command", TheChat->Pages.size() == 2 && TheChat->Pages[1].first == "pal"
			&& TheChat->Pages[1].second == u"hey" && Last_Line(u"[ace > pal] hey", PrivateColor));
		Enter(dialog, u"/reply you");
		Check("reply: the long command", Last_Line(u"[ace > pal] you", PrivateColor));
		Enter(dialog, u"/r");
		Check("reply: no message: TXT_CANT_SEND_BLANK_PAGE", Last_Line(u"blank page", -1)
			&& Output.Items.size() == lines + 3);
		WOL::LastPagerName[0] = 0;
		Enter(dialog, u"/r hey");
		Check("reply: no pager: only TXT_NO_ONE_WHOM_TO_REPLY", Last_Line(u"no pager", -1)
			&& Output.Items.size() == lines + 4 && TheChat->Pages.size() == 3);

		WOL::DisplayBuddies = false;
		Enter(dialog, u"/buddies");
		Check("buddy filter: on", WOL::DisplayBuddies && Last_Line(u"buddies on", ActionColor));
		Enter(dialog, u"/BUDDIES now");
		Check("buddy filter: off (any case)", !WOL::DisplayBuddies && Last_Line(u"buddies off", ActionColor));
		WOL::DisplayClan = false;
		Enter(dialog, u"/clan");
		Check("clan filter: on", WOL::DisplayClan && Last_Line(u"clan on", ActionColor));
		Enter(dialog, u"/Clan");
		Check("clan filter: off", !WOL::DisplayClan && Last_Line(u"clan off", ActionColor));
		std::size_t const shown = Output.Items.size();
		Enter(dialog, u"/find bob");
		Check("online command: the find asked, nothing shown", TheChat->Finds == std::vector<std::string>{"bob"}
			&& Output.Items.size() == shown && TheChat->PublicSays.empty());

		WOL::Channel.name[0] = 0;
		Enter(dialog, u"hello");
		Check("chat outside a channel: TXT_NOT_IN_CHAN", Last_Line(u"not in channel", -1) && TheChat->PublicSays.empty());
		std::strcpy(WOL::Channel.name, "Lob_41_0");
		Enter(dialog, u"hello");
		Check("chat: to the channel", TheChat->PublicSays == std::vector<std::u16string>{u"hello"}
			&& Last_Line(u"[ace] hello", ChatColor));
		Fill_Users();
		W25wLobby::Selected = {0, 1};
		Enter(dialog, u"psst");
		Check("chat: to the selected users", TheChat->PrivateSays.size() == 1
			&& TheChat->PrivateSays[0].Users == std::vector<std::string>({"bob", "al"})
			&& TheChat->PrivateSays[0].Text == u"psst" && Last_Line(u"[ace] psst", PrivateColor));
		WOL::Users.Clear();
	});
}

void Test_Ends()
{
	Case([](void * dialog) {
		SessionClass & session = SessionClass::Instance;
		session.unknown_0C = 1;
		session.unknown_10 = 1;
		Check("end: 0", Command(dialog, 0x547) == 0 && Command(dialog, 0x5C0) == 0 && Command(dialog, 0x686) == 0);
		Check("end: 0x547, 0x5C0, 0x686 set EventExit", W25wLobby::Sets == std::vector<int>({6, 6, 6})
			&& session.unknown_0C == 1 && session.unknown_10 == 1);
		Command(dialog, 0x689);
		Check("end: 0x689 the online menu's kind 5 and screen 4, EventExit", session.unknown_0C == 5
			&& session.unknown_10 == 4 && W25wLobby::Sets == std::vector<int>({6, 6, 6, 6}));
		session.unknown_0C = 0;
		session.unknown_10 = 0;
	});
}

void Test_Refresh()
{
	Case([](void * dialog) {
		WOL::ChannelListRequests.Clear();
		Platform::Timer_Running = false;
		Check("refresh: 0", Command(dialog, 0x55D) == 0);
		Check("refresh: the button off", W25wLobby::Enables() == std::vector<std::pair<int, int>>{{0x55D, 0}});
		Check("refresh: its timer, 3 s", Platform::Timer_Running && Platform::Timer_Window == dialog
			&& Platform::Timer_ID == 0x55D && Platform::Timer_Delay == 3000);
		Check("refresh: the games asked for, the request kept", TheChat->ListAsks
			== std::vector<std::pair<int, int>>{{0x29, 1}} && WOL::ChannelListRequests.Count == 1
			&& WOL::ChannelListRequests.Items[0] == 0x29 && W25wLobby::Sets.empty());
		WOL::ChannelListRequests.Clear();
		TheChat->ListResult = 1;
		Command(dialog, 0x55D);
		Check("refresh refused: the abort and the error", W25wLobby::Sets == std::vector<int>({0, 5})
			&& WOL::ChannelListRequests.Count == 0);
		TheChat->ListResult = 0;
		// A request outstanding whose wait fails: the error only, nothing asked.
		W25wLobby::Sets.clear();
		TheChat->ListAsks.clear();
		WOL::ChannelListRequests.Insert(0, 0);
		W25wLobby::Waits = {5};
		Command(dialog, 0x55D);
		Check("refresh, the earlier list failed: the error", W25wLobby::Sets == std::vector<int>{5}
			&& TheChat->ListAsks.empty());
		WOL::ChannelListRequests.Clear();
	});
}

void Test_Find_Page(ScenarioClass & scenario)
{
	Case([&scenario](void * dialog) {
		scenario.UserInputLocked = false;
		Unsorted::UserInputLocked = false;
		bool lockedMeanwhile = false;
		void * page = nullptr;
		W25wLobby::OnFront = [&](void * window) {
			page = window;
			lockedMeanwhile = Unsorted::UserInputLocked;
			UI::CloseDialog(window, 2); // the player leaves the page at once
		};
		int const rounds = W23dStage::Rounds;
		Check("find page: 0", Command(dialog, 0x5C2) == 0);
		Check("find page: dialog 0xCF with Find_Page_Proc", W23dStage::Opened.back().Template == 0xCF
			&& W23dStage::Opened.back().Proc == &WOL::Find_Page_Proc && page == W23dStage::Top());
		Check("find page: input locked while it runs, then the scenario's", lockedMeanwhile
			&& !Unsorted::UserInputLocked);
		bool shown = false;
		for (W23dStage::Call const & call : W23dStage::Calls('W')) {
			shown = shown || (call.Window == page && call.WParam == 1);
		}
		Check("find page: shown, closed", shown && UI::GetTopDialog() == dialog);
		Check("find page: the input manager's pumps before and after", W23dStage::Rounds - rounds == 4);
	});
}

void Test_Squad()
{
	Case([](void * dialog) {
		WOL::PlayerSquadID = 0;
		W25wLobby::EditText = u"attack";
		Check("squad: 0", Command(dialog, 0x608) == 0);
		Check("squad: none: TXT_NOSQUAD, the box emptied and focused", Last_Line(u"no squad", -1)
			&& W25wLobby::EditText.empty() && W25wLobby::Focused == std::vector<void *>{W23dStage::Item(0x540)}
			&& TheChat->PrivateSays.empty());
		WOL::PlayerSquadID = 7;
		W25wLobby::EditText = u"attack";
		Command(dialog, 0x608);
		Check("squad: sent privately to the user 0", TheChat->PrivateSays.size() == 1
			&& TheChat->PrivateSays[0].Users == std::vector<std::string>{"0"}
			&& TheChat->PrivateSays[0].Text == u"attack" && Output.Items.size() == 1);
		WOL::PlayerSquadID = 0;
	});
}

std::string Read_File(char const * name)
{
	std::ifstream file(name);
	std::stringstream text;
	text << file.rdbuf();
	return text.str();
}

void Set_Options(int value)
{
	WOL::AllowPage = value;
	WOL::AllowFind = value;
	WOL::LangFilter = value;
	WOL::LobbyMusic = value;
	WOL::ShowAll = value;
	WOL::DisplayAsian = value;
	WOL::DisplayLatin = value;
	WOL::DisplayBuddies = value != 0;
	WOL::DisplayClan = value != 0;
}

void Test_Options()
{
	W25wLobby::Music music;
	Case([](void * dialog) {
		Set_Options(0);
		W25wLobby::Music::Set(5, 1, 4);
		std::remove("RA2MD.INI");
		W25wLobby::Checks = {{0x5F5, 1}, {0x5F7, 0}, {0x5F6, 1}, {0x5F8, 0}, {0x5F9, 1}, {0x5FA, 0}, {0x5FB, 1},
			{0x774, 1}, {0x775, 0}};
		void * options = nullptr;
		W25wLobby::OnFront = [&options](void * window) {
			options = window;
			W23dStage::Press(1); // OK at once
		};
		int const fills = W25wLobby::Hidden().Fills;
		Check("options: 0", Command(dialog, 0x61F) == 0);
		Check("options: dialog 0x2BC with Online_Options_Proc", W23dStage::Opened.back().Template == 0x2BC
			&& W23dStage::Opened.back().Proc == &WOL::Online_Options_Proc && options != nullptr);
		Check("options: the frame drawn", W25wLobby::Hidden().Fills > fills);
		Check("options OK: the answers taken", WOL::AllowPage == 1 && WOL::AllowFind == 0 && WOL::LangFilter == 1
			&& WOL::LobbyMusic == 0 && WOL::ShowAll == 1 && WOL::DisplayAsian == 0 && WOL::DisplayLatin == 1
			&& WOL::DisplayBuddies && !WOL::DisplayClan);
		std::string const ini = Read_File("RA2MD.INI");
		Check("options OK: written", ini.find("[WOnline]") != std::string::npos
			&& ini.find("AllowPage=1") != std::string::npos && ini.find("AllowFind=0") != std::string::npos
			&& ini.find("LangFilter=1") != std::string::npos && ini.find("LobMusic=0") != std::string::npos
			&& ini.find("ShowAll=1") != std::string::npos && ini.find("DisplayAsian=0") != std::string::npos
			&& ini.find("DisplayLatin=1") != std::string::npos && ini.find("DisplayBuddies=yes") != std::string::npos
			&& ini.find("DisplayClan=no") != std::string::npos);
		Check("options: applied (the chat told, no lobby music: -3 queued)", TheChat->LangFilters == std::vector<int>{1}
			&& TheChat->FindPages == std::vector<std::pair<int, int>>{{0, 1}} && W25wLobby::Music::Is(5, 1, -3));
		bool shown = false;
		for (W23dStage::Call const & call : W23dStage::Calls('W')) {
			shown = shown || (call.Window == dialog && call.WParam == 5);
		}
		bool repainted = false;
		for (W23dStage::Call const & call : W23dStage::Calls('I')) {
			repainted = repainted || call.Window == dialog;
		}
		Check("options: the lobby repainted, shown, the chat box focused", shown && repainted
			&& W25wLobby::Focused.back() == W23dStage::Item(0x540));

		// Cancel: the options kept (the file not written), applied again.
		std::remove("RA2MD.INI");
		TheChat->Forget();
		W25wLobby::Checks.clear();
		W25wLobby::OnFront = [](void *) { W23dStage::Press(2); };
		WOL::LobbyMusic = 1;
		W25wLobby::Music::Set(5, 1, 4);
		Command(dialog, 0x61F);
		Check("options cancelled: kept", WOL::AllowPage == 1 && WOL::LangFilter == 1 && WOL::LobbyMusic == 1
			&& WOL::ShowAll == 1 && WOL::DisplayBuddies && Read_File("RA2MD.INI").empty());
		Check("options cancelled: applied (lobby music: stopped, -2 queued)", TheChat->LangFilters == std::vector<int>{1}
			&& W25wLobby::Music::Is(-1, -1, -2));
	});
	Set_Options(0);
}

using CreateHandler = decltype(Platform::CreateDialogIndirectHandler);
CreateHandler StageCreate = nullptr;

void Test_Create()
{
	SessionClass::Instance.unknown_0C = 0; // not a match: the creation dialog
	Case([](void * dialog) {
		// The creation dialog's control kept as its value, as its procedure's
		// WM_INITDIALOG does (the stage sends no WM_INITDIALOG).
		StageCreate = Platform::CreateDialogIndirectHandler;
		Platform::CreateDialogIndirectHandler = [](void * instance, void const * dialogTemplate, void * parent,
													Platform::DialogProc proc, std::intptr_t param) -> void * {
			void * const window = StageCreate(instance, dialogTemplate, parent, proc, param);
			if (reinterpret_cast<std::uintptr_t>(dialogTemplate) == 0xC3 && param != 0) {
				Platform::Set_Window_Long(window, 8, *reinterpret_cast<std::intptr_t const *>(param + 4));
			}
			return window;
		};
		bool cancelled = false;
		W23dStage::OnPump = [&cancelled](int) {
			if (!cancelled && W23dStage::Opened.back().Template == 0xC3) {
				cancelled = true;
				W23dStage::Press(2); // the player cancels
			}
		};
		WOL::GameStartSent = true;
		Check("create: 0", Command(dialog, 0x62B) == 0);
		Check("create: dialog 0xC3 with Create_Game_Proc, cancelled", cancelled
			&& W23dStage::Opened.back().Proc == &WOL::Create_Game_Proc && !WOL::GameStartSent);
		std::vector<std::pair<int, int>> expected{{0x62B, 0}, {0x62D, 0}};
		for (auto const & pair : Seven(0)) {
			expected.push_back(pair);
		}
		expected.emplace_back(0x62B, 1);
		for (auto const & pair : Seven(1)) {
			expected.push_back(pair);
		}
		Check("create: the controls off around it, the join button left off", W25wLobby::Enables() == expected);
		Check("create: the game list's selection cleared", W25wLobby::Sends(0x186) == std::vector<W25wLobby::Sent>{
			W25wLobby::Sent{0x6EE, static_cast<std::uintptr_t>(-1), 0}});
		Check("create: no game, the chat box focused", W25wLobby::Focused.back() == W23dStage::Item(0x540));
		Platform::CreateDialogIndirectHandler = StageCreate;
	});
}

// The games: "ace's_game" (0) with seats and the right build, "full_game"
// (1) full.
void Fill_Games(WOL::TChannel (&games)[2])
{
	games[0] = WOL::TChannel{};
	games[1] = WOL::TChannel{};
	char info[41];
	std::snprintf(info, sizeof info, "%d,0,0,0,0,x.map", BuildInfo::Number_Value());
	std::strcpy(games[0].name, "ace's_game");
	std::strcpy(games[0].exInfo, info);
	games[0].currentUsers = 1;
	games[0].maxUsers = 4;
	std::strcpy(games[1].name, "full_game");
	std::strcpy(games[1].exInfo, info);
	games[1].currentUsers = 4;
	games[1].maxUsers = 4;
	WOL::Channels.Count = 2;
	WOL::Channels.Capacity = 2;
	WOL::Channels.Items = games;
	WOL::ArtCRC = 0;
	WOL::AICRC = 0;
	WOL::RulesCRC = 0;
}

bool Left_For_Game(void * dialog)
{
	for (W23dStage::Call const & call : W23dStage::Calls('W')) {
		if (call.Window == dialog && call.WParam == 0) {
			return true;
		}
	}
	return false;
}

// The place of the lobby's hiding (ShowWindow 0) among the logged calls
// against the last EnableWindow's.
bool Hidden_After_Enables(void * dialog)
{
	std::size_t hidden = 0;
	std::size_t enabled = 0;
	for (std::size_t i = 0; i < W23dStage::Log.size(); ++i) {
		W23dStage::Call const & call = W23dStage::Log[i];
		if (call.Kind == 'W' && call.Window == dialog && call.WParam == 0) {
			hidden = i;
		}
		if (call.Kind == 'E' && W25wLobby::Id_Of(call.Window) == 0x686 && call.WParam == 1) {
			enabled = i;
		}
	}
	return hidden > enabled;
}

void Test_Join_Button()
{
	static WOL::TChannel games[2];
	Fill_Games(games);
	Game::ObserverMode = 0;
	SessionClass::Instance.unknown_0C = 0;
	Case([](void * dialog) {
		WOL::JoinButtonGameIndex = -1;
		Check("join: 0", Command(dialog, 0x62D) == 0);
		Check("join: no game: the button off", W25wLobby::Enables() == std::vector<std::pair<int, int>>{{0x62D, 0}}
			&& WOL::JoinButtonGameIndex == -1 && W25wLobby::Focused.back() == W23dStage::Item(0x540));
		W25wLobby::Selection[0x6EE] = 0;
		W25wLobby::ItemData[0x6EE] = {5};
		W23dStage::Log.clear();
		Command(dialog, 0x62D);
		Check("join: outside Channels: off, the index kept", W25wLobby::Enables()
			== std::vector<std::pair<int, int>>{{0x62D, 0}} && WOL::JoinButtonGameIndex == 5);
		W25wLobby::ItemData[0x6EE] = {1};
		W23dStage::Log.clear();
		Command(dialog, 0x62D);
		Check("join: a full game: reported, off", Last_Line(u"full", -1) && W25wLobby::Enables()
			== std::vector<std::pair<int, int>>{{0x62D, 0}} && WOL::JoinButtonGameIndex == 1);
		std::size_t const lines = Output.Items.size();
		Command(dialog, 0x62D);
		Check("join: the same full game again: not reported", Output.Items.size() == lines);

		// Joined (the channel being joined is the game: Join_Channel 0).
		WOL::JoiningChannel = WOL::TChannel{};
		std::strcpy(WOL::JoiningChannel.name, "ace's_game");
		W25wLobby::ItemData[0x6EE] = {0};
		W23dStage::Log.clear();
		int const fills = W25wLobby::Hidden().Fills;
		Command(dialog, 0x62D);
		Check("join: the controls off and back, the button on", W25wLobby::Enables() == Join_Enables(1)
			&& WOL::JoinButtonGameIndex == 0);
		Check("join: the game list's selection cleared", W25wLobby::Sends(0x186) == std::vector<W25wLobby::Sent>{
			W25wLobby::Sent{0x6EE, static_cast<std::uintptr_t>(-1), 0}});
		Check("join: joined: the lobby hidden after the controls came back", Left_For_Game(dialog)
			&& Hidden_After_Enables(dialog) && W25wLobby::Hidden().Fills > fills);
		Check("join: the chat box focused last", W25wLobby::Focused.back() == W23dStage::Item(0x540));

		// Refused (the chat object answers the join with an error).
		WOL::JoiningChannel = WOL::TChannel{};
		TheChat->JoinAnswer = 1;
		W23dStage::Log.clear();
		Command(dialog, 0x62D);
		Check("join refused: asked, the lobby kept", TheChat->Joins == std::vector<std::string>{"ace's_game"}
			&& !Left_For_Game(dialog) && W25wLobby::Enables() == Join_Enables(1));
		TheChat->JoinAnswer = 0;
		WOL::AwaitedAnswers = 0;
	});
	WOL::JoiningChannel = WOL::TChannel{};
}

void Test_Game_List()
{
	static WOL::TChannel games[2];
	Fill_Games(games);
	Game::ObserverMode = 0;
	Case([](void * dialog) {
		WOL::GameListIndex = 9;
		WOL::ChannelListRefreshed = false;
		Check("game list: another notification 0", Command(dialog, 0x6EE, 0) == 0);
		Check("game list: another notification: nothing", W23dStage::Log.empty() && WOL::GameListIndex == 9);
		Command(dialog, 0x6EE, 1);
		Check("game list: no selection: -1, the join button off", WOL::GameListIndex == -1
			&& W25wLobby::Enables() == std::vector<std::pair<int, int>>{{0x62D, 0}});
		W25wLobby::Selection[0x6EE] = 0;
		W25wLobby::ItemData[0x6EE] = {7};
		std::strcpy(WOL::SelectedGameName, "old");
		Command(dialog, 0x6EE, 1);
		Check("game list: outside Channels: the name cleared, the index kept", WOL::SelectedGameName[0] == 0
			&& WOL::GameListIndex == 7);
		W25wLobby::ItemData[0x6EE] = {0};
		W23dStage::Log.clear();
		Command(dialog, 0x6EE, 1);
		Check("game list: a game: its name, the join button on", std::strcmp(WOL::SelectedGameName, "ace's_game") == 0
			&& WOL::GameListIndex == 0 && W25wLobby::Enables() == std::vector<std::pair<int, int>>{{0x62D, 1}});
		W25wLobby::ItemData[0x6EE] = {1};
		W23dStage::Log.clear();
		Command(dialog, 0x6EE, 1);
		Check("game list: another game, full: reported, the button off", Last_Line(u"full", -1)
			&& std::strcmp(WOL::SelectedGameName, "full_game") == 0 && WOL::GameListIndex == 1
			&& W25wLobby::Enables() == std::vector<std::pair<int, int>>{{0x62D, 0}});
		std::size_t lines = Output.Items.size();
		Command(dialog, 0x6EE, 1);
		Check("game list: the same game: not reported", Output.Items.size() == lines);
		WOL::GameListIndex = -1;
		Command(dialog, 0x6EE, 1);
		Check("game list: no game before: the name forgotten, reported", Output.Items.size() == lines + 1);
		lines = Output.Items.size();
		Command(dialog, 0x6EE, 2);
		Check("game list: a double click on a full game: reported, nothing joined", Output.Items.size() == lines + 1
			&& !Left_For_Game(dialog));

		// A double click on a game that can be joined: joined, the lobby
		// hidden before the controls come back.
		WOL::JoiningChannel = WOL::TChannel{};
		std::strcpy(WOL::JoiningChannel.name, "ace's_game");
		W25wLobby::ItemData[0x6EE] = {0};
		W23dStage::Log.clear();
		Command(dialog, 0x6EE, 2);
		Check("game list: a double click: joined, the controls off and back", W25wLobby::Enables() == Join_Enables(1)
			&& Left_For_Game(dialog) && !Hidden_After_Enables(dialog) && WOL::GameListIndex == 0);
		WOL::JoiningChannel = WOL::TChannel{};

		// The list refreshed: without a selection the index is kept and the
		// mark cleared; with one the index is taken and the mark kept.
		WOL::ChannelListRefreshed = true;
		WOL::GameListIndex = 4;
		W25wLobby::Selection.erase(0x6EE);
		Command(dialog, 0x6EE, 1);
		Check("game list refreshed, no selection: kept, the mark cleared", WOL::GameListIndex == 4
			&& !WOL::ChannelListRefreshed);
		WOL::ChannelListRefreshed = true;
		W25wLobby::Selection[0x6EE] = 0;
		Command(dialog, 0x6EE, 1);
		Check("game list refreshed, a selection: taken, the mark kept", WOL::GameListIndex == 0
			&& WOL::ChannelListRefreshed);
		WOL::ChannelListRefreshed = false;
	});
	WOL::Channels.Count = 0;
	WOL::Channels.Capacity = 0;
	WOL::Channels.Items = nullptr;
	WOL::GameListIndex = -1;
	WOL::JoinButtonGameIndex = -1;
	WOL::SelectedGameName[0] = 0;
}

void Test_Observer()
{
	Case([](void * dialog) {
		W25wLobby::Checks[0x760] = 1;
		Check("observer: 0", Command(dialog, 0x760) == 0);
		Check("observer: 0x760 checked: observe", Game::ObserverMode == 1);
		Check("observer: the choice shown again", !W25wLobby::Sends(0xF1).empty()
			&& W25wLobby::Sends(0xF1).back() == W25wLobby::Sent{0x760, 1, 0});
		Command(dialog, 0x75F);
		Check("observer: 0x75F, 0x760 checked: join", Game::ObserverMode == 0);
		W25wLobby::Checks[0x760] = 0;
		Command(dialog, 0x75F);
		Check("observer: 0x75F, 0x760 clear: observe", Game::ObserverMode == 1);
		Command(dialog, 0x760);
		Check("observer: 0x760 clear: join", Game::ObserverMode == 0);
		// Without the check box: unchecked.
		Platform::DialogItemHandler = [](void *, int id) -> void * {
			return id == 0x760 ? nullptr : W25wLobby::Control(id);
		};
		W25wLobby::Checks[0x760] = 1;
		Command(dialog, 0x75F);
		Check("observer: no 0x760, 0x75F: observe", Game::ObserverMode == 1);
		Command(dialog, 0x760);
		Check("observer: no 0x760, 0x760: join", Game::ObserverMode == 0);
	});
	Game::ObserverMode = 0;
}

void Test_Sorts()
{
	Case([](void * dialog) {
		struct Step
		{
			int Id;
			int From;
			int To;
		};
		Step const steps[] = {
			{0x765, 0, 1}, {0x765, 1, 0}, {0x765, 5, 0},
			{0x766, 0xE, 0xF}, {0x766, 0xF, 0xE}, {0x766, 3, 0xE},
			{0x767, 6, 7}, {0x767, 7, 4}, {0x767, 4, 5}, {0x767, 5, 6}, {0x767, 2, 6},
			{0x768, 2, 3}, {0x768, 3, 2}, {0x768, 0, 2},
			{0x769, 0xC, 8}, {0x769, 0xD, 8}, {0x769, 8, 0xA}, {0x769, 9, 0xA}, {0x769, 0xA, 0xC}, {0x769, 1, 0xC},
		};
		bool all = true;
		for (Step const & step : steps) {
			WOL::ChannelSortMode = step.From;
			W23dStage::Log.clear();
			bool const answer = Command(dialog, step.Id) == 0;
			bool refreshed = false;
			for (W23dStage::Call const & call : W23dStage::Log) {
				refreshed = refreshed || W25wLobby::Id_Of(call.Window) == 0x6EE;
			}
			if (!answer || WOL::ChannelSortMode != step.To || !refreshed) {
				std::printf("  game sort 0x%X from %d: %d\n", step.Id, step.From, WOL::ChannelSortMode);
				all = false;
			}
		}
		Check("game sorts: the modes stepped, the game list shown again", all);
		WOL::ChannelSortMode = 0;

		Fill_Users();
		auto const order = [] {
			std::vector<std::string> names;
			for (int i = 0; i < WOL::Users.Count; ++i) {
				names.emplace_back(WOL::Users.Items[i].name);
			}
			return names;
		};
		WOL::UserSortMode = 0;
		Check("user sort: 0", Command(dialog, 0x76A) == 0);
		Check("user sort by name: 0 -> 1, descending", WOL::UserSortMode == 1
			&& order() == std::vector<std::string>({"bob", "al"}));
		Command(dialog, 0x76A);
		Check("user sort by name: 1 -> 0, ascending", WOL::UserSortMode == 0
			&& order() == std::vector<std::string>({"al", "bob"}));
		WOL::UserSortMode = 3;
		Command(dialog, 0x76A);
		Check("user sort by name: else -> 0", WOL::UserSortMode == 0);
		W23dStage::Log.clear();
		WOL::UserSortMode = 2;
		Command(dialog, 0x76B);
		Check("user sort by rung: 2 -> 3", WOL::UserSortMode == 3);
		Command(dialog, 0x76B);
		Check("user sort by rung: 3 -> 2", WOL::UserSortMode == 2);
		WOL::UserSortMode = 5;
		Command(dialog, 0x76B);
		Check("user sort by rung: else -> 2", WOL::UserSortMode == 2);
		WOL::UserSortMode = 4;
		Command(dialog, 0x76C);
		Check("user sort by clan: 4 -> 5", WOL::UserSortMode == 5);
		Command(dialog, 0x76C);
		Check("user sort by clan: 5 -> 4", WOL::UserSortMode == 4);
		WOL::UserSortMode = 1;
		Command(dialog, 0x76C);
		Check("user sort by clan: else -> 4", WOL::UserSortMode == 4);
		bool listed = false;
		for (W23dStage::Call const & call : W23dStage::Log) {
			listed = listed || W25wLobby::Id_Of(call.Window) == 0x53E;
		}
		Check("user sorts: the user list shown again", listed);
		WOL::UserSortMode = 0;
		WOL::Users.Clear();
	});
}

void Test_Browser_And_Others()
{
	Case([](void * dialog) {
		W23dStage::Missing = {0x131}; // the browser dialog cannot be made
		for (int const id : {0x688, 0x7A3, 0x7A6}) {
			W25wLobby::Templates.clear();
			W25wLobby::Focused.clear();
			Check("browser page: 0", Command(dialog, id) == 0);
			Check("browser page: the browser dialog asked for, the chat box focused", W25wLobby::Templates
				== std::vector<unsigned>{0x131} && W25wLobby::Focused == std::vector<void *>{W23dStage::Item(0x540)});
		}
		W23dStage::Log.clear();
		Check("another command: 0, nothing", Command(dialog, 0x123) == 0 && Command(dialog, 0x5C3) == 0
			&& Command(dialog, 0x76D) == 0 && W23dStage::Log.empty() && W25wLobby::Sets.empty());
	});
}

} // namespace

int main()
{
	std::setvbuf(stdout, nullptr, _IONBF, 0); // the failures shown before any fault
	// The options and the observer mode write RA2MD.INI where the test runs.
	mkdir("w25w_lobbyproc_commands_test.d", 0755);
	if (chdir("w25w_lobbyproc_commands_test.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	W20wStrings::Scope strings({{"TXT_NOT_IN_CHAN", u"not in channel"}, {"TXT_ENTER_MESSAGE", u"enter a message"},
		{"TXT_PAGE_COMMAND", u"/page"}, {"TXT_NAME_TOO_LONG", u"too long"}, {"TXT_NO_NAME_SPECIFIED", u"no name"},
		{"TXT_CANT_SEND_BLANK_PAGE", u"blank page"}, {"TXT_REPLY_COMMAND", u"/reply"},
		{"TXT_REPLY_COMMAND_SHORT", u"/r"}, {"TXT_NO_ONE_WHOM_TO_REPLY", u"no pager"},
		{"TXT_BUDDY_FILTER", u"/buddies"}, {"TXT_BUDDY_FILTER_ON", u"buddies on"},
		{"TXT_BUDDY_FITER_OFF", u"buddies off"}, {"TXT_CLAN_FILTER", u"/clan"}, {"TXT_CLAN_FILTER_ON", u"clan on"},
		{"TXT_CLAN_FILTER_OFF", u"clan off"}, {"TXT_ONLINE_COMMAND", u"/find"}, {"TXT_NO_NAME", u"find whom"},
		{"TXT_NOSQUAD", u"no squad"}, {"WOL:GameFull", u"full"}, {"TXT_MISMATCH", u"mismatch"},
		{"TXT_JOINLOB", u"joining"}, {"TXT_REQ_CHANLIST", u"requesting"}});
	W25wLobby::World world;
	W25wLobby::Chat chat;
	TheChat = &chat;
	Test_Action();
	Test_Lobby_List();
	Test_Chat_Box();
	Test_Ends();
	Test_Refresh();
	Test_Find_Page(world.Scenario);
	Test_Squad();
	Test_Options();
	Test_Create();
	Test_Join_Button();
	Test_Game_List();
	Test_Observer();
	Test_Sorts();
	Test_Browser_And_Others();
	TheChat = nullptr;
	if (chdir("..") != 0) {
		return 1;
	}
	if (W25wLobby::Failures == 0) {
		std::printf("w25w_lobbyproc_commands_test: all passed\n");
	}
	return W25wLobby::Failures == 0 ? 0 : 1;
}
