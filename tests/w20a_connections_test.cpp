// The session's connections made at the start of a network game
// (SessionClass::CreateConnections) (wave 20a). Expected values worked out
// by hand from the pseudocode and the disassembly: only LAN (3) and
// Internet (4) games; each player's house must carry the player's name
// (case ignored); the player named MasterPlayerName is the master (its
// house index, the route server's address its node's); a house's IPAddress
// is its node address's first four bytes, high byte first; every player
// but the first (node 0, this computer) gets a connection and a Time of
// -1; the eight PortProbeTimes take the TickStopwatch's reading; only an
// Internet game with UseRouter uses the route server.
// VERIFIES 0x697B70
#include "game/globals.h"
#include "house/houseclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "messagelist/messagelistclass.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/sessionclass.h"
#include "winsock/udpinterfaceclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void SetWide(WideChar * target, int size, char const * text)
{
	int i = 0;
	for (; text[i] != 0 && i < size - 1; ++i) {
		target[i] = static_cast<WideChar>(text[i]);
	}
	target[i] = 0;
}

bool Text(WideChar const * text, char const * expected)
{
	int i = 0;
	for (; expected[i] != 0; ++i) {
		if (text[i] != static_cast<WideChar>(expected[i])) {
			return false;
		}
	}
	return text[i] == 0;
}

void SetNode(NodeNameType & node, char const * name, int house, int clan, unsigned char const (&network)[4],
	unsigned char const (&address)[6])
{
	node = NodeNameType{};
	SetWide(node.Name, 20, name);
	IPXAddressClass ipx(network, address, 0);
	std::memcpy(node.Address, &ipx, sizeof ipx);
	node.HouseIndex = house;
	node.Clan = clan;
	node.Time = 5;
}

// The houses (lent to HouseClass::ArrayItems; never destroyed: the test
// doubles' destructor is the game's).
HouseClass * Houses[3] = {};

void ResetHouses()
{
	for (int i = 0; i < 3; ++i) {
		Houses[i]->IPAddress = 0x5A5A;
		Houses[i]->TournamentTeamID = -9;
		Houses[i]->LostConnection = true;
	}
}

void DeleteConnections()
{
	IPXManagerClass & manager = IPXManagerClass::Instance;
	for (int i = 0; i < manager.NumConnections; ++i) {
		delete manager.Connection[i];
		manager.Connection[i] = nullptr;
	}
	manager.NumConnections = 0;
}

unsigned char const NetA[4] = {1, 2, 3, 4};
unsigned char const NodeA[6] = {10, 20, 30, 40, 50, 60};
unsigned char const NetB[4] = {5, 6, 7, 8};
unsigned char const NodeB[6] = {192, 168, 0, 7, 0x1F, 0x90};
unsigned char const NetC[4] = {9, 9, 9, 9};
unsigned char const NodeC[6] = {0xAB, 0xCD, 0xEF, 0x01, 0, 0};

NodeNameType Host;
NodeNameType Guest;
NodeNameType Third;

void Lobby()
{
	// Node 0 (this computer) has house 2, node 1 house 0, node 2 house 1.
	SetNode(Host, "Host", 2, 11, NetA, NodeA);
	SetNode(Guest, "Guest", 0, 22, NetB, NodeB);
	SetNode(Third, "Third", 1, 33, NetC, NodeC);
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&Host);
	NodeNameType::Array.AddItem(&Guest);
	NodeNameType::Array.AddItem(&Third);
	SetWide(Houses[2]->UIName, 21, "HOST"); // the case is ignored
	SetWide(Houses[0]->UIName, 21, "Guest");
	SetWide(Houses[1]->UIName, 21, "third");
	ResetHouses();
}

void TestNotNetwork()
{
	SessionClass & session = SessionClass::Instance;
	Lobby();
	for (int mode : {0, 1, 2, 5}) {
		session.GameMode = mode;
		Check("not a network game: false", !session.CreateConnections());
	}
	Check("not a network game: nothing touched", Houses[0]->IPAddress == 0x5A5A && Guest.Time == 5
		&& IPXManagerClass::Instance.NumConnections == 0);
}

void TestLan()
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 3;
	Lobby();
	SetWide(session.MasterPlayerName, 21, "guest");
	session.MasterPlayerID = -1;
	unsigned char const stale[6] = {0xEE, 0xEE, 0xEE, 0xEE, 0xEE, 0xEE};
	unsigned char const staleNet[4] = {0xEE, 0xEE, 0xEE, 0xEE};
	RouteServer::Address.Set(staleNet, stale, 0);
	TickStopwatch::Instance.Started = -1; // stopped: its value is what it gathered
	TickStopwatch::Instance.Accumulated = 4321;
	for (int & time : session.PortProbeTimes) {
		time = 0;
	}
	Game::Network::UseRouteServer = true;
	session.UseRouter = true; // not an Internet game: no route server all the same

	Check("lan: true", session.CreateConnections());
	Check("lan: the master's house index", session.MasterPlayerID == 0);
	Check("lan: the route server at the master's address", std::memcmp(RouteServer::Address.NetworkNumber, NetB, 4) == 0
		&& std::memcmp(RouteServer::Address.NodeAddress, NodeB, 6) == 0);
	Check("lan: the clans", Houses[2]->TournamentTeamID == 11 && Houses[0]->TournamentTeamID == 22
		&& Houses[1]->TournamentTeamID == 33);
	Check("lan: the addresses, high byte first", static_cast<unsigned>(Houses[2]->IPAddress) == 0x0A141E28u
		&& static_cast<unsigned>(Houses[0]->IPAddress) == 0xC0A80007u
		&& static_cast<unsigned>(Houses[1]->IPAddress) == 0xABCDEF01u);
	Check("lan: no connection lost", !Houses[0]->LostConnection && !Houses[1]->LostConnection
		&& !Houses[2]->LostConnection);
	IPXManagerClass & manager = IPXManagerClass::Instance;
	Check("lan: a connection for each other player", manager.NumConnections == 2);
	if (manager.NumConnections == 2) {
		IPXConnClass const * const first = manager.Connection[0];
		IPXConnClass const * const second = manager.Connection[1];
		Check("lan: Guest's connection", first->ID == 0 && Text(first->Name, "Guest")
			&& std::memcmp(first->Address.NodeAddress, NodeB, 6) == 0);
		Check("lan: Third's connection", second->ID == 1 && Text(second->Name, "Third")
			&& std::memcmp(second->Address.NodeAddress, NodeC, 6) == 0);
	}
	Check("lan: the other players' times -1, this one's kept", Guest.Time == -1 && Third.Time == -1 && Host.Time == 5);
	bool probes = true;
	for (int time : session.PortProbeTimes) {
		probes = probes && time == 4321;
	}
	Check("lan: the port probe times", probes);
	Check("lan: no route server", !Game::Network::UseRouteServer);
	DeleteConnections();
}

void TestWrongName()
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 3;
	Lobby();
	SetWide(Houses[0]->UIName, 21, "Somebody"); // Guest's house
	Check("wrong name: false", !session.CreateConnections());
	// Node 0 was done before node 1 was found wrong.
	Check("wrong name: node 0 done", static_cast<unsigned>(Houses[2]->IPAddress) == 0x0A141E28u
		&& !Houses[2]->LostConnection);
	Check("wrong name: node 1 not", Houses[0]->IPAddress == 0x5A5A && Houses[0]->LostConnection
		&& Guest.Time == 5 && IPXManagerClass::Instance.NumConnections == 0);
}

void TestInternet()
{
	SessionClass & session = SessionClass::Instance;
	IPXManagerClass & manager = IPXManagerClass::Instance;
	session.GameMode = 4;

	// Without UseRouter: no route server.
	Lobby();
	session.UseRouter = false;
	Game::Network::UseRouteServer = true;
	Check("internet, no router: true", session.CreateConnections());
	Check("internet, no router: no route server", !Game::Network::UseRouteServer && manager.NumConnections == 2);
	DeleteConnections();

	// With UseRouter, this computer not the master (Guest's house 0 is):
	// the route server kept. No IPXStatus: no connections are made (nor
	// the multicast one).
	Lobby();
	unsigned char const ipxStatus = manager.IPXStatus;
	manager.IPXStatus = 0;
	session.UseRouter = true;
	session.unknown_308C = 7;
	session.unknown_3094 = 7;
	Game::Network::RouteResponse = 0;
	unsigned char const dirty[6] = {1, 1, 1, 1, 1, 1};
	unsigned char const dirtyNet[4] = {1, 1, 1, 1};
	UDPInterfaceClass::LoopbackAddress.Set(dirtyNet, dirty, 0);
	HouseClass * const current = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = Houses[2];
	Check("internet, router: true", session.CreateConnections());
	unsigned char const zeros[6] = {};
	Check("internet, router: the loopback address cleared",
		std::memcmp(UDPInterfaceClass::LoopbackAddress.NetworkNumber, zeros, 4) == 0
		&& std::memcmp(UDPInterfaceClass::LoopbackAddress.NodeAddress, zeros, 6) == 0);
	Check("internet, router: the route server on", Game::Network::UseRouteServer);
	Check("internet, router: the router's words", session.unknown_308C == 0 && session.unknown_3094 == -1
		&& Game::Network::RouteResponse == 20);
	Check("internet, router: no connections without IPXStatus", manager.NumConnections == 0
		&& manager.MulticastConnection == nullptr);
	HouseClass::CurrentPlayer = current;
	manager.IPXStatus = ipxStatus;
	Game::Network::UseRouteServer = false;
	session.UseRouter = false;
}

} // namespace

int main()
{
	for (int i = 0; i < 3; ++i) {
		Houses[i] = new HouseClass();
		Houses[i]->ArrayIndex = i;
	}
	HouseClass ** const items = HouseClass::ArrayItems;
	int const count = HouseClass::ArrayCount;
	HouseClass::ArrayItems = Houses;
	HouseClass::ArrayCount = 3;
	IPXManagerClass & manager = IPXManagerClass::Instance;
	unsigned char const ipxStatus = manager.IPXStatus;
	unsigned const packets = manager.Pvt_NumPackets;
	unsigned const length = manager.Pvt_MaxPacketLen;
	manager.IPXStatus = 1;
	manager.Pvt_NumPackets = 4;
	manager.Pvt_MaxPacketLen = 64;

	TestNotNetwork();
	TestLan();
	TestWrongName();
	TestInternet();

	manager.IPXStatus = ipxStatus;
	manager.Pvt_NumPackets = packets;
	manager.Pvt_MaxPacketLen = length;
	OwnerTalkClass::Instance.Connections.Clear();
	NodeNameType::Array.Clear();
	HouseClass::ArrayItems = items;
	HouseClass::ArrayCount = count;
	SessionClass::Instance.GameMode = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
