// The chat sink's channel join and what only it calls (wave 23w, WOL
// pass, fork A): the host's pings for the users (only in phase 0; "P",
// the count, ",name,ping" each with the average ping, the last one kept
// when none comes; each row's ping shown), a player's address, firewall
// behaviour and port (hexadecimal, by row name without regard to case,
// nothing with a null field or no row), a tour match's two players and
// random map (the random map made through Generate_Random_Map 0x595FB0,
// converted in wave 23b and run for real: the settings' cached map in
// rmcache\ taken, its picture written to RandMap.img; saved, the session's random
// mission given the hash and description or a new one appended, chosen)
// and OnChannelJoin: 0x8004006C ignored; a failed join in a quick match
// (the closed game dropped from both channel lists, the message to the
// chat output, the events, the joining state cleared); any other error
// with its code; this player joining a quick lobby (the channel kept, the
// lobby's shown name "<lobby> 2", LobbyNumber, the user listed); another
// user joining a quick lobby (his clan, locale, ladder and high score
// asked, queued for a match ping and pinged); a user kicked from a game
// that is starting; and the host seeing a user join his game (the user
// listed by group and name, his seat made with the first free colour, his
// node, the observer slot "O8", the pings). Init_Network-free, but
// MapSeedClass::Save writes RandMap.Sed: the test runs in its own
// directory w23w_sinkjoin.d. The online objects are the recorders of
// w21w_fakes.h, the chat output a stand-in list box of w20w_chatlist.h,
// the strings a table of w20w_strings.h; the sink is W20wSinks's, its
// slot 10 called by its qualified name (the header still stubs it).
// Expected values by hand from the disassembly.
// VERIFIES 0x7A0F40
// VERIFIES 0x7A2230
// VERIFIES 0x7A2330
// VERIFIES 0x7A5890
#include "drawing/drawing.h"
#include "file/rawfileclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ipx/ipxaddressclass.h"
#include "mapseed/mapseedclass.h"
#include "platform/ddraw.h"
#include "platform/window.h"
#include "runtime/dictionary.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "session/multimission.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/netshare.h"
#include "ui/ui.h"
#include "w20w_chatlist.h"
#include "w20w_sinks.h"
#include "w20w_strings.h"
#include "w13s_ddraw.h"
#include "w21w_fakes.h"
#include "w24m_g1_standins.h" // a glyphless game font (FIX ChatTextFontNull)
#include "wol/channelusers.h"
#include "wol/eventsinks.h"
#include "wol/gamestart.h"
#include "wol/ladders.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"
#include "wol/matchrequest.h"
#include "wol/pings.h"
#include "wol/sinkjoin.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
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

char Dialog = 0;
char MatchWait = 0;
W20wChat::Box Output;
char EventMarks[18] = {};
std::vector<void *> SetEvents;

void * Item(void * dialog, int id)
{
	return dialog == &Dialog && id == 0x53F ? &Output : nullptr;
}

bool Event(void * event)
{
	SetEvents.push_back(event);
	return true;
}

bool Was_Set(int index)
{
	return std::find(SetEvents.begin(), SetEvents.end(), &EventMarks[index]) != SetEvents.end();
}

std::vector<std::string> Names(WOL::List<Wstring> const & list)
{
	std::vector<std::string> names;
	for (int i = 0; i < list.Count; ++i) {
		names.emplace_back(list.Items[i].PeekBuffer());
	}
	return names;
}

std::vector<std::string> Users()
{
	std::vector<std::string> names;
	for (int i = 0; i < WOL::Users.Count; ++i) {
		names.emplace_back(WOL::Users.Items[i].name);
	}
	return names;
}

void Set_Users(std::vector<WOL::TUser> const & users)
{
	WOL::Users.Clear();
	for (WOL::TUser const & user : users) {
		WOL::Users.Insert(user, WOL::Users.Count);
	}
}

NodeNameType * Node(char16_t const * name)
{
	auto * const node = new NodeNameType();
	std::memset(static_cast<void *>(node), 0, sizeof *node);
	for (int i = 0; name[i] != 0; ++i) {
		node->Name[i] = name[i];
	}
	return node;
}

WOL::TChannel Channel_Named(int type, char const * name)
{
	WOL::TChannel channel;
	channel.type = type;
	std::strcpy(channel.name, name);
	return channel;
}

bool Has(std::vector<std::string> const & list, std::string const & entry)
{
	return std::find(list.begin(), list.end(), entry) != list.end();
}

void Reset_Rows()
{
	for (NodeNameType *& node : SessionClass::Instance.PlayerRowNodes) {
		node = nullptr;
	}
}

void TestSendPings()
{
	W21w::Chat chat;
	W21w::NetUtil net;
	net.Averages = {{0x0100007F, 50}};
	Set_Users({W21w::User("Alice", 0, 0, 0x0100007F), W21w::User("Bob", 0, 0, 0x0200007F)});
	Reset_Rows();
	SessionClass::Instance.PlayerRowNodes[2] = Node(u"Bob");
	WOL::RowPings[2] = -1;
	WOL::GamePhase = 1;
	WOL::Send_User_Pings();
	Check("pings: phase 1: nothing", chat.PublicOptions.empty() && net.AverageAsks.empty());
	WOL::GamePhase = 0;
	WOL::Send_User_Pings();
	Check("pings: the text, the last ping kept for a user without one",
		chat.PublicOptions == std::vector<std::string>{"P2,Alice,50,Bob,50"}
			&& net.AverageAsks == std::vector<unsigned long>{0x0100007F, 0x0200007F});
	Check("pings: the row's ping shown", WOL::RowPings[2] == 50);
	Reset_Rows();
}

void TestPlayerAddress()
{
	SessionClass & session = SessionClass::Instance;
	Reset_Rows();
	session.PlayerRowNodes[1] = Node(u"Bob");
	if constexpr (!Fixes::Enabled) {
		// The executable reads every row's node (FIX
		// WOLPlayerAddressEmptyRow): the open rows get a node of their own.
		for (NodeNameType *& each : session.PlayerRowNodes) {
			if (each == nullptr) {
				each = Node(u"Open");
			}
		}
	}
	session.PlayerFirewall[1] = 0;
	session.unknown_2FF8[1] = 0;
	WOL::Set_Player_Address("bob", "100007F", "1a", "4E2");
	unsigned char node[6] = {};
	session.unknown_2994[1].GetNode(node);
	Check("address: the row of the name (row 0 empty)", node[0] == 0x7F && node[1] == 0 && node[2] == 0
		&& node[3] == 1 && node[4] == 0 && node[5] == 0 && session.PlayerFirewall[1] == 0x1A
		&& session.unknown_2FF8[1] == 0x4E2);
	WOL::Set_Player_Address("bob", "5", nullptr, "6");
	WOL::Set_Player_Address("carl", "5", "6", "7");
	session.unknown_2994[1].GetNode(node);
	Check("address: a null field or no row: nothing", node[0] == 0x7F && session.PlayerFirewall[1] == 0x1A
		&& session.unknown_2FF8[1] == 0x4E2);
	Reset_Rows();
}

// The random map's pictures: a DirectDraw of our own (the cached map's
// preview surface), a 24-bit PCX of 2 x 2 as the cache file of the
// settings' hash, and the picture file written (RandMap.img) read back.
struct MakingDirectDraw : Platform::IDirectDraw
{
	int CreateSurface(Platform::DDSurfaceDesc * desc, Platform::IDirectDrawSurface ** surface, void *) override
	{
		Made.push_back(std::make_unique<FakeDDSurface>(static_cast<int>(desc->Width), static_cast<int>(desc->Height)));
		*surface = Made.back().get();
		return Platform::DD_OK;
	}

	std::vector<std::unique_ptr<FakeDDSurface>> Made;
};

void Write_Cached_Map(std::string const & name)
{
	std::vector<unsigned char> pcx(128, 0);
	pcx[0] = 10;
	pcx[1] = 5;
	pcx[2] = 1;
	pcx[3] = 8;
	pcx[8] = 1;
	pcx[10] = 1;
	pcx[0x41] = 3;
	pcx[0x42] = 2;
	for (int i = 0; i < 12; ++i) {
		pcx.push_back(static_cast<unsigned char>(0x10 * i));
	}
	RawFileClass file(name.c_str());
	file.Open(FileAccessMode::Write);
	file.WriteBytes(pcx.data(), static_cast<int>(pcx.size()));
	file.Close();
}

// True when RandMap.img is a PCX (ZSoft 10, version 5); the file removed.
bool Took_Picture()
{
	unsigned char header[4] = {};
	std::size_t got = 0;
	if (std::FILE * const file = std::fopen("RandMap.img", "rb")) {
		got = std::fread(header, 1, sizeof header, file);
		std::fclose(file);
		std::remove("RandMap.img");
	}
	return got == 4 && header[0] == 10 && header[1] == 5 && header[2] == 1 && header[3] == 8;
}

void TestTourMatch()
{
	SessionClass & session = SessionClass::Instance;
	Reset_Rows();
	NodeNameType * const ann = Node(u"Ann");
	NodeNameType * const ben = Node(u"Ben");
	session.PlayerRowNodes[0] = ann;
	session.PlayerRowNodes[1] = ben;
	// The game's nodes too (Apply_Player_Options reads the first unchecked).
	NodeNameType::Array.AddItem(ann);
	NodeNameType::Array.AddItem(ben);
	UI::DialogStack[0] = UI::DialogStackEntry{&MatchWait, 0x11F};
	UI::DialogCount = 1;
	MapSeedClass & seed = MapSeedClass::Instance;
	std::memset(seed.DescriptionBuffer, 0, sizeof(seed.DescriptionBuffer));
	seed.DescriptionBuffer[0] = 'R';
	// The cached map of the settings the match makes (four players).
	MakingDirectDraw directDraw;
	Platform::IDirectDraw * const savedDirectDraw = Platform::DirectDraw;
	Platform::DirectDraw = &directDraw;
	bool const savedWindowed = DSurface::WindowedMode;
	DSurface::WindowedMode = true;
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	seed.Preview = nullptr;
	seed.LastSettings = nullptr;
	seed.NumPlayers = 4;
	char * const cacheHash = NetShare::Settings_Hash_Text();
	std::string const cacheName = std::string("rmcache\\") + cacheHash + ".mmp";
	::operator delete(cacheHash);
	Write_Cached_Map(cacheName);
	std::remove("RandMap.img");
	seed.NumPlayers = 2;
	auto * const plain = new MultiMission();
	std::strcpy(plain->FileName, "a.map");
	auto * const randomMap = new MultiMission();
	std::strcpy(randomMap->FileName, "RandMap.Sed");
	session.MultiMission.AddItem(plain);
	session.MultiMission.AddItem(randomMap);
	session.Config.ScenarioIndex = 7;
	// NetShare::Choose_Scenario copies the file name into the scenario
	// unchecked (FIX LobbyScenarioNoInstance): the game's scenario object.
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	WOL::Setup_Tour_Match(":Ann,3,4,0100007F,1A,4E2,Ben,5,6,0200007F,2B,4E3");
	unsigned char node[6] = {};
	session.unknown_2994[1].GetNode(node);
	Check("tour: the players' addresses", session.PlayerFirewall[0] == 0x1A && session.PlayerFirewall[1] == 0x2B
		&& session.unknown_2FF8[0] == 0x4E2 && session.unknown_2FF8[1] == 0x4E3 && node[0] == 0x7F && node[3] == 2);
	Check("tour: the players' countries and colours", ann->GetCountry() == 3 && ann->GetColor() == 4
		&& ben->GetCountry() == 5 && ben->GetColor() == 6);
	// The dialog and the pump are the generator's (not run: the map is
	// cached).
	Check("tour: the cached random map taken, its picture written", Took_Picture() && seed.NumPlayers == 4
		&& seed.Preview == nullptr && access("RandMap.Sed", F_OK) == 0);
	char * const hash = NetShare::Settings_Hash_Text();
	Check("tour: the random mission given the hash and description", session.MultiMission.Count == 2
		&& std::strcmp(randomMap->Digest, hash) == 0 && randomMap->Description[0] == 'R');
	::operator delete(hash);
	Check("tour: the random mission chosen", session.Config.ScenarioIndex == 1
		&& std::strcmp(session.ScenarioFilename, "RandMap.Sed") == 0);

	// No random mission: a new one appended and chosen.
	std::strcpy(randomMap->FileName, "b.map");
	WOL::Setup_Tour_Match(":Ann,3,4,0100007F,1A,4E2,Ben,5,6,0200007F,2B,4E3");
	Check("tour: no random mission: one appended and chosen", session.MultiMission.Count == 3
		&& std::strcmp(session.MultiMission.Items[2]->FileName, "RandMap.Sed") == 0
		&& session.MultiMission.Items[2]->Description[0] == 'R' && session.MultiMission.Items[2]->MinPlayers == 2
		&& session.MultiMission.Items[2]->MaxPlayers == 4 && session.Config.ScenarioIndex == 2
		&& Took_Picture());
	UI::DialogCount = 0;
	ScenarioClass::Instance = savedScenario;
	std::remove(cacheName.c_str());
	Platform::DirectDraw = savedDirectDraw;
	DSurface::WindowedMode = savedWindowed;
	Reset_Rows();
	NetShare::DeleteNodes(NodeNameType::Array);
}

void Prepare()
{
	SetEvents.clear();
	Output.Items.clear();
	std::memset(static_cast<void *>(&WOL::JoiningChannel), 0, sizeof(WOL::JoiningChannel));
	std::memset(static_cast<void *>(&WOL::Channel), 0, sizeof(WOL::Channel));
	WOL::Users.Clear();
}

void TestFailed()
{
	W21w::Chat chat;
	auto * const sink = new W20wSinks::ChatSink();
	SessionClass::Instance.unknown_0C = 1;

	// Ignored.
	Prepare();
	WOL::JoiningChannel = Channel_Named(0x29, "game1");
	Check("join: 0x8004006C ignored", sink->WOL::CChatEventSink::OnChannelJoin(static_cast<int>(0x8004006Cu),
		nullptr, nullptr) == 0 && std::strcmp(WOL::JoiningChannel.name, "game1") == 0 && SetEvents.empty());

	// The game closed, in a quick match.
	WOL::LobbyChannels.Clear();
	WOL::LobbyChannels.Insert(Channel_Named(0x29, "game1"), 0);
	WOL::LobbyChannels.Insert(Channel_Named(0x29, "game2"), 1);
	WOL::Channels.Clear();
	WOL::Channels.Insert(Channel_Named(0x29, "game3"), 0);
	WOL::Channels.Insert(Channel_Named(0x29, "game1"), 1);
	std::strcpy(WOL::Channel.name, "game1");
	WOL::HostingGame = 1;
	WOL::JoinLobbyNow = 0;
	sink->WOL::CChatEventSink::OnChannelJoin(static_cast<int>(0x80040070u), nullptr, nullptr);
	Check("join: closed: dropped from both lists", WOL::LobbyChannels.Count == 1
		&& std::strcmp(WOL::LobbyChannels.Items[0].name, "game2") == 0 && WOL::Channels.Count == 1
		&& std::strcmp(WOL::Channels.Items[0].name, "game3") == 0);
	Check("join: closed: the chat output, the error and join-fail events", Output.Items.size() == 1
		&& Output.Items[0].Text == u"closed" && Output.Items[0].Color == -1 && Was_Set(WOL::EventError)
		&& Was_Set(WOL::EventChannelJoinFail) && !Was_Set(4));
	Check("join: closed: the joining state cleared", WOL::JoinLobbyNow == 1 && WOL::JoiningChannel.type == 0
		&& WOL::JoiningChannel.name[0] == 0 && WOL::HostingGame == 0 && WOL::Channel.name[0] == 0);

	// Another error: its code; a chat channel asked for.
	Prepare();
	WOL::JoiningChannel = Channel_Named(0, "Lob_41_0");
	sink->WOL::CChatEventSink::OnChannelJoin(static_cast<int>(0x80040099u), nullptr, nullptr);
	Check("join: another error: its code, the events", Output.Items.size() == 1
		&& Output.Items[0].Text == u"cannot join -2147221351" && Was_Set(WOL::EventError)
		&& Was_Set(WOL::EventChannelJoinFail) && WOL::JoinLobbyNow == 0);
	SessionClass::Instance.unknown_0C = 0;
}

void TestSelfJoinsLobby()
{
	W21w::Chat chat;
	W21w::NetUtil net;
	auto * const sink = new W20wSinks::ChatSink();
	Prepare();
	WOL::LobbyNames[1] = reinterpret_cast<WideChar const *>(u"East");
	WOL::JoiningChannel = Channel_Named(0, "Lob_41_9");
	int const pending = WOL::ChannelJoinPending;
	WOL::LocaleQueries.Clear();
	WOL::TChannel channel = Channel_Named(0, "Lob_41_9");
	WOL::TUser me = W21w::User("Me", 0x8000, 0, 0x0300007F);
	sink->WOL::CChatEventSink::OnChannelJoin(0, &channel, &me);
	Check("self joins a lobby: the channel kept, the joining one cleared",
		std::strcmp(WOL::Channel.name, "Lob_41_9") == 0 && WOL::JoiningChannel.name[0] == 0
			&& WOL::ChannelJoinPending == pending + 1);
	Check("self joins a lobby: the lobby's shown name", Output.Items.size() == 1
		&& Output.Items[0].Text == u"joined East 2");
	Check("self joins a lobby: LobbyNumber, listed, nothing asked", WOL::LobbyNumber == 9
		&& Users() == std::vector<std::string>{"Me"} && WOL::LocaleQueries.Count == 0 && net.LadderLists.empty()
		&& Was_Set(4));
}

void TestOtherJoinsQuickLobby()
{
	W21w::Chat chat;
	W21w::NetUtil net;
	auto * const sink = new W20wSinks::ChatSink();
	Prepare();
	SessionClass::Instance.unknown_0C = 1;
	WOL::GamePhase = 0;
	WOL::UserSortMode = 1;
	WOL::SquadRequests = 0;
	std::strcpy(WOL::LadderHost, "ladder.host");
	WOL::LadderPort = 4005;
	WOL::LocaleQueries.Clear();
	WOL::LocaleQueries.Insert(Wstring("x"), 0);
	WOL::PingQueue.Clear();
	WOL::PendingPings.Clear();
	Set_Users({W21w::User("Amy", 0, 0, 0x0500000A)});
	WOL::TChannel channel = Channel_Named(0, "Lob_41_0");
	WOL::TUser dave = W21w::User("Dave", 0, 5, 0x0400000A);
	sink->WOL::CChatEventSink::OnChannelJoin(0, &channel, &dave);
	std::string const sku = std::to_string(WOL::ProductSKU & 0xFFFF00u);
	Check("other joins: clan, locale, ladder and high score asked", WOL::SquadRequests == 1
		&& Names(WOL::LocaleQueries) == std::vector<std::string>{"dave", "x"}
		&& net.LadderLists == std::vector<std::string>{"ladder.host:4005 dave " + sku + " -1 0 0"}
		&& net.Highscores == std::vector<std::string>{"ladder.host:4005 dave " + sku});
	Check("other joins: listed by name descending (sort 1)", Users() == std::vector<std::string>{"Dave", "Amy"});
	Check("other joins: queued and pinged", WOL::PingQueue.Count == 0
		&& Names(WOL::PendingPings) == std::vector<std::string>{"Dave"}
		&& net.Pings == std::vector<std::string>{"10.0.0.4/1000"} && Was_Set(4));
	WOL::UserSortMode = 0;
	SessionClass::Instance.unknown_0C = 0;
	WOL::PendingPings.Clear();
}

void TestKicked()
{
	W21w::Chat chat;
	auto * const sink = new W20wSinks::ChatSink();
	Prepare();
	WOL::GameStartSent = true;
	WOL::TChannel channel = Channel_Named(0x29, "game1");
	WOL::TUser kim = W21w::User("Kim");
	sink->WOL::CChatEventSink::OnChannelJoin(0, &channel, &kim);
	Check("a game starting: the user kicked, nothing more", chat.Kicks == std::vector<std::string>{"Kim"}
		&& WOL::Users.Count == 0 && SetEvents.empty());
	WOL::GameStartSent = false;
}

void TestHostSeesJoin()
{
	W21w::Chat chat;
	W21w::NetUtil net;
	net.Averages = {{0x0100007F, 30}, {0x0200007F, 40}};
	auto * const sink = new W20wSinks::ChatSink();
	SessionClass & session = SessionClass::Instance;
	Prepare();
	Reset_Rows();
	NetShare::DeleteNodes(NodeNameType::Array);
	session.MPGameMode = nullptr;
	session.Config.ScenarioIndex = -1; // the channel limit's map: 8 players
	session.ScenarioMaxPlayers = 2;
	session.MPlayerMax = 8;
	NetShare::ObserverRow = -1;
	std::strcpy(session.Handle, "Host");
	for (int i = 0; i < 5; ++i) {
		Game::NetworkText[i] = static_cast<WideChar>("Host"[i]);
	}
	WOL::HostingGame = 1;
	WOL::GamePhase = 0;
	Set_Users({W21w::User("Host", 1, 0, 0x0100007F), W21w::User("zed")});
	std::memset(static_cast<void *>(WOL::GameSeats), 0, sizeof(WOL::GameSeats));
	std::strcpy(WOL::GameSeats[0].Name, "Host");
	WOL::GameSeats[0].Color = 0;
	std::strcpy(WOL::GameSeats[1].Name, "zed");
	WOL::GameSeats[1].Color = 1;
	WOL::TChannel channel = Channel_Named(0x29, "game1");
	WOL::TUser amy = W21w::User("Amy", 0, 0, 0x0200007F);
	sink->WOL::CChatEventSink::OnChannelJoin(0, &channel, &amy);
	Check("host: listed after the operator, before a later name", Users() == std::vector<std::string>{"Host",
		"Amy", "zed"});
	Check("host: the seat made, the first free colour", std::strcmp(WOL::GameSeats[1].Name, "Amy") == 0
		&& WOL::GameSeats[1].Color == 2 && std::strcmp(WOL::GameSeats[2].Name, "zed") == 0
		&& WOL::GameSeats[2].Color == 1);
	bool node = false;
	for (int i = 0; i < NodeNameType::Array.Count; ++i) {
		NodeNameType const * const each = NodeNameType::Array.Items[i];
		if (each->Name[0] == 'A' && each->Name[1] == 'm' && each->Name[2] == 'y' && each->Name[3] == 0) {
			IPXAddressClass address;
			std::memcpy(&address, each->Address, sizeof address);
			unsigned char part[6] = {};
			address.GetNode(part);
			node = each->GetCountry() == -2 && each->SpectatorFlag == 0 && part[0] == 0x7F && part[3] == 2;
		}
	}
	Check("host: the user's node", node);
	Check("host: the observer slot and the pings sent", Has(chat.PublicOptions, "O8")
		&& Has(chat.PublicOptions, "P3,Host,30,Amy,40,zed,40")
		&& net.Pings == std::vector<std::string>{"127.0.0.1/1000", "127.0.0.2/1000", "0.0.0.0/1000"}
		&& Was_Set(4));
	WOL::HostingGame = 0;
	NetShare::DeleteNodes(NodeNameType::Array);
	Reset_Rows();
}

} // namespace

int main()
{
	Check("start: no sort, no clan requests", WOL::UserSortMode == 0 && WOL::SquadRequests == 0);
	// The active ladder table the lists and sinks read unchecked (FIX
	// WOLJoinNoLadders), lent in both builds: an empty one, nobody ranked.
	static Dictionary<Wstring, WOL::TLadder> noLadders(8, &NetShare::HashName);
	WOL::ActiveLadders = &noLadders;
	mkdir("w23w_sinkjoin.d", 0755);
	if (chdir("w23w_sinkjoin.d") != 0) {
		std::printf("FAIL cannot enter w23w_sinkjoin.d\n");
		return 1;
	}
#ifdef _WIN32
	// "rmcache\" names a directory on Windows (on POSIX the backslash is
	// part of one file's name): the game's install has it.
	mkdir("rmcache", 0755);
#endif
	W20wStrings::Scope strings({{"TXT_GAME_CLOSED", u"closed"}, {"TXT_CANT_JOINCHAN", u"cannot join %d"},
		{"TXT_JOINED_S", u"joined %s"}});
	auto * const savedItems = Platform::DialogItemHandler;
	Platform::DialogItemHandler = &Item;
	Platform::SetEventHandler = &Event;
	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &EventMarks[i];
	}
	{
		W20wChat::Scope boxes;
		W20wChat::Boxes() = {&Output};
		UI::TopDialog = &Dialog;
		TestSendPings();
		TestPlayerAddress();
		TestTourMatch();
		TestFailed();
		TestSelfJoinsLobby();
		TestOtherJoinsQuickLobby();
		TestKicked();
		TestHostSeesJoin();
	}
	if (chdir("..") != 0) {
		std::printf("FAIL cannot leave w23w_sinkjoin.d\n");
		return 1;
	}
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	Platform::SetEventHandler = nullptr;
	Platform::DialogItemHandler = savedItems;
	UI::TopDialog = nullptr;
	if (failures != 0) {
		std::printf("%d failed\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
