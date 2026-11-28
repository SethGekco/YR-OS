// The chat sink's server, update, connection and channel lists (wave
// 24w): OnServerList (failure: the abort event and TXT_NO_SERV_LIST; the
// chat servers kept and the product's second one chosen, the ladder, two
// game-result, watchdog and mangler hosts read, the servers given the nick
// and password, event 1), OnUpdateList (failure or no list: abort),
// OnConnection's refusals (the text, the abort event, waiting again),
// OnChannelList (muted: nothing; a game list keeps the old pings in the
// records handed in, puts the names in the locale queries and the unranked
// ones in one ladder and high-score batch; the ping answer sets the listed
// channel's ping; a lobby list fills LobbyChannels and the quick lobby
// list of dialog 0x113, its timer killed and button enabled). The sink is
// W20wSinks's, its slots called by their qualified names. Expected values
// by hand from the disassembly. Not covered: a successful login (the
// pending local-address and picture seams) and an update download.
// VERIFIES 0x7A41C0
// VERIFIES 0x7A4C10
// VERIFIES 0x7A5290
// VERIFIES 0x7AA870
// VERIFIES 0x7806C0
#include "game/initialvalues.h"
#include "platform/window.h"
#include "platform/wintimer.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/netshare.h"
#include "ui/ui.h"
#include "w20w_sinks.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w23d_stage.h"
#include "winsock/firewallhelperclass.h"
#include "wol/channellist.h"
#include "wol/channelusers.h"
#include "wol/dictionaries.h"
#include "wol/eventsinks.h"
#include "wol/flowinit.h"
#include "wol/ladders.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"
#include "wol/sinkservers.h"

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

char EventMarks[18];
std::vector<int> Sets;

std::u16string Wide(WideChar const * text)
{
	std::u16string out;
	while (text != nullptr && *text != 0) {
		out.push_back(static_cast<char16_t>(*text++));
	}
	return out;
}

WOL::TServer Server(char const * label, char const * name, char const * data)
{
	WOL::TServer server;
	std::strcpy(server.connlabel, label);
	std::strcpy(server.name, name);
	std::strcpy(server.conndata, data);
	return server;
}

WOL::TChannel Channel_Of(char const * name, int type, int latency, int users = 0)
{
	WOL::TChannel channel;
	std::strcpy(channel.name, name);
	channel.type = type;
	channel.latency = latency;
	channel.currentUsers = users;
	return channel;
}

template<class T>
std::vector<T> Linked(std::vector<T> records)
{
	for (std::size_t i = 0; i + 1 < records.size(); ++i) {
		records[i].next = &records[i + 1];
	}
	return records;
}

std::vector<std::string> Names_Of(WOL::List<Wstring> const & list)
{
	std::vector<std::string> names;
	for (int i = 0; i < list.Count; ++i) {
		names.emplace_back(list.Items[i].PeekBuffer());
	}
	return names;
}

std::intptr_t Quiet_Proc(void *, unsigned, std::uintptr_t, std::intptr_t)
{
	return 0;
}

// The quick lobby list box: its rows' data, the cells given and the row
// selected.
struct ListBox
{
	std::vector<std::intptr_t> Data;
	std::vector<std::string> Names;
	std::vector<std::pair<std::uintptr_t, std::u16string>> Cells;
	std::vector<std::uintptr_t> Selected;
};
ListBox Box;

std::intptr_t List_Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (window != W23dStage::Item(0x53D)) {
		return 0;
	}
	switch (message) {
	case 0x18E: // the top row
	case 0x4C5: // a text looked for
		return -1;
	case 0x18B:
		return static_cast<std::intptr_t>(Box.Data.size());
	case 0x182:
		Box.Data.erase(Box.Data.begin() + static_cast<std::ptrdiff_t>(wParam));
		Box.Names.erase(Box.Names.begin() + static_cast<std::ptrdiff_t>(wParam));
		return 0;
	case 0x199:
		return Box.Data[wParam];
	case 0x4C7: {
		std::size_t const row = wParam < Box.Data.size() ? wParam : Box.Data.size();
		Box.Data.insert(Box.Data.begin() + static_cast<std::ptrdiff_t>(row), -1);
		Box.Names.insert(Box.Names.begin() + static_cast<std::ptrdiff_t>(row), reinterpret_cast<char const *>(lParam));
		return static_cast<std::intptr_t>(row);
	}
	case 0x19A:
		Box.Data[wParam] = lParam;
		return 0;
	case 0x4A8:
		Box.Cells.emplace_back(wParam, Wide(reinterpret_cast<NetShare::ListCell const *>(lParam)->Label.PeekBuffer()));
		return 0;
	case 0x186:
		Box.Selected.push_back(wParam);
		return 0;
	default:
		return 0;
	}
}

} // namespace

int main()
{
	W20wStrings::Scope strings({{"TXT_NO_SERV_LIST", u"no list"}, {"TXT_DETECTING_FIREWALL_SETTINGS", u"detecting"},
		{"TXT_BADPASS", u"bad password"}, {"TXT_CANT_CONNECT", u"cannot connect"}, {"TXT_BANNED", u"banned"}});
	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &EventMarks[i];
	}
	Platform::SetEventHandler = [](void * event) {
		Sets.push_back(static_cast<int>(static_cast<char *>(event) - EventMarks));
		return true;
	};
	InitialValues::g_b73e40 = "me";
	InitialValues::g_b7778c = "secret";
	FirewallHelperClass::Instance.Behavior = 1; // known: no detection
	W21w::NetUtil netUtil;
	WOL::NetUtil = &netUtil;
	std::strcpy(WOL::LadderHost, "ladder");
	WOL::LadderPort = 4007;
	auto * const sink = new W20wSinks::ChatSink;

	// OnServerList: a failure.
	Sets.clear();
	Check("servers failure: 0", sink->WOL::CChatEventSink::OnServerList(-1, nullptr) == 0);
	Check("servers failure: abort", Sets == std::vector<int>{WOL::EventAbort});
	Check("servers failure: text", Wide(WOL::ErrorText) == u"no list");

	// The list.
	std::string const sku = std::to_string(WOL::ProductSKU & 0xFF);
	std::vector<WOL::TServer> servers = Linked<WOL::TServer>({
		Server("IRC", "1,2", "TCP;irc1;6667"),
		Server("IRC", ("5," + sku + ",9").c_str(), "TCP;irc2;6668"),
		Server("IRC", "3:4", "TCP;irc3;6669"),
		Server("LAD", "ladder", "TCP;ladhost;3000"),
		Server("GAM", "results", "TCP;g1;10"),
		Server("GAM", "results", "TCP;g2;11"),
		Server("GAM", "results", "TCP;g3;12"),
		Server("WDT", "watch", "TCP;wdt;13"),
		Server("mgl", "mangler", "TCP;m1;14"),
		Server("MGL", "mangler", "TCP;m2;15"),
	});
	WOL::Servers.Clear();
	WOL::ManglerCount = 7;
	Sets.clear();
	Check("servers: 0", sink->WOL::CChatEventSink::OnServerList(0, servers.data()) == 0);
	Check("servers: three chat servers", WOL::Servers.Count == 3 && std::strcmp(WOL::Servers.Items[1].conndata,
		"TCP;irc2;6668") == 0);
	Check("servers: the product's server chosen", WOL::ServerIndex == 1 && WOL::ServerIndex2 == 1);
	Check("servers: nick and password", std::strcmp(WOL::Servers.Items[2].login, "me") == 0
		&& std::strcmp(WOL::Servers.Items[2].password, "secret") == 0);
	Check("servers: ladder host", std::strcmp(WOL::LadderHost, "ladhost") == 0 && WOL::LadderPort == 3000);
	Check("servers: game results", std::strcmp(WOL::GameresHost, "g1") == 0 && WOL::GameresPort == 10
		&& std::strcmp(WOL::AltGameresHost, "g2") == 0 && WOL::AltGameresPort == 11
		&& std::strcmp(WOL::ServerRecordA.conndata, "TCP;g2;11") == 0);
	Check("servers: watchdog", std::strcmp(WOL::WDTHost, "wdt") == 0 && WOL::WDTPort == 13
		&& std::strcmp(WOL::ServerRecordB.conndata, "TCP;wdt;13") == 0);
	Check("servers: manglers", WOL::ManglerCount == 2 && std::strcmp(WOL::ManglerHosts[0], "m1") == 0
		&& WOL::ManglerPorts[0] == 14 && std::strcmp(WOL::ManglerHosts[1], "m2") == 0 && WOL::ManglerPorts[1] == 15
		&& WOL::ManglerHosts[2][0] == 0);
	Check("servers: a mangler chosen", WOL::CurrentMangler == 0 || WOL::CurrentMangler == 1);
	Check("servers: event 1", Sets == std::vector<int>{1});
	std::strcpy(WOL::LadderHost, "ladder");
	WOL::LadderPort = 4007;

	// OnUpdateList: a failure and no list abort.
	Sets.clear();
	WOL::ChatHeld = 0;
	WOL::TUpdate update{};
	Check("updates failure: 0", sink->WOL::CChatEventSink::OnUpdateList(-1, &update) == 0);
	Check("updates none: 0", sink->WOL::CChatEventSink::OnUpdateList(0, nullptr) == 0);
	Check("updates: aborted twice, nothing held", Sets == std::vector<int>{WOL::EventAbort, WOL::EventAbort}
		&& WOL::ChatHeld == 0);

	// OnConnection: refusals.
	Sets.clear();
	WOL::AwaitingConnection = false;
	Check("bad password: 0", sink->WOL::CChatEventSink::OnConnection(static_cast<int>(0x80040065u), nullptr) == 0);
	Check("bad password: told", Wide(WOL::ErrorText) == u"bad password" && WOL::AwaitingConnection
		&& WOL::LoginResult == static_cast<int>(0x80040065u) && Sets == std::vector<int>{WOL::EventAbort});
	Check("banned: 0", sink->WOL::CChatEventSink::OnConnection(static_cast<int>(0x80040075u), nullptr) == 0);
	Check("banned: told", Wide(WOL::ErrorText) == u"banned");
	Check("other: 0", sink->WOL::CChatEventSink::OnConnection(static_cast<int>(0x80040001u), nullptr) == 0);
	Check("other: told", Wide(WOL::ErrorText) == u"cannot connect" && Sets.size() == 3);

	// OnChannelList: muted, nothing.
	WOL::ActiveLadders = &WOL::Ladders;
	WOL::ChannelListRequests.Clear();
	WOL::ChannelListRequests.Insert(0x29, 0);
	WOL::ChatMuted = true;
	Sets.clear();
	Check("muted: 0", sink->WOL::CChatEventSink::OnChannelList(0, nullptr) == 0);
	Check("muted: nothing", WOL::ChannelListRequests.Count == 1 && Sets.empty());
	WOL::ChatMuted = false;

	// A game list: the old pings restored into the records handed in, the
	// names asked about, the unranked ones in one batch.
	WOL::Channels.Clear();
	WOL::Channels.Insert(Channel_Of("Bob's game", 0x29, 50), 0);
	WOL::Channels.Insert(Channel_Of("old", 0x29, -1), 1);
	WOL::TeamQueries.Clear();
	WOL::LocaleQueries.Clear();
	Wstring cat("cat");
	WOL::Locales.Insert(cat, 3);
	WOL::TLadder rung{};
	Wstring dan("dan");
	WOL::Ladders.Insert(dan, rung);
	netUtil.LadderLists.clear();
	netUtil.Highscores.clear();
	std::vector<WOL::TChannel> games = Linked<WOL::TChannel>({Channel_Of("Bob's game", 0x29, -1),
		Channel_Of("Cat", 0x29, 7), Channel_Of("dan", 0x29, 8)});
	Check("games: 0", sink->WOL::CChatEventSink::OnChannelList(0, games.data()) == 0);
	Check("games: request taken", WOL::ChannelListRequests.Count == 0);
	Check("games: listed", WOL::Channels.Count == 3 && std::strcmp(WOL::Channels.Items[0].name, "Bob's game") == 0);
	Check("games: the list keeps the new ping", WOL::Channels.Items[0].latency == -1 && WOL::Channels.Items[1].latency == 7);
	Check("games: the record handed in gets the old one", games[0].latency == 50);
	Check("games: locale queries", Names_Of(WOL::LocaleQueries) == std::vector<std::string>{"dan", "bob"});
	Check("games: no team queries", WOL::TeamQueries.Count == 0);
	std::string const ladderSku = std::to_string(WOL::ProductSKU & 0xFFFF00);
	Check("games: one batch", netUtil.LadderLists == std::vector<std::string>{"ladder:4007 bob:cat: " + ladderSku + " -1 0 0"}
		&& netUtil.Highscores == std::vector<std::string>{"ladder:4007 bob:cat: " + ladderSku});
	Check("games: event 3", Sets == std::vector<int>{3});

	// The ping answer: the listed channel's ping set, nothing else.
	std::vector<WOL::TChannel> pings = Linked<WOL::TChannel>({Channel_Of("Cat", 0x29, 99), Channel_Of("dan", 0x29, -1)});
	netUtil.LadderLists.clear();
	Sets.clear();
	Check("pings: 0", sink->WOL::CChatEventSink::OnChannelList(0x4013B, pings.data()) == 0);
	Check("pings: set", WOL::Channels.Items[1].latency == 99 && WOL::Channels.Items[2].latency == 8
		&& WOL::Channels.Count == 3);
	Check("pings: no batch, event 3", netUtil.LadderLists.empty() && Sets == std::vector<int>{3});

	// A lobby list: LobbyChannels and the quick lobby list (dialog 0x113).
	W23dStage::Install();
	W23dStage::Answer = &List_Answer;
	void * const lobby = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0x113)), &Quiet_Proc, 0);
	Check("lobby dialog opened", lobby != nullptr && UI::FindDialog(0x113) == lobby);
	static char16_t const alpha[] = u"Alpha";
	static char16_t const beta[] = u"Beta";
	WOL::LobbyNames[0] = reinterpret_cast<WideChar const *>(alpha);
	WOL::LobbyNames[1] = reinterpret_cast<WideChar const *>(beta);
	std::strcpy(WOL::Channel.name, "Lob_41_9");
	WOL::QuickLobbyColumn = 2;
	WOL::LobbyChannels.Clear();
	WOL::LobbyChannels.Insert(Channel_Of("stale", 0, 0), 0);
	WOL::ChannelListRequests.Insert(0, 0);
	std::vector<WOL::TChannel> lobbies = Linked<WOL::TChannel>({Channel_Of("Lob_41_9", 0, 0, 3),
		Channel_Of("Lob_41_0", 0, 0, 5), Channel_Of("chat", 0, 0, 1)});
	int const kills = Platform::Timer_Kills;
	W23dStage::Log.clear();
	Sets.clear();
	Check("lobbies: 0", sink->WOL::CChatEventSink::OnChannelList(0, lobbies.data()) == 0);
	Check("lobbies: listed", WOL::LobbyChannels.Count == 3 && std::strcmp(WOL::LobbyChannels.Items[0].name, "Lob_41_9") == 0
		&& WOL::Channels.Count == 3);
	Check("lobbies: rows by number", Box.Names == std::vector<std::string>{"Lob_41_0", "Lob_41_9"}
		&& Box.Data == std::vector<std::intptr_t>{1, 0});
	Check("lobbies: cells", Box.Cells.size() == 2 && Box.Cells[0].first == 2 && Box.Cells[0].second == u"Beta_2  (3)"
		&& Box.Cells[1].first == 2 && Box.Cells[1].second == u"Alpha  (5)");
	Check("lobbies: the joined lobby selected", Box.Selected == std::vector<std::uintptr_t>{0});
	Check("lobbies: timer killed", Platform::Timer_Kills == kills + 1);
	std::vector<W23dStage::Call> const enabled = W23dStage::Calls('E');
	Check("lobbies: button enabled", enabled.size() == 1 && enabled[0].Window == W23dStage::Item(0x55D)
		&& enabled[0].WParam == 1);
	std::vector<W23dStage::Call> const invalidated = W23dStage::Calls('I');
	Check("lobbies: list invalidated", invalidated.size() == 1 && invalidated[0].Window == W23dStage::Item(0x53D));
	Check("lobbies: event 3", Sets == std::vector<int>{3});
	Check("no stub reached", W20wSinks::Unconverted() == 0);

	// Left as found (the sink is left, as the earlier sink tests leave theirs).
	UI::CloseDialog(lobby, 0);
	W23dStage::Remove();
	WOL::LobbyNames[0] = nullptr;
	WOL::LobbyNames[1] = nullptr;
	WOL::Channel = WOL::TChannel{};
	WOL::Servers.Clear();
	WOL::Channels.Clear();
	WOL::LobbyChannels.Clear();
	WOL::ActiveLadders = nullptr;
	WOL::NetUtil = nullptr;
	Platform::SetEventHandler = nullptr;
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	if (failures == 0) {
		std::printf("w24w_sinkservers: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
