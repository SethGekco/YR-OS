// The developer game start (WOL::Start_Developer_Game, 0x7970D0, wave 25b)
// and the GetComputerNameA shim it reads (wol/wolplatformshims.h). Three
// machines through the shim's handler:
//   "steve-t3" (case ignored): PotatoToo, Ol Cruddy, Potato; the worst
//   ping 1200 (PingTimes 700, 1200, 50 kept: MPlayerCount 3 at the start,
//   the test nodes write PingTimes 3 to 5): LatencyFudge 2, the timing
//   1200 * 60 / 1000 = 72, 72 + 72 * 120 / 100 = 158: SetTiming(158, -1,
//   1264); PrecalcMaxAhead (30 + 15) / 10 * 10 = 40, the frame rate 30;
//   "STEVE-T2": Potato, Ol Cruddy, PotatoToo; MPlayerCount 0, the nodes'
//   PingTimes 100: LatencyFudge 1, 6 + 7 = 13: SetTiming(13, -1, 104);
//   PrecalcMaxAhead 0, the frame rate 0;
//   "OTHER": Ol Cruddy, Potato, PotatoToo; PingTimes 1000, 0, 0: "Ping
//   times not available", the timing untouched, the frame rate 0.
// Each: WOLGameID and Tournament 0, ResultsSKU ProductSKU, PlayerName the
// nick, the old nodes deleted, slot 12 once and slot 11 twice with
// "xxx.xxx.xxx.xxx" and port 0, GamePhase 2, the host PotatoToo with ID
// -1, the router PotatoToo's address, the options (side 0, seed 1, tech
// 10, 10 units, 10000 credits, no fog, bridges, crates, redeploy, allies,
// no truce, bases, no flag, no computers, short game, super weapons, no
// building off allies, multi-engineer), scenario 1 chosen (its file name,
// the scenario's TechLevel 1), game speed 2 in both places, MaxAhead 30,
// MaxMaxAhead 30, FrameSendRate 5, the statistics cleared, the route
// server port 1237, frame 0, the squads empty, and Pregame_Setup's
// MPlayerCount 3 and CommProtocol 2. The shim without a handler: the
// host's name upper-cased, at most 15 characters; a buffer too small 0
// and the size needed. Expected values by hand from the disassembly. The
// scenario file is written in the test's own directory.
// VERIFIES 0x7970D0
#include "w24u_b_standins.h"

#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "runtime/wstring.h"
#include "scenario/scenarioclass.h"
#include "session/multimission.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/netshare.h"
#include "winsock/winsockinterfaceclass.h"
#include "wol/gamestart.h"
#include "wol/ladders.h"
#include "wol/options.h"
#include "wol/wolplatformshims.h"

#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include <sys/stat.h>
#include <unistd.h>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The broadcast addresses forgotten (slot 12) and added (slot 11).
struct Broadcasts : WinsockInterfaceClass
{
	int Forgets = 0;
	std::vector<std::pair<std::string, unsigned short>> Adds;
	void Slot_11(char const * address, unsigned short port) override { Adds.emplace_back(address, port); }
	void Slot_12() override { ++Forgets; }
};

char const * Machine = "";

int Name(char * buffer, unsigned * size)
{
	std::strcpy(buffer, Machine);
	*size = static_cast<unsigned>(std::strlen(Machine));
	return 1;
}

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

std::vector<std::string> Node_Names()
{
	std::vector<std::string> names;
	for (int i = 0; i < NodeNameType::Array.Count; ++i) {
		names.push_back(Narrow(NodeNameType::Array.Items[i]->Name));
	}
	return names;
}

struct Case
{
	char const * Machine;
	int Players;   // MPlayerCount at the start
	int Pings[3];  // PingTimes 0 to 2 at the start
	std::vector<std::string> Order;
	int Fudge;
	unsigned Retry; // 0: the timing untouched
	int MaxAhead;
	int FrameRate;
};

void Run(Case const & c, Broadcasts & broadcasts)
{
	SessionClass & session = SessionClass::Instance;
	GameOptionsType & config = session.Config;
	Machine = c.Machine;
	session.MPlayerCount = c.Players;
	for (int i = 0; i < 3; ++i) {
		WOL::PingTimes[i] = c.Pings[i];
	}
	broadcasts.Forgets = 0;
	broadcasts.Adds.clear();
	WOL::WOLGameID = 5;
	WOL::Tournament = 2;
	WOL::ResultsSKU = -1;
	WOL::GamePhase = 0;
	WOL::PlayerName[0] = 0;
	std::strcpy(WOL::Squad1, "x");
	std::strcpy(WOL::Squad2, "y");
	IPXManagerClass::Instance.RetryDelta = 77;
	IPXManagerClass::Instance.MaxRetries = 77;
	IPXManagerClass::Instance.Timeout = 77;
	session.MPStats[2].Resends = 9;
	RouteServer::Port = 0;
	Unsorted::CurrentFrame = 9;
	Unsorted::Seed = 7;
	Unsorted::TechLevel = 3;
	session.idxSide = 4;
	session.MasterPlayerID = 6;
	config.Money = 1;
	config.FogOfWar = true;
	config.HarvesterTruce = true;
	config.ScenarioIndex = 0;
	config.GameSpeed = 6;
	GameOptionsClass::Instance.GameSpeed = 6;

	WOL::Start_Developer_Game();

	std::string const name = c.Machine;
	Check((name + ": the ids").c_str(), WOL::WOLGameID == 0 && WOL::Tournament == 0
		&& WOL::ResultsSKU == static_cast<int>(WOL::ProductSKU));
	Check((name + ": the player's name").c_str(), std::strcmp(WOL::PlayerName, "Tester") == 0);
	Check((name + ": the nodes' order").c_str(), Node_Names() == c.Order);
	Check((name + ": the broadcast addresses").c_str(), broadcasts.Forgets == 1 && broadcasts.Adds.size() == 2
		&& broadcasts.Adds[0] == std::make_pair(std::string("xxx.xxx.xxx.xxx"), static_cast<unsigned short>(0))
		&& broadcasts.Adds[1] == broadcasts.Adds[0]);
	Check((name + ": GamePhase 2").c_str(), WOL::GamePhase == 2);
	Check((name + ": the host").c_str(), Narrow(session.MasterPlayerName) == "PotatoToo" && session.MasterPlayerID == -1);
	unsigned char network[4] = {9, 9, 9, 9};
	unsigned char node[6] = {};
	session.RouterAddress.Get(network, node);
	Check((name + ": the router PotatoToo").c_str(), node[0] == 10 && node[1] == 2 && node[2] == 0x50 && node[3] == 0xFA
		&& network[0] == 0);
	Check((name + ": the options").c_str(), session.idxSide == 0 && Unsorted::Seed == 1 && Unsorted::TechLevel == 10
		&& config.UnitCount == 10 && config.Money == 10000 && !config.FogOfWar && config.BridgeDestruction
		&& config.Crates && config.MCVRedeploy && config.AlliesAllowed && !config.HarvesterTruce && config.Bases
		&& !config.CaptureTheFlag && config.AIPlayers == 0 && config.AIDifficulty == 0 && config.ShortGame
		&& config.SWAllowed && !config.BuildOffAlly && config.MultiEngineer);
	Check((name + ": scenario 1 chosen").c_str(), config.ScenarioIndex == 1
		&& std::strcmp(session.ScenarioFilename, "w25wdev.map") == 0 && ScenarioClass::Instance->TechLevel == 1);
	Check((name + ": game speed 2").c_str(), config.GameSpeed == 2 && GameOptionsClass::Instance.GameSpeed == 2);
	Check((name + ": the speed's timing").c_str(), Game::Network::MaxAhead == 30 && session.MaxMaxAhead == 30
		&& Game::Network::FrameSendRate == 5);
	Check((name + ": LatencyFudge").c_str(), Game::Network::LatencyFudge == c.Fudge);
	if (c.Retry == 0) {
		Check((name + ": the timing untouched").c_str(), IPXManagerClass::Instance.RetryDelta == 77
			&& IPXManagerClass::Instance.MaxRetries == 77 && IPXManagerClass::Instance.Timeout == 77);
	} else {
		Check((name + ": the timing").c_str(), IPXManagerClass::Instance.RetryDelta == c.Retry
			&& IPXManagerClass::Instance.MaxRetries == 0xFFFFFFFFu && IPXManagerClass::Instance.Timeout == c.Retry * 8);
	}
	Check((name + ": PrecalcMaxAhead").c_str(), session.PrecalcMaxAhead == c.MaxAhead);
	Check((name + ": the frame rate").c_str(), session.PrecalcDesiredFrameRate == c.FrameRate);
	Check((name + ": the statistics cleared").c_str(), session.MPStats[2].Resends == 0);
	Check((name + ": the route server port").c_str(), RouteServer::Port == 0x4D5);
	Check((name + ": frame 0, no squads").c_str(), Unsorted::CurrentFrame == 0 && WOL::Squad1[0] == 0
		&& WOL::Squad2[0] == 0);
	Check((name + ": Pregame_Setup").c_str(), session.MPlayerCount == 3 && session.CommProtocol == 2);
}

void TestShimDefault()
{
	char host[256] = {};
	if (gethostname(host, sizeof(host) - 1) != 0) {
		host[0] = 0;
	}
	std::string expected(host);
	if (expected.size() > 15) {
		expected.resize(15);
	}
	for (char & letter : expected) {
		letter = static_cast<char>(std::toupper(static_cast<unsigned char>(letter)));
	}
	char buffer[0x3F8];
	unsigned size = 0x3F7;
	Check("shim: the host's name", Platform::Get_Computer_Name(buffer, &size) == 1 && buffer == expected
		&& size == expected.size());
	unsigned small = 0;
	Check("shim: too small 0, the size needed", Platform::Get_Computer_Name(buffer, &small) == 0
		&& small == expected.size() + 1);
}

} // namespace

int main()
{
	TestShimDefault();
	mkdir("w25w_devstart.d", 0755);
	if (chdir("w25w_devstart.d") != 0) {
		std::printf("FAIL cannot enter w25w_devstart.d\n");
		return 1;
	}
	if (std::FILE * const file = std::fopen("w25wdev.map", "wb")) {
		std::fputs("[Basic]\n", file);
		std::fclose(file);
	}
	SessionClass & session = SessionClass::Instance;
	auto * const first = new MultiMission();
	std::strcpy(first->FileName, "w25wnone.map");
	auto * const second = new MultiMission();
	std::strcpy(second->FileName, "w25wdev.map");
	char16_t const description[] = u"Dev map";
	for (int i = 0; description[i] != 0; ++i) {
		second->Description[i] = description[i];
	}
	session.MultiMission.AddItem(first);
	session.MultiMission.AddItem(second);
	// The game's scenario object (NetShare::Choose_Scenario and
	// Pregame_Setup write into it).
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	auto * const broadcasts = new Broadcasts; // large: not on the stack
	WinsockInterfaceClass * const savedInterface = WinsockInterfaceClass::Instance;
	WinsockInterfaceClass::Instance = broadcasts;
	Wstring nick("Tester");
	InitialValues::g_b73e40 = nick;
	Platform::ComputerNameHandler = &Name;

	Run({"steve-t3", 3, {700, 1200, 50}, {"PotatoToo", "Ol Cruddy", "Potato"}, 2, 158, 40, 30}, *broadcasts);
	Run({"STEVE-T2", 0, {0, 0, 0}, {"Potato", "Ol Cruddy", "PotatoToo"}, 1, 13, 0, 0}, *broadcasts);
	Run({"OTHER", 3, {1000, 0, 0}, {"Ol Cruddy", "Potato", "PotatoToo"}, 1, 0, 0, 0}, *broadcasts);

	Platform::ComputerNameHandler = nullptr;
	NetShare::DeleteNodes(NodeNameType::Array);
	WinsockInterfaceClass::Instance = savedInterface;
	delete broadcasts;
	ScenarioClass::Instance = savedScenario;
	std::remove("w25wdev.map");
	if (chdir("..") != 0) {
		std::printf("FAIL cannot leave w25w_devstart.d\n");
		return 1;
	}
	if (failures == 0) {
		std::printf("w25w_devstart: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
