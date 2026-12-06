// VERIFIES 0x49D680
// VERIFIES 0x5C2680
// VERIFIES 0x5C3B10
// VERIFIES 0x5C3710
// VERIFIES 0x5C46E0
//
// The co-operative mode's slots wave 22b left out and the campaign's
// option line: CoopCampaignClass::Send_Options (0x49D680) and
// MPCooperativeClass slots 24 (0x5C2680, which sends it), 19 (0x5C3B10,
// the campaigns into the map list), 40 (0x5C3710, the game's end: the
// next map, the settings kept) and 43 (0x5C46E0, the rematch: the
// settings put back). The options reach a stand-in chat object
// (NetShare::Send_Public_Game_Options' online path); the list box
// messages a stand-in Send_Message. Expected values by hand from the
// pseudocode.
#include "w19n_fakechat.h"

#include "coopcamp/campscore.h"
#include "coopcamp/coopcampaignclass.h"
#include "coopcamp/coopcampaignini.h"
#include "display/displayclass.h"
#include "event/eventclass.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/gametime.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "ipx/ipxaddressclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/multimission.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/tooltipmanager.h"
#include "winsock/winsockinterfaceclass.h"
#include "wol/options.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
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

struct Chat : W19nFakeChat
{
	long OPENYR_SYSTEM_CALL RequestPublicGameOptions(char * options) override
	{
		Sent.emplace_back(options);
		return 0;
	}
	std::vector<std::string> Sent;
};

struct Message
{
	void * Window;
	unsigned Id;
	std::uintptr_t WParam;
	std::intptr_t LParam;
	std::u16string Text; // for 0x4CD
};
std::vector<Message> Messages;

void Install_Messages()
{
	Platform::SendMessageHandler = [](void * window, unsigned id, std::uintptr_t wParam, std::intptr_t lParam) -> std::intptr_t {
		Message message{window, id, wParam, lParam, {}};
		if (id == 0x4CD && lParam != 0) {
			message.Text = reinterpret_cast<char16_t const *>(lParam);
		}
		Messages.push_back(message);
		return 0;
	};
}

// The campaign book: campaign 0 ("Alpha", two maps; map 1's three names
// differ), campaign 1 ("Beta", one map).
struct Book
{
	Book()
	{
		for (int k = 0; k < 3; ++k) {
			std::strcpy(Maps0[0][k], "coopa1");
			std::strcpy(Maps1[0][k], "coopb1");
		}
		std::strcpy(Maps0[1][0], "coopa2");
		std::strcpy(Maps0[1][1], "coopz");
		std::strcpy(Maps0[1][2], "COOPQ");
		Entries[0].Name = AlphaName;
		Entries[0].MapCount = 2;
		Entries[0].Maps = Maps0;
		Entries[1].Index = 1;
		Entries[1].Name = BetaName;
		Entries[1].MapCount = 1;
		Entries[1].Maps = Maps1;
		CoopCampaignINIClass & list = CoopCampaignINIClass::Instance;
		list.Entries = Entries;
		list.Count = 2;
		list.Loaded = true;
	}
	~Book()
	{
		CoopCampaignINIClass & list = CoopCampaignINIClass::Instance;
		list.Entries = nullptr;
		list.Count = 0;
		list.Loaded = false;
	}
	Book(Book const &) = delete;
	Book & operator=(Book const &) = delete;

	WideChar AlphaName[8] = u"Alpha";
	WideChar BetaName[8] = u"Beta";
	CoopCampaignINIClass::MapNames Maps0[2] = {};
	CoopCampaignINIClass::MapNames Maps1[1] = {};
	CoopCampaignINIClass::Entry Entries[2];
};

// The campaign's maps as the heap blocks its destructor frees.
void Give_Maps(CoopCampaignClass & campaign, char const * first, char const * second)
{
	campaign.Maps = new char *[2];
	campaign.Maps[0] = new char[0x104];
	campaign.Maps[1] = new char[0x104];
	std::strcpy(campaign.Maps[0], first);
	std::strcpy(campaign.Maps[1], second);
	campaign.MapCount = 2;
}

// --- 0x49D680 ----------------------------------------------------------------

void TestSendOptions(Chat & chat)
{
	CoopCampaignClass campaign;
	std::strcpy(campaign.Player1Name, "Al");
	std::strcpy(campaign.Player2Name, "B o"); // the blank as =20
	Give_Maps(campaign, "nomatch", "coopq");
	campaign.CampaignIndex = 0;
	campaign.MapIndex = 1;
	campaign.Unknown68 = 99;
	for (int i = 0; i < 8; ++i) {
		campaign.Scores[i] = 10 + i;
	}

	chat.Sent.clear();
	campaign.IsSet = false;
	Check("send: not set, false", !campaign.Send_Options() && chat.Sent.empty());

	campaign.IsSet = true;
	campaign.CampaignIndex = 2;
	Check("send: index past the list, false", !campaign.Send_Options() && chat.Sent.empty());
	campaign.CampaignIndex = -1;
	Check("send: negative index, false", !campaign.Send_Options() && chat.Sent.empty());

	// Index, map, time, the scores 0, 2, 4, 6, 1, 3, 5, 7; map 0 matches
	// none of its names (0), map 1 is name 2 ("COOPQ", case folded).
	campaign.CampaignIndex = 0;
	Check("send: true", campaign.Send_Options());
	Check("send: one line", chat.Sent.size() == 1);
	Check("send: the line", !chat.Sent.empty()
		&& chat.Sent[0] == "C0,0,1,99,10,12,14,16,11,13,15,17,0,2,-1,Al,B=20o");
}

// --- The mode ------------------------------------------------------------------

struct Node
{
	explicit Node(WideChar const * name, unsigned char tag)
	{
		std::memset(static_cast<void *>(&Value), 0, sizeof(Value));
		for (int i = 0; name[i] != 0 && i < 19; ++i) {
			Value.Name[i] = name[i];
		}
		for (unsigned char & byte : Value.Address) {
			byte = tag;
		}
	}
	NodeNameType Value;
};

// --- 0x5C2680 ----------------------------------------------------------------

void TestSlot24(Chat & chat)
{
	MPCooperativeClass mode;
	chat.Sent.clear();
	Check("slot 24: no campaign, false", !mode.vt_entry_60() && chat.Sent.empty());

	mode.Campaign = new CoopCampaignClass;
	std::strcpy(mode.Campaign->Player1Name, "Al");
	std::strcpy(mode.Campaign->Player2Name, "Bo");
	Give_Maps(*mode.Campaign, "coopa1", "coopa2");
	mode.Campaign->IsSet = true;
	mode.Campaign->CampaignIndex = 1;
	mode.Campaign->MapIndex = 0;
	mode.Campaign->MapCount = 1; // campaign 1 has one map
	mode.CampaignChoice = 7;
	mode.Unknown_340 = true;
	// No lobby dialog: no refresh, the flag kept.
	Check("slot 24: sent, true", mode.vt_entry_60() && chat.Sent.size() == 1);
	Check("slot 24: the campaign's index taken", mode.CampaignChoice == 1);
	Check("slot 24: no lobby, the refresh flag kept", mode.Unknown_340);
	Check("slot 24: the line", !chat.Sent.empty() && chat.Sent[0] == "C0,1,0,0,0,0,0,0,0,0,0,0,0,-1,Al,Bo");
	// Not set: the campaign answers false.
	mode.Campaign->IsSet = false;
	chat.Sent.clear();
	Check("slot 24: campaign not set, false", !mode.vt_entry_60() && chat.Sent.empty());
}

// --- 0x5C3B10 ----------------------------------------------------------------

void TestSlot19(ScenarioClass & scenario)
{
	char listBox = 0;
	void * const window = &listBox;
	MultiMission first;
	std::strcpy(first.FileName, "other.map");
	MultiMission second;
	std::strcpy(second.FileName, "COOPA1.map"); // case folded
	MultiMission third;
	std::strcpy(third.FileName, "coopa1.MAP"); // a later match is not looked at
	DynamicVectorClass<MultiMission *> maps;
	maps.AddItem(&first);
	maps.AddItem(&second);
	maps.AddItem(&third);
	auto * const teams = reinterpret_cast<DynamicVectorClass<MPTeam *> *>(&maps);

	Node al(u"Al", 1);
	Node bo(u"Bo", 2);
	NodeNameType::Array.AddItem(&al.Value);
	NodeNameType::Array.AddItem(&bo.Value);
	scenario.Random = Randomizer(5u);

	MPCooperativeClass mode;
	mode.SavedGameListed = true;
	Messages.clear();
	mode.DrawTeamDropdown(window, teams, nullptr);
	Check("slot 19: flag +0x04 set", mode.unknown_4);
	Check("slot 19: a score screen made", mode.ScoreScreen != nullptr);
	Check("slot 19: the saved line flag cleared", !mode.SavedGameListed);
	Check("slot 19: two nodes, a campaign of their names", mode.Campaign != nullptr
		&& std::strcmp(mode.Campaign->Player1Name, "Al") == 0 && std::strcmp(mode.Campaign->Player2Name, "Bo") == 0);
	Check("slot 19: both campaigns listed", mode.Campaigns.Count == 2);
	// Reset; "1. Alpha" (its map coopa1 found: the second map of the list)
	// with that map as the row's data; Beta's coopb1.MAP is missing; the
	// first row chosen.
	bool shape = Messages.size() == 4;
	if (shape) {
		shape = Messages[0].Window == window && Messages[0].Id == 0x184
			&& Messages[1].Id == 0x4CD && Messages[1].Text == u"1. Alpha"
			&& Messages[2].Id == 0x19A && Messages[2].WParam == 0
			&& Messages[2].LParam == reinterpret_cast<std::intptr_t>(&second)
			&& Messages[3].Id == 0x186 && Messages[3].WParam == 0;
	}
	Check("slot 19: the list box messages", shape);

	// Again: the campaigns are not added twice; one node now: the
	// campaign's names emptied.
	NodeNameType::Array.RemoveItem(1);
	Messages.clear();
	mode.DrawTeamDropdown(window, teams, nullptr);
	Check("slot 19 again: two campaigns still", mode.Campaigns.Count == 2);
	Check("slot 19 again: names emptied", mode.Campaign != nullptr && mode.Campaign->Player1Name[0] == '\0'
		&& mode.Campaign->Player2Name[0] == '\0');
	Check("slot 19 again: same rows", Messages.size() == 4);
	NodeNameType::Array.Clear();
}

// --- 0x5C3710, 0x5C46E0 ----------------------------------------------------------

// A Winsock interface that records slots 11 and 12.
struct Sockets : WinsockInterfaceClass
{
	void Slot_11(char const * address, unsigned short port) override
	{
		Addresses.push_back(address);
		Ports.push_back(port);
	}
	void Slot_12() override { ++Forgets; }
	std::vector<std::string> Addresses;
	std::vector<unsigned short> Ports;
	int Forgets = 0;
};

void TestSlots40And43(ScenarioClass & scenario)
{
	SessionClass & session = SessionClass::Instance;
	Node al(u"Al", 1);
	Node bo(u"Bo", 2);
	NodeNameType::Array.AddItem(&al.Value);
	NodeNameType::Array.AddItem(&bo.Value);
	// This computer is Bo: its address is the route address.
	std::memcpy(static_cast<void *>(&session.RouterAddress), bo.Value.Address, sizeof(IPXAddressClass));

	MultiMission other;
	std::strcpy(other.FileName, "zzz.MAP");
	session.MultiMission.AddItem(&other);
	session.Config.ScenarioIndex = -1; // no map matches: Choose_Scenario(-1)
	session.idxSide = 3;
	Unsorted::Seed = 4321;
	Unsorted::TechLevel = 6;
	session.Config.Money = 7000;
	session.Config.GameSpeed = 2;
	session.Config.AIPlayers = 1;
	session.MasterPlayerID = 5;
	std::memset(session.MasterPlayerName, 0, sizeof(session.MasterPlayerName));
	session.MasterPlayerName[0] = u'C';
	session.MasterPlayerName[1] = u'y';
	session.Ports[1] = 1234;
	session.ScoreColumn = 2;
	for (int line = 0; line < 4; ++line) {
		session.Scores[line].Kills[2] = 50;
		session.Scores[line].Kills[1] = 40;
	}
	session.MultiplayerObserver = 1;
	DisplayClass::Instance.CurrentBuildingOwnerArrayIndex = 3;

	MPCooperativeClass mode;
	// No campaign: the executable asks a null campaign its map name; with
	// the fix no name, "(null).MAP" as the C library prints it.
	if constexpr (Fixes::Enabled) {
		mode.vt_entry_A0(1);
		Check("slot 40: no campaign, next scenario (null).MAP (fix)", std::strcmp(scenario.NextScenario, "(null).MAP") == 0);
	}
	// A campaign not set: no name, "(null).MAP" as the C library prints it.
	mode.Campaign = new CoopCampaignClass;
	mode.vt_entry_A0(1);
	Check("slot 40: next scenario", std::strcmp(scenario.NextScenario, "(null).MAP") == 0);
	Check("slot 40: the scenario's flags", scenario.CampaignIndex == -1 && scenario.SkipScore && !scenario.EndOfGame
		&& scenario.SkipMapSelect && !scenario.OneTimeOnly);
	Check("slot 40: no match, the index kept", session.Config.ScenarioIndex == -1);
	Check("slot 40: own node 1", mode.OwnNode == 1);
	Check("slot 40: settings kept", mode.SavedSide == 3 && mode.SavedSeed == 4321 && mode.Saved_822CF4 == 6
		&& mode.SavedMoney == 7000 && mode.SavedGameSpeed == 2 && mode.SavedAIPlayers == 1 && mode.SavedMasterID == 5
		&& mode.SavedPorts[1] == 1234);
	Check("slot 40: no observer", session.MultiplayerObserver == 0);
	Check("slot 40: no building to place", DisplayClass::Instance.CurrentBuilding == nullptr
		&& DisplayClass::Instance.CurrentBuildingType == nullptr && DisplayClass::Instance.CurrentBuildingOwnerArrayIndex == -1);
	bool scores = true;
	for (int line = 0; line < 4; ++line) {
		scores = scores && session.Scores[line].Kills[2] == -1 && session.Scores[line].Kills[1] == 40;
	}
	Check("slot 40: the score column cleared", scores);

	// The rematch: everything changed meanwhile, then put back.
	session.idxSide = 0;
	Unsorted::Seed = 1;
	Unsorted::TechLevel = 1;
	session.Config.Money = 1;
	session.Config.GameSpeed = 6;
	session.Config.AIPlayers = 4;
	session.Ports[1] = 0;
	session.MasterPlayerID = 0;
	session.MasterPlayerName[0] = u'Z';
	InitialValues::g_b73e40 = "Nick";
	Game::StatisticsSent = true;
	WOL::Tournament = 1;
	session.LoadGame = 0;
	session.GameMode = static_cast<int>(GameMode::LAN);
	for (int & ping : WOL::PingTimes) {
		ping = 0;
	}
	EventClass::DoList.Count = 3;
	EventClass::OutList.Count = 2;
	mode.unknown_4 = false;
	// A Winsock interface and a tool tip manager (the executable calls both
	// through null without them; the fix below).
	auto sockets = std::make_unique<Sockets>();
	WinsockInterfaceClass::Instance = sockets.get();
	static ToolTipManager tips{};
	tips.IsActive = true;
	ToolTipManager::GameInstance = &tips;
	mode.vt_entry_AC();
	unsigned char network[4];
	unsigned char node[8];
	unsigned short port = 0;
	reinterpret_cast<IPXAddressClass const *>(bo.Value.Address)->Get(network, node, &port);
	Check("slot 43: the addresses forgotten, the other node's port added", sockets->Forgets == 1
		&& sockets->Ports.size() == 1 && sockets->Ports[0] == port && sockets->Addresses[0] == "xxx.xxx.xxx.xxx");
	Check("slot 43: tool tips off", !tips.IsActive);
	Check("slot 43: nick", std::strcmp(WOL::PlayerName, "Nick") == 0 && WOL::Tournament == 0 && !Game::StatisticsSent);
	Check("slot 43: the route address is the own node's",
		std::memcmp(&session.RouterAddress, bo.Value.Address, sizeof(IPXAddressClass)) == 0);
	// The own node's name and -1 are written first (0x5C4767, 0x5C4772),
	// then overwritten by the kept host (0x5C487C, 0x5C488A).
	Check("slot 43: the host kept by slot 40", session.MasterPlayerName[0] == u'C' && session.MasterPlayerName[1] == u'y'
		&& session.MasterPlayerName[2] == 0 && session.MasterPlayerID == 5);
	Check("slot 43: settings back", session.idxSide == 3 && Unsorted::Seed == 4321 && Unsorted::TechLevel == 6
		&& session.Config.Money == 7000 && session.Config.GameSpeed == 2 && session.Ports[1] == 1234);
	Check("slot 43: AIPlayers not put back", session.Config.AIPlayers == 4);
	Check("slot 43: reseeded from the seed", Randomizer::Global.Table[0] == Randomizer(4321u).Table[0]
		&& scenario.Random.Table[3] == Randomizer(4321u).Table[3]);
	Check("slot 43: speed 2's pace", Game::Network::MaxAhead == 30 && session.PrecalcMaxAhead == 0);
	Check("slot 43: no ping, no frame rate", session.PrecalcDesiredFrameRate == 0);
	Check("slot 43: the event queues emptied", EventClass::DoList.Count == 0 && EventClass::OutList.Count == 0);
	Check("slot 43: pregame setup ran", session.MPlayerCount == 2 && session.CommProtocol == 2
		&& scenario.TechLevel == -1);
	WinsockInterfaceClass::Instance = nullptr;
	ToolTipManager::GameInstance = nullptr;
	if constexpr (Fixes::Enabled) {
		session.idxSide = 0;
		mode.vt_entry_AC();
		Check("slot 43: no Winsock interface, no tool tip manager (fix)", session.idxSide == 3
			&& session.MPlayerCount == 2);
	}

	session.MultiMission.Clear();
	NodeNameType::Array.Clear();
}

} // namespace

int main()
{
	auto scenario = std::make_unique<ScenarioClass>();
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = scenario.get();
	Chat chat;
	WOL::IChat * const savedChat = WOL::Chat;
	WOL::Chat = &chat;
	Install_Messages();
	{
		Book book;
		TestSendOptions(chat);
		TestSlot24(chat);
		TestSlot19(*scenario);
		TestSlots40And43(*scenario);
	}
	Platform::SendMessageHandler = nullptr;
	WOL::Chat = savedChat;
	ScenarioClass::Instance = savedScenario;
	if (failures == 0) {
		std::printf("w23a_m_coop: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
