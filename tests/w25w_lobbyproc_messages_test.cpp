// The chat lobby dialog's procedure (WOL::Lobby_Proc, 0x78AC10, in the
// ledger since wave 25b; wave 25a, fork A) apart from its commands,
// and what only it reaches, on the stage of tests/w25w_lobbyproc_stage.h:
// WM_DESTROY (the timers 0 and 0x55D stopped, the observer mode written),
// WM_SETFOCUS (the chat box), WM_PAINT (validated), WM_ERASEBKGND and
// WM_DRAWITEM (1), WM_SHOWWINDOW and another message (0); the start
// message 0x497 (the observer choices, the buttons' pictures by name, the
// column stops sent and kept, the three lists filled, the chat box focused,
// the timers 0 and 1 set); WM_TIMER 0 and 1 (the games and the lobbies
// asked for with the lobby on top, refused, or not on top), 0x55D (the
// refresh button back) and another; the tooltip request 0x4E9 (none, the
// user list's and the game list's texts, another control's kept); 0x4ED
// (hidden); 0x593 (the lobbies waited for and the games asked for, each
// failure setting the error). The tooltip texts (User_Tooltip_Text: rung
// or unranked, clan or its abbreviation, the locale with the chat object up
// and not 0; the game's: its host's, the ping or unknown, the map's
// description). The options dialog's procedure (Online_Options_Proc,
// 0x78EBC0): its start message (the boxes of the options set), OK (each
// copy cleared and read, ShowAll's not cleared; the block freed), Cancel,
// the lobby music box, the sound controls, 0x4ED, WM_PAINT, WM_DRAWITEM,
// WM_DESTROY (Game::IsActive set). Save_Options (0x77DFD0). Expected
// values by hand from the disassembly (/tmp/w25w_a_lobby.asm).
// VERIFIES 0x78AC10
// VERIFIES 0x78CA00
// VERIFIES 0x78EBC0
// VERIFIES 0x780A90
// VERIFIES 0x781090
// VERIFIES 0x780E30
// VERIFIES 0x77DFD0
#include "w25w_lobbyproc_stage.h"
#include "ini/cciniclass.h"
#include "platform/wintimer.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "ui/pcx.h"
#include "wol/channelusers.h"
#include "wol/chatfilter.h"
#include "wol/dictionaries.h"
#include "wol/sinkservers.h"
#include "wol/wolmain.h"

#include <cstdio>
#include <fstream>
#include <new>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {

using W25wLobby::Check;
using W25wLobby::Sent;

W25wLobby::Chat * TheChat = nullptr;

std::intptr_t Lobby(void * dialog, unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return WOL::Lobby_Proc(dialog, message, wParam, lParam);
}

std::intptr_t Options(void * dialog, unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return WOL::Online_Options_Proc(dialog, message, wParam, lParam);
}

template<class Body>
void Case(Body && body)
{
	void * const dialog = W25wLobby::Stage();
	{
		W20wChat::Scope boxes;
		W20wChat::Boxes() = {&W25wLobby::Output};
		body(dialog);
	}
	W25wLobby::Unstage();
	TheChat->Forget();
}

std::string Read_File(char const * name)
{
	std::ifstream file(name);
	std::stringstream text;
	text << file.rdbuf();
	return text.str();
}

// WM_DRAWITEM: UI::StandardWndProc answers it (1) before the procedure's
// own case; the item drawing (OwnerDraw::DrawItem, its own wave's) is left
// out by asking without the screens, which it tests first.
std::intptr_t Draw_Item(void * dialog, Platform::DialogProc proc)
{
	Surface * const primary = DSurface::Primary;
	DSurface::Primary = nullptr;
	std::intptr_t const answer = proc(dialog, 0x2B, 0, 0);
	DSurface::Primary = primary;
	return answer;
}

bool Shown(void * window, int command)
{
	for (W23dStage::Call const & call : W23dStage::Calls('W')) {
		if (call.Window == window && call.WParam == static_cast<std::uintptr_t>(command)) {
			return true;
		}
	}
	return false;
}

void Test_Simple_Messages()
{
	Case([](void * dialog) {
		Check("set focus: 0", Lobby(dialog, 0x7) == 0);
		Check("set focus: the chat box", W25wLobby::Focused == std::vector<void *>{W23dStage::Item(0x540)});
		Check("paint: 0, validated", Lobby(dialog, 0xF) == 0 && W25wLobby::Validations == 1);
		Check("erase background: 1", Lobby(dialog, 0x14) == 1);
		Check("draw item: 1", Draw_Item(dialog, &WOL::Lobby_Proc) == 1);
		W23dStage::Log.clear();
		Check("show window and another message: 0", Lobby(dialog, 0x18, 1) == 0 && Lobby(dialog, 0x1234) == 0
			&& Lobby(dialog, 0x4E9) == 0);
		Check("show window, another message, no tooltip request: nothing", W23dStage::Log.empty()
			&& W25wLobby::Sets.empty());
		Check("hidden: 0", Lobby(dialog, 0x4ED) == 0);
		Check("hidden: the lobby", Shown(dialog, 0) && W23dStage::Calls('W').size() == 1);
	});
}

void Test_Destroy()
{
	Case([](void * dialog) {
		std::remove("RA2MD.INI");
		Platform::Timer_Set(dialog, 0x55D, 3000);
		int const kills = Platform::Timer_Kills;
		int const count = Unsorted::WSDialogCount;
		Game::ObserverMode = 1;
		Check("destroy: 0", Lobby(dialog, 0x2) == 0);
		Unsorted::WSDialogCount = count;
		Check("destroy: the timers 0 and 0x55D stopped", Platform::Timer_Kills - kills == 2 && !Platform::Timer_Running);
		std::string const ini = Read_File("RA2MD.INI");
		Check("destroy: the observer mode written", ini.find("[MultiPlayer]") != std::string::npos
			&& ini.find("ObserverMode=1") != std::string::npos);
		Game::ObserverMode = 0;
	});
}

char const * const PictureNames[] = {"wodact.pcx", "wouact.pcx", "wouref.pcx", "wodref.pcx", "woluclan.pcx",
	"woldclan.pcx", "wolupriv.pcx", "woldpriv.pcx", "wolurslkob.pcx", "woldrslkob.pcx"};
char PictureMarks[10];

std::intptr_t Picture(int index)
{
	return reinterpret_cast<std::intptr_t>(&PictureMarks[index]);
}

void Test_Start()
{
	// The ten pictures lent, each a mark of its own (never drawn).
	for (int i = 0; i < 10; ++i) {
		PCX::Entry entry;
		entry.Surface = reinterpret_cast<BSurface *>(&PictureMarks[i]);
		PCX::Instance.Pictures.Insert(Wstring(PictureNames[i]), entry);
	}

	Case([](void * dialog) {
		WOL::ChannelKindColumn = 0;
		WOL::ChannelPasswordColumn = 0;
		WOL::ChannelLockColumn = 0;
		WOL::ChannelNameColumn = 0;
		WOL::ChannelPingColumn = 0;
		WOL::QuickLobbyColumn = 0;
		WOL::UserStatusColumn = 0;
		WOL::UserHundredsColumn = 0;
		WOL::UserTensColumn = 0;
		WOL::UserOnesColumn = 0;
		WOL::UserCoopColumn = 0;
		WOL::UserInsigniaColumn = 0;
		WOL::UserNameColumn = 0;
		WOL::UserLadderColumn = 0;
		WOL::UserClanColumn = 0;
		Game::ObserverMode = 1;
		Platform::Timer_Running = false;
		int const sets = Platform::Timer_Sets;
		Check("start: 0", Lobby(dialog, 0x497) == 0);
		Check("start: the observer choice shown", !W25wLobby::Sends(0xF1).empty()
			&& W25wLobby::Sends(0xF1)[0] == Sent{0x760, 1, 0});
		std::vector<Sent> pictures;
		for (W23dStage::Call const & call : W23dStage::Log) {
			int const id = W25wLobby::Id_Of(call.Window);
			if (call.Kind == 'S' && (call.Message == 0x49C || call.Message == 0x4AA)
				&& (id == 0x3ED || id == 0x55D || id == 0x767 || id == 0x768 || id == 0x769)) {
				pictures.push_back(Sent{id, call.Message, call.LParam});
			}
		}
		Check("start: the buttons' pictures, by name", pictures == std::vector<Sent>({
			Sent{0x3ED, 0x49C, Picture(0)}, Sent{0x3ED, 0x4AA, Picture(1)}, Sent{0x55D, 0x49C, Picture(2)},
			Sent{0x55D, 0x4AA, Picture(3)}, Sent{0x769, 0x49C, Picture(4)}, Sent{0x769, 0x4AA, Picture(5)},
			Sent{0x768, 0x49C, Picture(6)}, Sent{0x768, 0x4AA, Picture(7)}, Sent{0x767, 0x49C, Picture(8)},
			Sent{0x767, 0x4AA, Picture(9)}}));
		Check("start: the column stops sent", W25wLobby::Sends(0x4A6) == std::vector<Sent>({
			Sent{0x6EE, 0x93, 0x35}, Sent{0x6EE, 0, 2}, Sent{0x6EE, 0, 0x13}, Sent{0x6EE, 0, 0xC8}, Sent{0x6EE, 0, 0x24},
			Sent{0x53D, 0, 2},
			Sent{0x53E, 0xA2, 0x4E}, Sent{0x53E, 0, 2}, Sent{0x53E, 0, 0xF0}, Sent{0x53E, 0, 0x12}, Sent{0x53E, 0, 0x1A},
			Sent{0x53E, 0, 0x22}, Sent{0x53E, 0, 0x2C}, Sent{0x53E, 0, 0x3D}, Sent{0x53E, 0x46, 0xAA}}));
		Check("start: the columns kept", WOL::ChannelKindColumn == 2 && WOL::ChannelPasswordColumn == 0x13
			&& WOL::ChannelLockColumn == 0x24 && WOL::ChannelNameColumn == 0x35 && WOL::ChannelPingColumn == 0xC8
			&& WOL::QuickLobbyColumn == 2 && WOL::UserStatusColumn == 2 && WOL::UserHundredsColumn == 0x12
			&& WOL::UserTensColumn == 0x1A && WOL::UserOnesColumn == 0x22 && WOL::UserCoopColumn == 0x2C
			&& WOL::UserInsigniaColumn == 0x3D && WOL::UserNameColumn == 0x4E && WOL::UserLadderColumn == 0xF0
			&& WOL::UserClanColumn == 0xAA);
		std::vector<int> filled;
		for (Sent const & sent : W25wLobby::Sends(0x49D)) {
			filled.push_back(sent.Id);
		}
		Check("start: the quick lobbies, the games and the users filled (each list's redraw off, then on)", filled
			== std::vector<int>({0x53D, 0x53D, 0x6EE, 0x6EE, 0x53E, 0x53E}));
		Check("start: the chat box focused", !W25wLobby::Focused.empty()
			&& W25wLobby::Focused.back() == W23dStage::Item(0x540));
		Check("start: the timers 0 (30 s) and 1 (53 s)", Platform::Timer_Sets - sets == 2 && Platform::Timer_Running
			&& Platform::Timer_Window == dialog && Platform::Timer_ID == 1 && Platform::Timer_Delay == 0xCF08);
		Game::ObserverMode = 0;
	});

	for (char const * const name : PictureNames) {
		PCX::Entry out;
		PCX::Instance.Pictures.Remove(Wstring(name), &out);
	}
}

std::intptr_t Nothing_Proc(void *, unsigned, std::uintptr_t, std::intptr_t)
{
	return 0;
}

void Test_Timers()
{
	Case([](void * dialog) {
		WOL::ChannelListRequests.Clear();
		Check("timer 0: 0", Lobby(dialog, 0x113, 0) == 0);
		Check("timer 0, the lobby on top: the games asked for", TheChat->ListAsks
			== std::vector<std::pair<int, int>>{{0x29, 1}} && W25wLobby::Sets.empty());
		WOL::ChannelListRequests.Clear();
		TheChat->ListAsks.clear();
		Check("timer 1: 0", Lobby(dialog, 0x113, 1) == 0);
		Check("timer 1, the lobby on top: the lobbies asked for", TheChat->ListAsks
			== std::vector<std::pair<int, int>>{{0, 0}} && W25wLobby::Sets.empty());
		WOL::ChannelListRequests.Clear();
		TheChat->ListAsks.clear();
		TheChat->ListResult = 1;
		Lobby(dialog, 0x113, 0);
		Check("timer 0 refused: the abort and the error", W25wLobby::Sets == std::vector<int>({0, 5}));
		W25wLobby::Sets.clear();
		Lobby(dialog, 0x113, 1);
		Check("timer 1 refused: the abort and the error", W25wLobby::Sets == std::vector<int>({0, 5})
			&& WOL::ChannelListRequests.Count == 0);
		TheChat->ListResult = 0;
		W25wLobby::Sets.clear();
		TheChat->ListAsks.clear();

		void * const other = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0x114)),
			&Nothing_Proc, 0);
		Lobby(dialog, 0x113, 0);
		Lobby(dialog, 0x113, 1);
		Check("timers 0 and 1 under another dialog: nothing asked", UI::GetTopDialog() == other
			&& TheChat->ListAsks.empty() && W25wLobby::Sets.empty());
		UI::EndDialog(other);

		Platform::Timer_Set(dialog, 0x55D, 3000);
		W23dStage::Log.clear();
		Check("timer 0x55D: 0", Lobby(dialog, 0x113, 0x55D) == 0);
		Check("timer 0x55D: stopped, the refresh button back", !Platform::Timer_Running
			&& W25wLobby::Enables() == std::vector<std::pair<int, int>>{{0x55D, 1}});
		Platform::Timer_Set(dialog, 7, 10);
		W23dStage::Log.clear();
		Check("another timer: 0", Lobby(dialog, 0x113, 7) == 0);
		Check("another timer: nothing", W23dStage::Log.empty() && Platform::Timer_Running
			&& TheChat->ListAsks.empty());
		Platform::Timer_Running = false;
	});
}

std::u16string Text_Of(WideWstring const & text)
{
	return W25wLobby::Wide(text.PeekBuffer());
}

// The users and their records: bob (rung 12, clan "Clan", locale 5), al
// (no rung, the abbreviation "AB", locale 0).
struct People
{
	People()
	{
		WOL::Users.Clear();
		WOL::Users.Insert(W25wLobby::User("Bob", "Clan", "BC"), 0);
		WOL::Users.Insert(W25wLobby::User("Al", "", "AB"), 1);
		WOL::TLadder ladder{};
		ladder.rung = 12;
		WOL::ActiveLadders->Insert(Wstring("bob"), ladder);
		WOL::Locales.Insert(Wstring("bob"), 5);
		WOL::Locales.Insert(Wstring("al"), 0);
	}
	~People()
	{
		WOL::Users.Clear();
		WOL::TLadder ladder{};
		WOL::ActiveLadders->Remove(Wstring("bob"), &ladder);
		int locale = 0;
		WOL::Locales.Remove(Wstring("bob"), &locale);
		WOL::Locales.Remove(Wstring("al"), &locale);
	}
	People(People const &) = delete;
	People & operator=(People const &) = delete;
};

// The games: Bob's (ping 120, the random map), Al's (no ping, no map), Al's
// other (ping 5, a map not in the session's).
void Fill_Games(WOL::TChannel (&games)[3])
{
	for (WOL::TChannel & game : games) {
		game = WOL::TChannel{};
	}
	std::strcpy(games[0].name, "Bob's_game");
	games[0].latency = 120;
	std::strcpy(games[0].exInfo, "1,0,0,0,0,RandMap.Sed");
	std::strcpy(games[1].name, "Al's_game");
	games[1].latency = -1;
	std::strcpy(games[2].name, "Al's");
	games[2].latency = 5;
	std::strcpy(games[2].exInfo, "1,0,0,0,0,x.map");
	WOL::Channels.Count = 3;
	WOL::Channels.Capacity = 3;
	WOL::Channels.Items = games;
}

void Test_Tooltips()
{
	People people;
	static WOL::TChannel games[3];
	Fill_Games(games);
	WOL::TUser bob = WOL::Users.Items[0];
	WOL::TUser al = WOL::Users.Items[1];
	Check("user tip: ranked, clan, locale", Text_Of(WOL::User_Tooltip_Text(&bob)) == u"Bob : Rank 12: Clan : Norway");
	Check("user tip: unranked, the abbreviation, locale 0", Text_Of(WOL::User_Tooltip_Text(&al))
		== u"Al : Unranked: AB");
	WOL::TUser plain = W25wLobby::User("Zed");
	Check("user tip: no record, no clan", Text_Of(WOL::User_Tooltip_Text(&plain)) == u"Zed : Unranked");
	{
		WOL::IChat * const chat = WOL::Chat;
		WOL::Chat = nullptr;
		Check("user tip: no chat object, no locale", Text_Of(WOL::User_Tooltip_Text(&bob)) == u"Bob : Rank 12: Clan");
		WOL::Chat = chat;
	}
	{
		Dictionary<Wstring, WOL::TLadder> * const ladders = WOL::ActiveLadders;
		WOL::ActiveLadders = nullptr;
		Check("user tip: no ladder table, unranked", Text_Of(WOL::User_Tooltip_Text(&bob))
			== u"Bob : Unranked: Clan : Norway");
		WOL::ActiveLadders = ladders;
	}

	Case([](void * dialog) {
		W25wLobby::ItemData[0x53E] = {1, 0, 9};
		W25wLobby::ItemData[0x6EE] = {0, 1, 2, 7};
		OwnerDraw::TooltipTextRequest request;
		auto const ask = [dialog, &request](int id, int value) {
			request.Control = W23dStage::Item(id);
			request.Value = value;
			request.Text = W25wLobby::Wide_Of(u"kept");
			bool const answer = Lobby(dialog, 0x4E9, 0, reinterpret_cast<std::intptr_t>(&request)) == 0;
			return answer ? Text_Of(request.Text) : std::u16string(u"(answer)");
		};
		Check("user list tip: no row", ask(0x53E, -1) == u"users");
		Check("user list tip: al", ask(0x53E, 0) == u"Al : Unranked: AB");
		Check("user list tip: bob", ask(0x53E, 1) == u"Bob : Rank 12: Clan : Norway");
		Check("user list tip: outside Users", ask(0x53E, 2) == u"users" && ask(0x53E, 3) == u"users");
		Check("game list tip: no row", ask(0x6EE, -1) == u"games");
		Check("game list tip: the host's, the ping, the map", ask(0x6EE, 0)
			== u"Bob : Rank 12 : Norway, ping 120, random map");
		Check("game list tip: no ping, no map", ask(0x6EE, 1) == u"Al : Unranked, ping unknown");
		Check("game list tip: a map not in the session's", ask(0x6EE, 2) == u"Al : Unranked, ping 5");
		Check("game list tip: outside Channels", ask(0x6EE, 3) == u"games");
		Check("another control's tip: kept", ask(0x540, 0) == u"kept");
	});
	WOL::Channels.Count = 0;
	WOL::Channels.Capacity = 0;
	WOL::Channels.Items = nullptr;
}

void Test_Other_Lobby()
{
	Case([](void * dialog) {
		WOL::ChannelListRequests.Clear();
		W25wLobby::Waits = {3, 3};
		Check("other lobby: 0", Lobby(dialog, 0x593) == 0);
		Check("other lobby: the lobbies waited for, the games asked for", TheChat->ListAsks
			== std::vector<std::pair<int, int>>({{0, 0}, {0x29, 1}}) && W25wLobby::Sets.empty()
			&& W25wLobby::Waits.empty());
		Check("other lobby: the quick lobby list off, then back", W25wLobby::Enables()
			== std::vector<std::pair<int, int>>({{0x53D, 0}, {0x53D, 1}}));
		auto const again = [](std::deque<unsigned> waits) {
			WOL::ChannelListRequests.Clear();
			TheChat->ListAsks.clear();
			W25wLobby::Sets.clear();
			W25wLobby::Waits = std::move(waits);
		};
		again({5});
		Lobby(dialog, 0x593);
		Check("other lobby: the lobbies failed: the error, the games not asked", W25wLobby::Sets == std::vector<int>{5}
			&& TheChat->ListAsks == std::vector<std::pair<int, int>>{{0, 0}});
		again({3, 0});
		Lobby(dialog, 0x593);
		Check("other lobby: the earlier list failed before the games: the error", W25wLobby::Sets
			== std::vector<int>{5} && TheChat->ListAsks == std::vector<std::pair<int, int>>{{0, 0}});
		again({3, 3});
		TheChat->ListResult = 1;
		Lobby(dialog, 0x593);
		Check("other lobby: the lobbies refused: the abort and the error", W25wLobby::Sets
			== std::vector<int>({0, 5}));
		TheChat->ListResult = 0;
		WOL::ChannelListRequests.Clear();
		W25wLobby::Waits.clear();
	});
}

void Set_Options(int allowPage, int allowFind, int langFilter, int lobbyMusic, int showAll, int asian, int latin,
	bool buddies, bool clan)
{
	WOL::AllowPage = allowPage;
	WOL::AllowFind = allowFind;
	WOL::LangFilter = langFilter;
	WOL::LobbyMusic = lobbyMusic;
	WOL::ShowAll = showAll;
	WOL::DisplayAsian = asian;
	WOL::DisplayLatin = latin;
	WOL::DisplayBuddies = buddies;
	WOL::DisplayClan = clan;
}

void Set_Copies(int value)
{
	WOL::OptionsAllowPage = value;
	WOL::OptionsAllowFind = value;
	WOL::OptionsLangFilter = value;
	WOL::OptionsLobbyMusic = value;
	WOL::OptionsShowAll = value;
	WOL::OptionsDisplayAsian = value;
	WOL::OptionsDisplayLatin = value;
	WOL::OptionsDisplayBuddies = value;
	WOL::OptionsDisplayClan = value;
}

bool Copies_Are(int allowPage, int allowFind, int langFilter, int lobbyMusic, int showAll, int asian, int latin,
	int buddies, int clan)
{
	return WOL::OptionsAllowPage == allowPage && WOL::OptionsAllowFind == allowFind
		&& WOL::OptionsLangFilter == langFilter && WOL::OptionsLobbyMusic == lobbyMusic
		&& WOL::OptionsShowAll == showAll && WOL::OptionsDisplayAsian == asian && WOL::OptionsDisplayLatin == latin
		&& WOL::OptionsDisplayBuddies == buddies && WOL::OptionsDisplayClan == clan;
}

void * Open_Options()
{
	void * const options = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0x2BC)),
		&WOL::Online_Options_Proc, 0);
	W23dStage::Log.clear();
	return options;
}

void Test_Options_Dialog()
{
	W25wLobby::Music music;
	Case([](void * lobby) {
		void * options = Open_Options();
		Set_Options(1, 0, 1, 1, 0, 1, 0, true, true);
		Check("options start: 0", Options(options, 0x497) == 0);
		Check("options start: the boxes of the options set", W25wLobby::Sends(0xF1) == std::vector<Sent>({
			Sent{0x5F5, 1, 0}, Sent{0x5F6, 1, 0}, Sent{0x5F8, 1, 0}, Sent{0x5FA, 1, 0}, Sent{0x774, 1, 0},
			Sent{0x775, 1, 0}}));
		W23dStage::Log.clear();
		Set_Options(0, 1, 0, 0, 1, 0, 1, false, false);
		Options(options, 0x497);
		Check("options start: the others", W25wLobby::Sends(0xF1) == std::vector<Sent>({
			Sent{0x5F7, 1, 0}, Sent{0x5F9, 1, 0}, Sent{0x5FB, 1, 0}}));
		Set_Options(0, 0, 0, 0, 0, 0, 0, false, false);

		Check("options paint: 0, validated", Options(options, 0xF) == 0 && W25wLobby::Validations == 1);
		Check("options draw item: 1", Draw_Item(options, &WOL::Online_Options_Proc) == 1);
		W23dStage::Log.clear();
		Check("options hidden: 0", Options(options, 0x4ED) == 0);
		Check("options hidden", Shown(options, 0));
		W23dStage::Log.clear();
		Check("options: another command or message: 0, nothing", Options(options, 0x111, 0x123) == 0
			&& Options(options, 0x1234) == 0 && W23dStage::Log.empty());

		// The lobby music box: on plays the lobby's music, off queues -3.
		W25wLobby::Checks[0x5F8] = 1;
		W25wLobby::Music::Set(5, 1, 4);
		auto const music = [options](unsigned code) {
			return Options(options, 0x111, 0x5F8 | code << 16, reinterpret_cast<std::intptr_t>(W23dStage::Item(0x5F8)));
		};
		Check("lobby music box: 0", music(0) == 0);
		Check("lobby music box on: stopped, -2 queued", W25wLobby::Music::Is(-1, -1, -2));
		W25wLobby::Music::Set(5, 1, 4);
		W25wLobby::Checks[0x5F8] = 0;
		music(1);
		Check("lobby music box off (notification 1): -3 queued", W25wLobby::Music::Is(5, 1, -3));
		W25wLobby::Music::Set(5, 1, 4);
		W25wLobby::Checks[0x5F8] = 1;
		music(2);
		Check("lobby music box, another notification: nothing", W25wLobby::Music::Is(5, 1, 4));

		// The sound controls: the frame drawn, the dialog (0xD6, cannot be
		// made here) asked for with Game::IsActive cleared, shown again.
		W23dStage::Missing = {0xD6, 0xB8};
		W25wLobby::Templates.clear();
		Game::IsActive = true;
		int const fills = W25wLobby::Hidden().Fills;
		W23dStage::Log.clear();
		Check("sound controls: 0", Options(options, 0x111, 0x63A) == 0);
		Check("sound controls: the frame drawn, dialog 0xD6 asked for, shown again", W25wLobby::Hidden().Fills > fills
			&& W25wLobby::Templates == std::vector<unsigned>{0xD6} && !Game::IsActive && Shown(options, 5));
		W23dStage::Missing.clear();

		// OK: each copy cleared and read, ShowAll's read only (quirk kept),
		// the block freed; without 0x5F5 and 0x5F9 those copies show it.
		W25wLobby::Checks = {{0x5F5, 1}, {0x5F7, 1}, {0x5F6, 0}, {0x5F8, 1}, {0x5F9, 1}, {0x5FA, 1}, {0x5FB, 0},
			{0x774, 1}, {0x775, 0}};
		Platform::DialogItemHandler = [](void *, int id) -> void * {
			return id == 0x5F5 || id == 0x5F9 ? nullptr : W25wLobby::Control(id);
		};
		Set_Copies(7);
		WOL::OptionsBlock = ::operator new(16);
		Check("options OK: 0", Options(options, 0x111, 1) == 0);
		Check("options OK, no 0x5F5 and 0x5F9: AllowPage cleared, ShowAll kept", Copies_Are(0, 1, 0, 1, 7, 1, 0, 1, 0));
		Check("options OK: the block freed, closed with 1", WOL::OptionsBlock == nullptr && UI::DialogResult == 1
			&& UI::GetTopDialog() == lobby);
		Platform::DialogItemHandler = [](void *, int id) { return W25wLobby::Control(id); };
		options = Open_Options();
		Set_Copies(7);
		Options(options, 0x111, 1);
		Check("options OK: every box read", Copies_Are(1, 1, 0, 1, 1, 1, 0, 1, 0));

		// Cancel: the copies kept, the block freed, closed with 2.
		options = Open_Options();
		Set_Copies(7);
		WOL::OptionsBlock = ::operator new(16);
		Check("options Cancel: 0", Options(options, 0x111, 2) == 0);
		Check("options Cancel: the copies kept, the block freed, closed with 2", Copies_Are(7, 7, 7, 7, 7, 7, 7, 7, 7)
			&& WOL::OptionsBlock == nullptr && UI::DialogResult == 2 && UI::GetTopDialog() == lobby);
		Set_Copies(0);

		// WM_DESTROY: Game::IsActive set (quirk kept).
		options = Open_Options();
		int const count = Unsorted::WSDialogCount;
		Game::IsActive = false;
		Check("options destroy: 0", Options(options, 0x2) == 0);
		Unsorted::WSDialogCount = count;
		Check("options destroy: Game::IsActive set", Game::IsActive);
		Game::IsActive = false;
	});
	Set_Options(0, 0, 0, 0, 0, 0, 0, false, false);
}

void Test_Save_Options()
{
	std::remove("RA2MD.INI");
	Set_Options(1, 0, 1, 0, 1, 0, 1, true, false);
	Game::ObserverMode = 1;
	WOL::Save_Options();
	std::string const ini = Read_File("RA2MD.INI");
	Check("save options: the online options", ini.find("[WOnline]") != std::string::npos
		&& ini.find("AllowPage=1") != std::string::npos && ini.find("AllowFind=0") != std::string::npos
		&& ini.find("LangFilter=1") != std::string::npos && ini.find("LobMusic=0") != std::string::npos
		&& ini.find("ShowAll=1") != std::string::npos && ini.find("DisplayAsian=0") != std::string::npos
		&& ini.find("DisplayLatin=1") != std::string::npos && ini.find("DisplayBuddies=yes") != std::string::npos
		&& ini.find("DisplayClan=no") != std::string::npos);
	Check("save options: the observer mode too", ini.find("[MultiPlayer]") != std::string::npos
		&& ini.find("ObserverMode=1") != std::string::npos);
	Game::ObserverMode = 0;
	Set_Options(0, 0, 0, 0, 0, 0, 0, false, false);
}

} // namespace

int main()
{
	std::setvbuf(stdout, nullptr, _IONBF, 0); // the failures shown before any fault
	// The observer mode and the options write RA2MD.INI where the test runs.
	mkdir("w25w_lobbyproc_messages_test.d", 0755);
	if (chdir("w25w_lobbyproc_messages_test.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	W20wStrings::Scope strings({{"TXT_RANK", u"Rank"}, {"TXT_UNRANKED", u"Unranked"}, {"WOL:Locale05", u"Norway"},
		{"STT:LobbyListUsers", u"users"}, {"STT:LobbyListGames", u"games"}, {"MSG:PingInfo", u"ping %d"},
		{"TXT_UNKNOWN_PING", u"ping unknown"}, {"TXT_RANDOM_MAP_DESCRIPTION", u"random map"},
		{"TXT_REQ_CHANLIST", u"requesting"}});
	W25wLobby::World world;
	W25wLobby::Chat chat;
	TheChat = &chat;
	Test_Simple_Messages();
	Test_Destroy();
	Test_Start();
	Test_Timers();
	Test_Tooltips();
	Test_Other_Lobby();
	Test_Options_Dialog();
	Test_Save_Options();
	TheChat = nullptr;
	if (chdir("..") != 0) {
		return 1;
	}
	if (W25wLobby::Failures == 0) {
		std::printf("w25w_lobbyproc_messages_test: all passed\n");
	}
	return W25wLobby::Failures == 0 ? 0 : 1;
}
