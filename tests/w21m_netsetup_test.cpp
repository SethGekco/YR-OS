// Wave 21b (middle range): the network's set-up for a lobby's game. The
// internet game's network brought up again (NetShare::Init_Network, the
// WOL code's forwarder 0x52F3F0), the pregame set-up (Pregame_Setup, the
// forwarder 0x5E7460) and the LAN lobby's game options as text
// (LAN_Options_Text, 0x5DBB60).
//
// Expected values by hand from the disassembly. The interface's sockets go
// through the platform's WSOCK32 stand-ins without handlers (every call
// fails: the socket does not open, the listening is refused); the
// settings file RA2MD.INI is written in this test's own directory
// (w21m_netsetup.d). The house types' reread (slot 25 of each) is not
// observed: HouseTypeClass::Array is empty here. The map description is
// packed by Wstring::PackedFromWide (0x7B82E0; a seam answered "Desc"
// until wave 22w), the expected text built around its answer.
// VERIFIES 0x52F3F0
// VERIFIES 0x5E7460
// VERIFIES 0x5DBB60
#include "event/eventclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "runtime/wstring.h"
#include "scenario/scenarioclass.h"
#include "session/netsharequery.h"
#include "session/netsharesetup.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/sessionclass.h"
#include "winsock/firewallhelperclass.h"
#include "winsock/udpinterfaceclass.h"
#include "winsock/winsockinterfaceclass.h"
#include "wol/options.h"

#include <cstdio>
#include <cstring>
#include <string>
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

// The route-server state Init_Network clears, all set to 7 (the ports to
// 9, the flags set, RouteResponse 0).
void Dirty()
{
	SessionClass & session = SessionClass::Instance;
	for (unsigned short & port : session.Ports) {
		port = 9;
	}
	session.unknown_3078 = true;
	session.unknown_306C = true;
	RouteServer::OwnPort = 0x12345678;
	session.unknown_306E = 7;
	session.unknown_308C = 7;
	session.unknown_3094 = 7;
	Game::Network::RouteResponse = 0;
	session.unknown_30A0 = 7;
	session.unknown_30A4 = 7;
	session.unknown_30A8 = 7;
	for (int & value : session.unknown_2A14) {
		value = 7;
	}
	for (int & value : session.unknown_2C14) {
		value = 7;
	}
	for (unsigned short & port : session.SendPorts) {
		port = 7;
	}
	for (int & value : session.unknown_2FF8) {
		value = 7;
	}
	session.unknown_2E14 = 7;
	session.CommProtocol = 0;
	session.InLobby = false;
	OwnerTalkClass::Instance.unknown_18 = true;
}

bool Cleared()
{
	SessionClass const & session = SessionClass::Instance;
	bool ok = !session.unknown_3078 && !session.unknown_306C && RouteServer::OwnPort == 0x12340000
		&& session.unknown_306E == 0 && session.unknown_308C == 0 && session.unknown_3094 == -1
		&& Game::Network::RouteResponse == 0x14 && session.unknown_30A0 == 0 && session.unknown_30A4 == 0
		&& session.unknown_30A8 == -1 && session.unknown_2E14 == 0;
	for (unsigned short port : session.Ports) {
		ok = ok && port == 0;
	}
	for (int value : session.unknown_2A14) {
		ok = ok && value == 0;
	}
	for (int value : session.unknown_2C14) {
		ok = ok && value == -1;
	}
	for (unsigned short port : session.SendPorts) {
		ok = ok && port == 0;
	}
	for (int value : session.unknown_2FF8) {
		ok = ok && value == 0;
	}
	return ok;
}

void TestInitNetwork()
{
	SessionClass & session = SessionClass::Instance;
	IPXManagerClass & manager = IPXManagerClass::Instance;
	CCINIClass & ini = CCINIClass::INI_RA2MD;
	FirewallHelperClass::Instance.PortPool = 0x900;

	// A LAN session: the old interface deleted, a UDP one made; the IPX
	// manager not up, so Game::Network::Init answers false.
	session.GameMode = 0;
	manager.IPXStatus = 0;
	WinsockInterfaceClass::Instance = new WinsockInterfaceClass;
	Dirty();
	session.unknown_2FF4 = 0;
	session.unknown_3018 = true;
	session.unknown_2FF0 = 1300;
	bool const lan = NetShare::Init_Network();
	Check("init network: LAN, false", !lan);
	Check("init network: a UDP interface", dynamic_cast<UDPInterfaceClass *>(WinsockInterfaceClass::Instance) != nullptr);
	Check("init network: CommProtocol 2, InLobby", session.CommProtocol == 2 && session.InLobby);
	Check("init network: the timing", manager.RetryDelta == 0x1E && manager.MaxRetries == -1 && manager.Timeout == 600);
	Check("init network: the route state cleared", Cleared());
	Check("init network: the route server's records reset", !OwnerTalkClass::Instance.unknown_18);
	Check("init network: the port base seven on, the flag cleared", session.unknown_2FF0 == 1307 && !session.unknown_3018);
	Check("init network: RA2MD.INI's PortBase and PortPool", ini.ReadInteger("MultiPlayer", "PortBase", 0) == 1307
		&& ini.ReadInteger("MultiPlayer", "PortPool", 0) == 0x900);
	struct stat info {};
	Check("init network: RA2MD.INI written", stat("RA2MD.INI", &info) == 0 && info.st_size > 0);

	// The port base wraps to 1250 at 1950 or more.
	session.unknown_2FF0 = 1943;
	session.unknown_3018 = true;
	NetShare::Init_Network();
	Check("init network: 1950 wraps to 1250", session.unknown_2FF0 == 1250 && !session.unknown_3018);
	session.unknown_2FF0 = 1942;
	session.unknown_3018 = true;
	NetShare::Init_Network();
	Check("init network: 1949 kept", session.unknown_2FF0 == 1949);
	// Without the flag: unchanged; a fixed base (+0x2FF4) wins.
	NetShare::Init_Network();
	Check("init network: no flag, unchanged", session.unknown_2FF0 == 1949);
	session.unknown_2FF4 = 2000;
	session.unknown_3018 = true;
	NetShare::Init_Network();
	Check("init network: the fixed base", session.unknown_2FF0 == 2000 && session.unknown_3018
		&& ini.ReadInteger("MultiPlayer", "PortBase", 0) == 2000);
	session.unknown_2FF4 = 0;

	// No interface before: one is made all the same.
	delete WinsockInterfaceClass::Instance;
	WinsockInterfaceClass::Instance = nullptr;
	NetShare::Init_Network();
	Check("init network: made from none", dynamic_cast<UDPInterfaceClass *>(WinsockInterfaceClass::Instance) != nullptr);

	// An internet game: the manager comes up (the interface is there), true.
	session.GameMode = 4;
	Dirty();
	Check("init network: internet, true", NetShare::Init_Network() && manager.Listening == 1 && Cleared()
		&& manager.GlobalChannel != nullptr && manager.GlobalChannel->RetryDelta == 0x1E);
	session.GameMode = 0;
	delete WinsockInterfaceClass::Instance;
	WinsockInterfaceClass::Instance = nullptr;
}

NodeNameType me{};
NodeNameType ann{};

void Set_Player(NodeNameType & node, char16_t const * name, int country, int color, int start, int team)
{
	node = NodeNameType{};
	int i = 0;
	for (; name[i] != 0; ++i) {
		node.Name[i] = name[i];
	}
	node.Name[i] = 0;
	node.Country = country;
	node.InitialCountry = -1;
	node.Color = color;
	node.InitialColor = -1;
	node.StartPoint = start;
	node.InitialStartPoint = -1;
	node.Team = team;
	node.InitialTeam = -1;
}

void TestPregame()
{
	SessionClass & session = SessionClass::Instance;
	ScenarioClass scenario;
	ScenarioClass * const saved = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	Set_Player(me, u"Me", 1, 2, 3, 0);
	Set_Player(ann, u"Ann", 4, 5, 6, 1);
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&me);
	NodeNameType::Array.AddItem(&ann);
	session.Config.ScenarioIndex = 7;
	session.Config.GameSpeed = 4;
	session.Config.BridgeDestruction = true;
	session.Config.HarvesterTruce = false;
	session.CommProtocol = 0;
	session.MPlayerCount = 0;
	Unsorted::CurrentFrame = 99;
	EventClass::SpecialFlags = 0xFFFFFFFFu;
	NetShare::Pregame_Setup();
	Check("pregame: the scenario's TechLevel", scenario.TechLevel == 7);
	Check("pregame: frame 0, two players, the speed, CommProtocol 2", Unsorted::CurrentFrame == 0
		&& session.MPlayerCount == 2 && GameOptionsClass::Instance.GameSpeed == 4 && session.CommProtocol == 2);
	Check("pregame: bridges on, no truce", EventClass::SpecialFlags == 0xFFFFF7FFu);
	session.Config.BridgeDestruction = false;
	session.Config.HarvesterTruce = true;
	EventClass::SpecialFlags = 0;
	NetShare::Pregame_Setup();
	Check("pregame: no bridges, truce", EventClass::SpecialFlags == 0x8C0u);
	session.Config.BridgeDestruction = true;
	EventClass::SpecialFlags = 0x12340000u;
	NetShare::Pregame_Setup();
	Check("pregame: both, the high bits kept", EventClass::SpecialFlags == 0x123488C0u);
	session.Config.HarvesterTruce = false;
	session.Config.BridgeDestruction = false;
	ScenarioClass::Instance = saved;
	NodeNameType::Array.Clear();
}

void TestLanOptions()
{
	SessionClass & session = SessionClass::Instance;
	GameOptionsType & config = session.Config;
	Unsorted::Seed = 11;
	GameOptionsClass::Instance.GameSpeed = 2;
	GameOptionsClass::Instance.CampDifficulty = 1;
	config.GameSpeed = 3;
	config.Money = 10000;
	config.UnitCount = 5;
	config.ShortGame = true;
	config.SWAllowed = false;
	config.BuildOffAlly = true;
	config.MCVRedeploy = true;
	config.Crates = false;
	config.MPModeIndex = 1;
	session.ScenarioMaxPlayers = 4;
	session.unknown_8D0 = true;
	session.unknown_8CC = 9;
	std::strcpy(session.ScenarioFilename, "map.map");
	std::strcpy(session.unknown_8AA, "seed");
	Set_Player(me, u"Me", 1, 2, 3, 0);
	Set_Player(ann, u"Ann", -3, 5, 6, 1);
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&me);
	NodeNameType::Array.AddItem(&ann);
	AISlotsStruct & slots = config.AISlots;
	for (int i = 0; i < 8; ++i) {
		slots.Difficulties[i] = i;
		slots.Countries[i] = i == 2 ? -3 : 10 + i;
		slots.Colors[i] = 20 + i;
		slots.Starts[i] = 30 + i;
		slots.Allies[i] = -1;
	}
	WideWstring const wide(reinterpret_cast<WideChar const *>(config.MapDescription));
	Wstring const packed = Wstring::PackedFromWide(wide);
	std::string const description = packed.PeekBuffer() != nullptr ? packed.PeekBuffer() : "";

	char text[0x208] = {};
	NetShare::LAN_Options_Text(text);
	std::string const expected = "11,2,3,10000,5,1,0,1,1,0,1,1," + description + ",4,1,9,map.map,seed:"
		"Me,1,2,3,0,0,0,0,Ann,-3,5,6,1,0,0,0:@:"
		"0,10,20,30,-1,1,11,21,31,-1,2,-1,22,32,-1,3,13,23,33,-1,"
		"4,14,24,34,-1,5,15,25,35,-1,6,16,26,36,-1,7,17,27,37,-1,";
	Check("LAN options: the text", text == expected && !description.empty());
	if (text != expected) {
		std::printf("  got      [%s]\n  expected [%s]\n", text, expected.c_str());
	}
	Check("LAN options: the players' part kept", std::string(NetShare::LANOptionsPlayerText)
		== expected.substr(expected.find("Me,")));

	// No nodes: no ':' written for them (the executable's lands in the
	// padding before the text); the text written over (sprintf), not added
	// to.
	NodeNameType::Array.Clear();
	NetShare::LAN_Options_Text(text);
	Check("LAN options: no nodes", std::string(text).find("seed:@:0,10,") != std::string::npos);
	if constexpr (Fixes::Enabled) {
		// A long text stops at the caller's 0x208 bytes (the executable
		// writes past them).
		char long_name[0x200];
		std::memset(long_name, 'x', sizeof long_name - 1);
		long_name[sizeof long_name - 1] = 0;
		std::strncpy(session.ScenarioFilename, long_name, sizeof session.ScenarioFilename - 1);
		char bounded[0x210];
		std::memset(bounded, '#', sizeof bounded);
		NetShare::LAN_Options_Text(bounded);
		Check("LAN options: bounded (fix)", std::strlen(bounded) == 0x207 && bounded[0x208] == '#');
	}
	session.ScenarioFilename[0] = 0;
	session.unknown_8AA[0] = 0;
}

} // namespace

int main()
{
	mkdir("w21m_netsetup.d", 0755);
	if (chdir("w21m_netsetup.d") != 0) {
		std::printf("FAIL cannot enter w21m_netsetup.d\n");
		return 1;
	}
	TestInitNetwork();
	TestPregame();
	TestLanOptions();
	if (chdir("..") != 0) {
		std::printf("FAIL cannot leave w21m_netsetup.d\n");
		return 1;
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
