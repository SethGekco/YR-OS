// The chat sink's user list and private game options (wave 23w, WOL
// pass). OnPrivateGameOptions: nothing while the chat is muted, from a user
// not listed, or ('R') in a game phase or a quick match; 'Z4' keeps the
// port's low word for the user's row (found without regard to case, also in
// a game phase), 'Z3' nothing; 'R' keeps the row's address (not 0),
// firewall and port (a missing field 0) and sets the country, colour (-2
// when taken), start (-2 when taken) and team, the game mode turning a
// country down to the old one or its slot 10 and a team to its slot 11;
// the host moves a user into the observer row (his row opened, the address
// copied, nothing else set), out of it (placed in the open row, the address
// copied, the options then set there), opens the row when there is no open
// observer row, opens the observer slot when the rows are full, and keeps
// his own row 0 when the mode's slot 47 says no; 'P' sends the preview
// (the "Z3" of a firewalled host) with ChatHeld 1 after moving the users
// into the session, only as the flagged host with a picture and
// PreviewReady. OnUserList: nothing while muted, only the batch emptied on
// failure; in a chat channel the list emptied and the users listed by
// name, a clan without abbreviation asked for, a clan ladder asked for
// (product 0x802100), unknown locales queued, users without a ladder
// record batched (21 a request, not from the 100th on, the rest at the
// end); a guest of a game channel seats every user, adds the others' nodes
// (the first one's name the NetworkText) and sends "R" with the profile's
// side and colour (an observer's -3 and -2), the local address, firewall
// and port base to the first user; a game channel without a host makes
// this player leave; a quick lobby whose match cannot be asked for sets
// EventError. The online objects are the recorders of w21w_fakes.h; the
// sink is W20wSinks's, its slots 15 and 21 called by their qualified
// names (the test sink still stubs them). PlayerProfile::Load and
// Init_Network write wolinfoMD.ini and RA2MD.INI: the test runs in its own
// directory w23w_sinkoptions.d. Expected values by hand from the
// disassembly.
// VERIFIES 0x7A8260
// VERIFIES 0x7A7110
#include "game/globals.h"
#include "game/init.h"
#include "game/initialvalues.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/modemlobby.h"
#include "lobby/lobbydecode.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/registry.h"
#include "platform/window.h"
#include "rules/rulesclass.h"
#include "runtime/dictionary.h"
#include "runtime/fixes.h"
#include "scenario/previewclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "w20w_sinks.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "winsock/firewallhelperclass.h"
#include "winsock/winsockinterfaceclass.h"
#include "wol/dictionaries.h"
#include "wol/eventsinks.h"
#include "wol/ladders.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"
#include "wol/sinkjoin.h"
#include "wol/sinkoptions.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>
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

// The chat object, also recording clan asks, private options and ChatHeld
// at each public send.
struct Chat : W21w::Chat
{
	std::vector<unsigned long> Squads;
	std::vector<std::string> Privates; // "user|options"
	std::vector<int> HeldAtPublic;

	long OPENYR_SYSTEM_CALL RequestSquadInfo(unsigned long id) override
	{
		Squads.push_back(id);
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestPrivateGameOptions(WOL::TUser * user, char * options) override
	{
		Privates.push_back(std::string(user->name) + "|" + options);
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestPublicGameOptions(char * options) override
	{
		HeldAtPublic.push_back(WOL::ChatHeld);
		return W21w::Chat::RequestPublicGameOptions(options);
	}
};

// A game mode turning countries 7 and 8 down (slot 7), its slots 10, 11 and
// 47 set by the test.
struct Mode : MPGameModeClass
{
	bool Slot47 = true;
	int Slot10 = 6;
	int Slot11 = 1;
	bool vt_entry_1C(unsigned country) override { return country != 7 && country != 8; }
	int vt_entry_28() override { return Slot10; }
	int vt_entry_2C() override { return Slot11; }
	bool vt_entry_BC() override { return Slot47; }
	int FirstValidMapIndex() override { return 0; }
	void PopulateTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void DrawTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void PopulateTeamDropdownForPlayer(void *, int) override {}
	int RandomHumanCountryIndex() override { return 0; }
	bool StartingPositionsToHouseBaseCells(char) override { return false; }
	bool StartingPositionsToHouseBaseCells2(bool) override { return false; }
	bool AllyTeams() override { return false; }
	void CreateMPTeams(DynamicVectorClass<MPTeam *> *) override {}
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }
};

char Top = 0;     // the top dialog
char ListBox = 0; // its control 0x53E
std::vector<std::pair<void *, unsigned>> Sent;
char EventMarks[18] = {};
std::vector<void *> SetEvents;

void * Item(void * dialog, int id)
{
	return dialog == &Top && id == 0x53E ? &ListBox : nullptr;
}

std::intptr_t Send(void * window, unsigned message, std::uintptr_t, std::intptr_t)
{
	Sent.emplace_back(window, message);
	return 0;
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

NodeNameType * Node(char16_t const * name)
{
	auto * const node = new NodeNameType();
	std::memset(static_cast<void *>(node), 0, sizeof *node);
	for (int i = 0; name[i] != 0; ++i) {
		node->Name[i] = name[i];
	}
	return node;
}

void Set_Users(std::vector<WOL::TUser> const & users)
{
	WOL::Users.Clear();
	for (WOL::TUser const & user : users) {
		WOL::Users.Insert(user, WOL::Users.Count);
	}
}

std::vector<std::string> Users()
{
	std::vector<std::string> names;
	for (int i = 0; i < WOL::Users.Count; ++i) {
		names.emplace_back(WOL::Users.Items[i].name);
	}
	return names;
}

std::vector<std::string> Names(WOL::List<Wstring> const & list)
{
	std::vector<std::string> names;
	for (int i = 0; i < list.Count; ++i) {
		names.emplace_back(list.Items[i].PeekBuffer());
	}
	return names;
}

// The users chained through next.
void Chain(std::vector<WOL::TUser> & users)
{
	for (std::size_t i = 0; i + 1 < users.size(); ++i) {
		users[i].next = &users[i + 1];
	}
	users.back().next = nullptr;
}

std::string Sku()
{
	return std::to_string(WOL::ProductSKU & 0xFFFF00u);
}

NodeNameType * MeNode = nullptr;
NodeNameType * BobNode = nullptr;
NodeNameType Placeholders[7]{};

// The rows: me (colour 4), Bob, an open row, four closed ones and the open
// observer slot (the observer row 7); four rows a game; the users Me (the
// flagged host) and Bob; no game mode; no computer colours or starts.
void Fresh_Rows()
{
	SessionClass & session = SessionClass::Instance;
	NetShare::DeleteNodes(NodeNameType::Array);
	MeNode = Node(u"Me");
	BobNode = Node(u"Bob");
	MeNode->SetColor(4);
	NodeNameType::Array.AddItem(MeNode);
	NodeNameType::Array.AddItem(BobNode);
	session.PlayerRowNodes[0] = MeNode;
	session.PlayerRowNodes[1] = BobNode;
	session.PlayerRowNodes[2] = NetShare::OpenSlot;
	for (int row = 3; row < 7; ++row) {
		session.PlayerRowNodes[row] = NetShare::ClosedSlot;
	}
	session.PlayerRowNodes[7] = NodeNameType::OpenObserverSlot;
	NetShare::ObserverRow = 7;
	session.MPlayerMax = 8;
	session.ScenarioMaxPlayers = 4;
	for (int i = 0; i < 8; ++i) {
		session.Config.AISlots.Colors[i] = -1;
		session.Config.AISlots.Starts[i] = -1;
		session.PlayerFirewall[i] = 0;
		session.unknown_2FF8[i] = 0;
		session.SendPorts[i] = 0;
		session.unknown_2994[i] = IPXAddressClass();
	}
	session.MPGameMode = nullptr;
	session.unknown_0C = 0;
	WOL::GamePhase = 0;
	WOL::ChatMuted = false;
	Set_Users({W21w::User("Me", 1), W21w::User("Bob")});
}

long Options(WOL::CChatEventSink * sink, char const * name, char const * text)
{
	WOL::TUser user = W21w::User(name);
	std::string options(text);
	return sink->WOL::CChatEventSink::OnPrivateGameOptions(0, &user, options.data());
}

void TestGuardsAndPorts()
{
	Chat chat;
	auto * const sink = new W20wSinks::ChatSink();
	SessionClass & session = SessionClass::Instance;
	Fresh_Rows();
	Set_Users({W21w::User("Me", 1), W21w::User("BOB")});

	Check("ports: 0 answered", Options(sink, "bob", "Z41234") == 0);
	Check("ports: the row's word, without regard to case", session.SendPorts[1] == 1234);
	Options(sink, "Bob", "Z470000");
	Check("ports: the low word", session.SendPorts[1] == 4464);
	Options(sink, "Bob", "Z31111");
	Check("ports: Z3: nothing", session.SendPorts[1] == 4464);
	WOL::GamePhase = 1;
	Options(sink, "Bob", "Z4555");
	Check("ports: also in a game phase", session.SendPorts[1] == 555);
	Options(sink, "Bob", "R3,1,1,1,0,1,1");
	Check("guard: R in a game phase: nothing", BobNode->GetCountry() == 0 && session.PlayerFirewall[1] == 0);
	WOL::GamePhase = 0;
	session.unknown_0C = 1;
	Options(sink, "Bob", "R3,1,1,1,0,1,1");
	Check("guard: R in a quick match: nothing", BobNode->GetCountry() == 0 && session.PlayerFirewall[1] == 0);
	session.unknown_0C = 0;
	WOL::ChatMuted = true;
	Options(sink, "Bob", "Z4999");
	Check("guard: muted: nothing", session.SendPorts[1] == 555);
	WOL::ChatMuted = false;
	Options(sink, "Carl", "Z4999");
	Check("guard: a user not listed: nothing", session.SendPorts[1] == 555);
}

void TestOptions()
{
	Chat chat;
	auto * const sink = new W20wSinks::ChatSink();
	SessionClass & session = SessionClass::Instance;
	Fresh_Rows();

	Options(sink, "Bob", "R3,4,1,2,0100007F,1a,4e2");
	unsigned char node[6] = {};
	session.unknown_2994[1].GetNode(node);
	Check("options: the address, firewall and port kept", node[0] == 0x7F && node[1] == 0 && node[2] == 0
		&& node[3] == 1 && node[4] == 0 && session.PlayerFirewall[1] == 0x1A && session.unknown_2FF8[1] == 0x4E2);
	Check("options: country, a taken colour random, start, team", BobNode->GetCountry() == 3
		&& BobNode->GetColor() == -2 && BobNode->GetStartPoint() == 1 && BobNode->GetTeam() == 2);

	// A taken start; the address, firewall and port missing (the
	// executable's sscanf reads the missing address's null, FIX
	// WOLPrivateOptionsNoAddress: zeros given in the default build).
	Options(sink, "Bob", Fixes::Enabled ? "R3,-2,0,2" : "R3,-2,0,2,0,0,0");
	session.unknown_2994[1].GetNode(node);
	Check("options: a taken start random", BobNode->GetStartPoint() == -2);
	Check("options: no address kept, firewall and port 0", node[0] == 0x7F && session.PlayerFirewall[1] == 0
		&& session.unknown_2FF8[1] == 0);

	// The game mode turns country 7 down: the old one; then with the old
	// one refused too, its slot 10. A team it cannot ally with: slot 11.
	// (The address, firewall and port given as 0: a missing address is
	// FIX WOLPrivateOptionsNoAddress's case, above.)
	Mode mode;
	session.MPGameMode = &mode;
	Options(sink, "Bob", "R7,-2,-2,5,0,0,0");
	Check("options: a refused country: the old one; a refused team: slot 11", BobNode->GetCountry() == 3
		&& BobNode->GetTeam() == 1);
	BobNode->SetCountry(8);
	Options(sink, "Bob", "R7,-2,-2,1,0,0,0");
	Check("options: old country refused too: slot 10", BobNode->GetCountry() == 6);

	// The host's own row 0 may not become the observer's (slot 47).
	mode.Slot47 = false;
	Options(sink, "Me", "R-3,0,0,0,0,3c,4e7");
	Check("observer: the host's row 0 kept when slot 47 says no", MeNode->GetCountry() == 0
		&& session.PlayerRowNodes[0] == MeNode && session.PlayerRowNodes[7] == NodeNameType::OpenObserverSlot
		&& session.PlayerFirewall[0] == 0x3C && session.unknown_2FF8[0] == 0x4E7);
	session.MPGameMode = nullptr;
}

void TestObserver()
{
	Chat chat;
	auto * const sink = new W20wSinks::ChatSink();
	SessionClass & session = SessionClass::Instance;
	Fresh_Rows();

	// Into the observer row.
	Options(sink, "Bob", "R-3,1,1,1,0,2c,4e5");
	Check("observer: into the row: his row opened, the observer row his", session.PlayerRowNodes[1]
		== NetShare::OpenSlot && session.PlayerRowNodes[7] == BobNode && BobNode->GetCountry() == -3
		&& BobNode->SpectatorFlag == 0xFFFFFFFFu);
	Check("observer: into the row: the address copied, nothing else set", session.PlayerFirewall[7] == 0x2C
		&& session.unknown_2FF8[7] == 0x4E5 && BobNode->GetColor() == 0 && BobNode->GetTeam() == 0);

	// Out of it into the open row, the options then set.
	Options(sink, "Bob", "R2,3,0,1,0,2d,4e6");
	Check("observer: out: placed in the open row, the observer slot open", session.PlayerRowNodes[1] == BobNode
		&& session.PlayerRowNodes[7] == NodeNameType::OpenObserverSlot && BobNode->SpectatorFlag == 0);
	Check("observer: out: the address copied, the options set", session.PlayerFirewall[1] == 0x2D
		&& session.unknown_2FF8[1] == 0x4E6 && BobNode->GetCountry() == 2 && BobNode->GetColor() == 3
		&& BobNode->GetTeam() == 1);

	// No open observer row: his row opened.
	session.PlayerRowNodes[7] = NetShare::ClosedSlot;
	Options(sink, "Bob", "R-3,3,0,1,0,0,0");
	Check("observer: no open observer row: the row opened", session.PlayerRowNodes[1] == NetShare::OpenSlot
		&& BobNode->GetCountry() == 2);

	// Out of the observer row with the rows full: the observer slot opened.
	session.PlayerRowNodes[1] = NetShare::ClosedSlot;
	session.PlayerRowNodes[2] = NetShare::ClosedSlot;
	session.PlayerRowNodes[7] = BobNode;
	BobNode->SetCountry(-3);
	BobNode->SpectatorFlag = 0xFFFFFFFFu;
	Options(sink, "Bob", "R1,3,0,1,0,0,0");
	Check("observer: out with the rows full: the observer slot opened", session.PlayerRowNodes[7]
		== NodeNameType::OpenObserverSlot && BobNode->GetCountry() == -3);
}

void TestPreview()
{
	Chat chat;
	W21w::NetUtil net;
	auto * const sink = new W20wSinks::ChatSink();
	SessionClass & session = SessionClass::Instance;
	Fresh_Rows();
	auto * const preview = new PreviewClass();
	char picture = 0;
	preview->ImageSurface = reinterpret_cast<DSurface *>(&picture);
	PreviewClass * const savedPreview = ModemLobby::Preview;
	ModemLobby::Preview = preview;
	WOL::Channel.type = 0x29;
	WOL::PreviewReady = true;
	int const savedMode = session.GameMode;
	session.GameMode = 4;
	FirewallHelperClass::Instance.Behavior = 2; // known, without bit 0: blocked
	WOL::ChatHeld = 5;

	WOL::HostingGame = 0;
	session.MPlayerCount = 9;
	Options(sink, "Bob", "P");
	Check("preview: not hosting: nothing", chat.PublicOptions.empty() && session.MPlayerCount == 9);
	WOL::HostingGame = 1;
	WOL::PreviewReady = false;
	Options(sink, "Bob", "P");
	Check("preview: not ready: nothing", chat.PublicOptions.empty() && session.MPlayerCount == 9);
	WOL::PreviewReady = true;
	Set_Users({W21w::User("Me"), W21w::User("Bob", 1)});
	Options(sink, "Bob", "P");
	Check("preview: the flagged user not this player: nothing", chat.PublicOptions.empty());
	Set_Users({W21w::User("Me", 1), W21w::User("Bob", 0, 0, 0x0200007F)});
	Options(sink, "Bob", "P");
	Check("preview: sent with ChatHeld 1, then restored", chat.PublicOptions == std::vector<std::string>{"Z3"}
		&& chat.HeldAtPublic == std::vector<int>{1} && WOL::ChatHeld == 5);
	Check("preview: the users moved into the session first", session.MPlayerCount == 2);

	WOL::ChatHeld = 0;
	WOL::HostingGame = 0;
	WOL::Channel.type = 0;
	session.GameMode = savedMode;
	FirewallHelperClass::Instance.Behavior = 0;
	preview->ImageSurface = nullptr;
	delete preview;
	ModemLobby::Preview = savedPreview;
}

void Prepare_List()
{
	Sent.clear();
	SetEvents.clear();
	std::memset(static_cast<void *>(&WOL::Channel), 0, sizeof(WOL::Channel));
	WOL::LocaleQueries.Clear();
	WOL::TeamQueries.Clear();
	WOL::HostingGame = 0;
	WOL::UserSortMode = 0;
	SessionClass::Instance.unknown_0C = 0;
	Set_Users({W21w::User("Old")});
}

void TestListGuards()
{
	auto * const sink = new W20wSinks::ChatSink();
	Prepare_List();
	std::strcpy(WOL::LadderBatch, "x:");
	WOL::TUser amy = W21w::User("Amy");
	WOL::ChatMuted = true;
	sink->WOL::CChatEventSink::OnUserList(0, nullptr, &amy);
	Check("list: muted: nothing", std::strcmp(WOL::LadderBatch, "x:") == 0
		&& Users() == std::vector<std::string>{"Old"} && Sent.empty());
	WOL::ChatMuted = false;
	Check("list: 0 answered", sink->WOL::CChatEventSink::OnUserList(-1, nullptr, &amy) == 0);
	Check("list: failed: the batch emptied, nothing more", WOL::LadderBatch[0] == 0
		&& Users() == std::vector<std::string>{"Old"} && Sent.empty());
}

void TestChatChannel()
{
	Chat chat;
	W21w::NetUtil net;
	auto * const sink = new W20wSinks::ChatSink();
	Prepare_List();
	std::strcpy(WOL::LadderHost, "ladder.host");
	WOL::LadderPort = 4005;
	WOL::SquadRequests = 0;
	WOL::Locales.Insert(Wstring("cat"), 1);
	Dictionary<Wstring, WOL::TLadder> ladders(0x80, &NetShare::HashName);
	ladders.Insert(Wstring("bob"), WOL::TLadder{});
	Dictionary<Wstring, WOL::TLadder> * const savedLadders = WOL::ActiveLadders;
	WOL::ActiveLadders = &ladders;
	std::vector<WOL::TUser> users{W21w::User("Cat"), W21w::User("Amy", 0, 5), W21w::User("Bob", 0, 7)};
	std::strcpy(users[2].squadabbrev, "ABC");
	Chain(users);
	sink->WOL::CChatEventSink::OnUserList(0, nullptr, users.data());
	Check("list: the top dialog's list emptied", Sent.size() >= 1 && Sent[0].first == &ListBox
		&& Sent[0].second == 0x184);
	Check("list: listed by name (sort 0), the old list gone", Users() == std::vector<std::string>{"Amy", "Bob",
		"Cat"});
	Check("list: a clan without abbreviation asked for", WOL::SquadRequests == 1
		&& chat.Squads == std::vector<unsigned long>{5});
	Check("list: unknown locales queued, no teams", Names(WOL::LocaleQueries) == std::vector<std::string>{"bob",
		"amy"} && WOL::TeamQueries.Count == 0);
	Check("list: the clan ladder and the batch of the unranked asked for",
		net.LadderLists == std::vector<std::string>{"ladder.host:4005 ABC " + std::to_string(0x802100u) + " -1 0 0",
			"ladder.host:4005 cat:amy: " + Sku() + " -1 0 0"}
			&& net.Highscores == std::vector<std::string>{"ladder.host:4005 cat:amy: " + Sku()});
	Check("list: no game channel: nothing sent, no event", chat.Privates.empty() && SetEvents.empty());
	WOL::ActiveLadders = savedLadders;
}

void TestBatches()
{
	Chat chat;
	W21w::NetUtil net;
	auto * const sink = new W20wSinks::ChatSink();
	Prepare_List();
	std::vector<WOL::TUser> users;
	for (int i = 0; i <= 100; ++i) {
		char name[8];
		std::snprintf(name, sizeof name, "u%03d", i);
		users.push_back(W21w::User(name));
	}
	Chain(users);
	sink->WOL::CChatEventSink::OnUserList(0, nullptr, users.data());
	auto const batch = [](int from, int to) {
		std::string text;
		for (int i = from; i <= to; ++i) {
			char name[8];
			std::snprintf(name, sizeof name, "u%03d:", i);
			text += name;
		}
		return text;
	};
	Check("batches: 21 names a request, then the rest", net.LadderLists.size() == 5 && net.Highscores.size() == 5
		&& net.LadderLists[0] == "ladder.host:4005 " + batch(0, 20) + " " + Sku() + " -1 0 0"
		&& net.LadderLists[3] == "ladder.host:4005 " + batch(63, 83) + " " + Sku() + " -1 0 0"
		&& net.Highscores[1] == "ladder.host:4005 " + batch(21, 41) + " " + Sku());
	Check("batches: not from the 100th user on, the last batch left",
		net.LadderLists[4] == "ladder.host:4005 " + batch(84, 98) + " " + Sku() + " -1 0 0"
			&& std::string(WOL::LadderBatch) == batch(84, 98) && WOL::Users.Count == 101);
}

void TestGuest()
{
	Chat chat;
	W21w::NetUtil net;
	auto * const sink = new W20wSinks::ChatSink();
	SessionClass & session = SessionClass::Instance;
	Prepare_List();
	WOL::Channel.type = 0x29;
	std::strcpy(WOL::Channel.name, "game1");
	NetShare::DeleteNodes(NodeNameType::Array);
	for (NodeNameType *& row : session.PlayerRowNodes) {
		row = nullptr;
	}
	NodeNameType * const mine = Node(u"Me");
	mine->SetCountry(4);
	NodeNameType::Array.AddItem(mine);
	std::memset(static_cast<void *>(WOL::GameSeats), 0, sizeof(WOL::GameSeats));
	std::memset(Game::NetworkText, 0, sizeof(Game::NetworkText));
	NetShare::QuietColorInUse = 0;
	if (std::FILE * const file = std::fopen("wolinfoMD.ini", "wb")) {
		std::fputs("[me]\nCountry=3\nColor=5\n", file);
		std::fclose(file);
	}
	unsigned char const network[4] = {};
	unsigned char const local[6] = {0x0A, 0, 0, 0x05, 0, 0};
	session.unknown_2988.Set(network, local, 0);
	FirewallHelperClass::Instance.Behavior = 0x12345;
	session.unknown_2FF0 = 0x4E2;
	std::vector<WOL::TUser> users{W21w::User("Host", 1, 0, 0x0100007F), W21w::User("Me", 0x8000),
		W21w::User("Zed", 0, 0, 0x0300007F)};
	Chain(users);
	sink->WOL::CChatEventSink::OnUserList(0, nullptr, users.data());
	Check("guest: listed in order, seated", Users() == std::vector<std::string>{"Host", "Me", "Zed"}
		&& std::strcmp(WOL::GameSeats[0].Name, "Host") == 0 && std::strcmp(WOL::GameSeats[1].Name, "Me") == 0
		&& std::strcmp(WOL::GameSeats[2].Name, "Zed") == 0);
	bool nodes = NodeNameType::Array.Count == 3;
	if (nodes) {
		NodeNameType const * const host = NodeNameType::Array.Items[1];
		NodeNameType const * const zed = NodeNameType::Array.Items[2];
		IPXAddressClass address;
		std::memcpy(&address, host->Address, sizeof address);
		unsigned char part[6] = {};
		address.GetNode(part);
		nodes = host->Name[0] == 'H' && host->Name[4] == 0 && host->GetCountry() == -2 && host->GetColor() == -2
			&& host->GetStartPoint() == -2 && host->GetTeam() == -2 && part[0] == 0x7F && part[3] == 1
			&& zed->Name[0] == 'Z';
	}
	Check("guest: the others' nodes added (not this player's)", nodes);
	Check("guest: the first other's name the NetworkText", Game::NetworkText[0] == 'H' && Game::NetworkText[3] == 't'
		&& Game::NetworkText[4] == 0);
	Check("guest: the profile's side and colour sent to the first user",
		chat.Privates == std::vector<std::string>{"Host|R3,5,-2,-2,500000a,2345,4e2"} && NetShare::QuietColorInUse == 1
			&& session.GetChosenSide() == 3 && session.GetChosenColor() == 5 && SetEvents.empty());

	// As an observer: side -3 and colour -2.
	Game::ObserverMode = 1;
	sink->WOL::CChatEventSink::OnUserList(0, nullptr, users.data());
	Check("guest: an observer's side and colour", chat.Privates.size() == 2
		&& chat.Privates[1] == "Host|R-3,-2,-2,-2,500000a,2345,4e2");
	Game::ObserverMode = 0;

	// An observer's side left from before: the first node's.
	if (std::FILE * const file = std::fopen("wolinfoMD.ini", "wb")) {
		std::fputs("[me]\nCountry=-3\nColor=5\n", file);
		std::fclose(file);
	}
	sink->WOL::CChatEventSink::OnUserList(0, nullptr, users.data());
	Check("guest: a side of -3 left: the first node's", chat.Privates.size() == 3
		&& chat.Privates[2] == "Host|R4,0,-2,-2,500000a,2345,4e2");

	FirewallHelperClass::Instance.Behavior = 0;
	NetShare::DeleteNodes(NodeNameType::Array);
}

void TestNoHost()
{
	Chat chat;
	auto * const sink = new W20wSinks::ChatSink();
	Prepare_List();
	WOL::Channel.type = 0x29;
	std::strcpy(WOL::Channel.name, "game1");
	std::vector<WOL::TUser> users{W21w::User("Me", 0x8000), W21w::User("Zed")};
	Chain(users);
	sink->WOL::CChatEventSink::OnUserList(0, nullptr, users.data());
	Check("no host: this player left the channel, nothing sent", WOL::Channel.type == 0
		&& WOL::Channel.name[0] == 0 && WOL::Users.Count == 0 && chat.Privates.empty());
	NetShare::DeleteNodes(NodeNameType::Array);
}

void TestQuickLobby()
{
	Chat chat;
	auto * const sink = new W20wSinks::ChatSink();
	Prepare_List();
	SessionClass::Instance.unknown_0C = 1;
	WOL::TUser me = W21w::User("Me");
	sink->WOL::CChatEventSink::OnUserList(0, nullptr, &me);
	Check("quick lobby: no match asked (one user): EventError", Was_Set(WOL::EventError));
	SessionClass::Instance.unknown_0C = 0;
}

} // namespace

int main()
{
	Check("start: the batch empty, the preview ready", WOL::LadderBatch[0] == 0 && WOL::PreviewReady);
	// The active ladder table the lists and sinks read unchecked (FIX
	// WOLUserListNoLadders), lent in both builds: an empty one, nobody ranked.
	static Dictionary<Wstring, WOL::TLadder> noLadders(8, &NetShare::HashName);
	WOL::ActiveLadders = &noLadders;
	// The NetUtil object the batches are asked through unchecked (FIX
	// WOLAskBatchNullNetUtil), lent in both builds; a test's own takes
	// its place while it lives.
	W21w::NetUtil lentNet;
	mkdir("w23w_sinkoptions.d", 0755);
	if (chdir("w23w_sinkoptions.d") != 0) {
		std::printf("FAIL cannot enter w23w_sinkoptions.d\n");
		return 1;
	}
	unlink("wolinfoMD.ini");
	Platform::Registry_Clear();
	RulesClass::Instance = new RulesClass;
	int const savedRating = Game::MachineRating;
	Game::MachineRating = 7;
	InitialValues::g_b73e40 = "Me";
	NetShare::OpenSlot = &Placeholders[0];
	NetShare::ClosedSlot = &Placeholders[1];
	NetShare::WaitingSlot = &Placeholders[2];
	NetShare::EasyAISlot = &Placeholders[3];
	NetShare::NormalAISlot = &Placeholders[4];
	NetShare::HardAISlot = &Placeholders[5];
	NodeNameType::OpenObserverSlot = &Placeholders[6];
	W20wStrings::Scope strings({{"TXT_YOULEFT", u"left %s"}});
	auto * const savedItems = Platform::DialogItemHandler;
	auto * const savedSend = Platform::SendMessageHandler;
	Platform::DialogItemHandler = &Item;
	Platform::SendMessageHandler = &Send;
	Platform::SetEventHandler = &Event;
	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &EventMarks[i];
	}
	UI::TopDialog = &Top;

	TestGuardsAndPorts();
	TestOptions();
	TestObserver();
	{
		// The preview request makes the session's players, calling the
		// interface's slots 12 and 11 unchecked (FIX
		// WOLSessionPlayersNullInterface): the class's own empty ones.
		WinsockInterfaceClass * const savedInterface = WinsockInterfaceClass::Instance;
		WinsockInterfaceClass::Instance = new WinsockInterfaceClass;
		TestPreview();
		delete WinsockInterfaceClass::Instance;
		WinsockInterfaceClass::Instance = savedInterface;
	}
	TestListGuards();
	TestChatChannel();
	TestBatches();
	TestGuest();
	TestNoHost();
	TestQuickLobby();

	UI::TopDialog = nullptr;
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	Platform::SetEventHandler = nullptr;
	Platform::SendMessageHandler = savedSend;
	Platform::DialogItemHandler = savedItems;
	for (NodeNameType *& row : SessionClass::Instance.PlayerRowNodes) {
		row = nullptr;
	}
	NetShare::DeleteNodes(NodeNameType::Array);
	Game::MachineRating = savedRating;
	delete WinsockInterfaceClass::Instance;
	WinsockInterfaceClass::Instance = nullptr;
	if (chdir("..") != 0) {
		std::printf("FAIL cannot leave w23w_sinkoptions.d\n");
		return 1;
	}
	if (failures != 0) {
		std::printf("%d failed\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
