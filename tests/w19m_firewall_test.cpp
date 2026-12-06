// The firewall helper's detection (wave 19b, middle range):
// FirewallHelperClass::Detect_Behavior (the user's source port, the
// mangler names looked up and counted, no mangling, the second mangler,
// the allocation patterns found and not found, a port that does not open,
// the per-destination test), Port_Allocation_Delta (every branch) and
// Next_Mangled_Port (nothing detected, the server list's mangler, each
// formula and the wraps, no socket, no host, no answer). The IPX manager
// is up with a stand-in global channel that answers each query at once
// from a model NAT (the query's destination host and port and the port it
// came from, read at +0x35, give the port the mangler sees); a UDP
// interface whose spare-socket slots record their calls before doing their
// own work; gethostbyname answered from a table. The game is an internet
// one (GameMode 4) in the lobby, so Game::CallBack's channel service stops
// at its lobby test. Expected values by hand from the disassembly.
#include "ini/cciniclass.h"
#include "ipx/commbufferclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "platform/winsock.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "runtime/fixes.h"
#include "winsock/firewallhelperclass.h"
#include "winsock/udpinterfaceclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <tuple>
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

// A query as the channel was asked to send it.
struct Query
{
	int Host;            // the destination's last address byte
	unsigned short To;   // the destination port
	unsigned short From; // the port the query says it came from (+0x35)
	int Id;
	bool operator==(Query const & other) const
	{
		return Host == other.Host && To == other.To && From == other.From && Id == other.Id;
	}
};

std::vector<Query> Queries;
std::function<unsigned short(Query const &)> Nat; // 0: no answer

struct Channel : IPXGlobalConnClass
{
	Channel() : IPXGlobalConnClass(4, 4, 0x200, 0xAA04, 0x2222) {}

	int Send_Packet(void const * buf, int, IPXAddressClass const * address, int, unsigned short port, int id) override
	{
		unsigned short from = 0;
		std::memcpy(&from, static_cast<unsigned char const *>(buf) + 0x35, 2);
		Query const query{address->NodeAddress[3], port, from, id};
		Queries.push_back(query);
		unsigned short const seen = Nat ? Nat(query) : 0;
		Received.clear();
		if (seen != 0) {
			std::vector<unsigned char> bytes(0x38, 0);
			int const command = 0x2C;
			std::memcpy(bytes.data(), &command, 4);
			std::memcpy(bytes.data() + 0x2F, &seen, 2);
			std::memcpy(bytes.data() + 0x35, &from, 2);
			Received.push_back(bytes);
			ReceivedIds.assign(1, id);
		}
		Queue->ReceiveQueued = static_cast<int>(Received.size());
		return 1;
	}
	int Get_Packet(int index, void * buf, int * buflen, IPXAddressClass *, unsigned short * productid,
		int * id) override
	{
		if (index < 0 || index >= static_cast<int>(Received.size())) {
			return 0;
		}
		std::vector<unsigned char> const & bytes = Received[static_cast<std::size_t>(index)];
		std::memcpy(buf, bytes.data(), bytes.size());
		*buflen = static_cast<int>(bytes.size());
		*productid = 0xAA04;
		*id = ReceivedIds[static_cast<std::size_t>(index)];
		return 1;
	}
	void Mark_Read(int) override {}

	std::vector<std::vector<unsigned char>> Received;
	std::vector<int> ReceivedIds;
};

Channel * channel = nullptr;

std::string Hex(char const * what, unsigned short port)
{
	char text[32];
	std::snprintf(text, sizeof text, "%s %x", what, port);
	return text;
}

// The UDP interface: each spare-socket call and StartListening noted, then
// the class's own work (a refused port fails before it).
struct RecordingUdp : UDPInterfaceClass
{
	bool Open_Spare_Socket(unsigned short port) override
	{
		Calls.push_back(Hex("open", port));
		if (Refused && Refused(port)) {
			return false;
		}
		return UDPInterfaceClass::Open_Spare_Socket(port);
	}
	void Close_Spare_Socket(unsigned short port) override
	{
		Calls.push_back(Hex("close", port));
		UDPInterfaceClass::Close_Spare_Socket(port);
	}
	bool StartListening() override
	{
		Calls.push_back("listen");
		return UDPInterfaceClass::StartListening();
	}

	std::vector<std::string> Calls;
	std::function<bool(unsigned short)> Refused;
};

RecordingUdp * udp = nullptr;

// The ports the interface still has spare sockets on.
std::vector<unsigned short> Spare_Ports()
{
	std::vector<unsigned short> ports;
	for (int i = 0; i < udp->NextSpareSocket; ++i) {
		ports.push_back(static_cast<unsigned short>(udp->SpareSocketPorts[i]));
	}
	return ports;
}

// gethostbyname: the table's names, each with one address; null for
// others.
std::map<std::string, unsigned> Hosts;
std::vector<std::string> Asked;

Platform::WinsockHost * Lookup(char const * name)
{
	Asked.push_back(name);
	auto const found = Hosts.find(name);
	if (found == Hosts.end()) {
		return nullptr;
	}
	static unsigned char bytes[4];
	static unsigned char * addresses[2] = {bytes, nullptr};
	static Platform::WinsockHost host;
	std::memcpy(bytes, &found->second, 4);
	host.Addresses = addresses;
	return &host;
}

unsigned Ip(int a, int b, int c, int d)
{
	unsigned char const bytes[4] = {static_cast<unsigned char>(a), static_cast<unsigned char>(b),
		static_cast<unsigned char>(c), static_cast<unsigned char>(d)};
	unsigned ip = 0;
	std::memcpy(&ip, bytes, 4);
	return ip;
}

void Default_Hosts()
{
	Hosts.clear();
	Hosts["mangler1.westwood.com"] = Ip(10, 0, 0, 1);
	Hosts["mangler2.westwood.com"] = Ip(10, 0, 0, 2);
	Hosts["mangler3.westwood.com"] = Ip(10, 0, 0, 3);
	Hosts["mangler.westwood.com"] = Ip(10, 0, 0, 4);
}

// A fresh start: the helper's words, the pool at 0x1000, the interface's
// calls and sockets, the channel, the lists.
void Fresh()
{
	FirewallHelperClass & helper = FirewallHelperClass::Instance;
	helper = FirewallHelperClass{};
	helper.PortPool = 0x1000;
	while (udp->NextSpareSocket > 0) {
		udp->UDPInterfaceClass::Close_Spare_Socket(static_cast<unsigned short>(udp->SpareSocketPorts[0]));
	}
	udp->Calls.clear();
	udp->Refused = nullptr;
	Queries.clear();
	Nat = nullptr;
	channel->Received.clear();
	channel->Queue->ReceiveQueued = 0;
	channel->Queue->SendQueued = 0;
	Asked.clear();
	Default_Hosts();
	WOL::ManglerCount = 0;
	WOL::CurrentMangler = 0;
	WOL::RouterKind = 0;
	SessionClass::Instance.unknown_301C = 0;
	SessionClass::Instance.unknown_2F48 = false;
}

// The calls of a port found free (opened and closed in the search) and
// opened again.
void Expect_Opened(std::vector<std::string> & calls, unsigned short port)
{
	calls.push_back(Hex("open", port));
	calls.push_back(Hex("close", port));
	calls.push_back(Hex("open", port));
}

// A NAT that gives each new mapping (destination host and port, source
// port; `perPort` false: the destination port not counted) the next port
// from `next`.
std::function<unsigned short(Query const &)> Counting_Nat(unsigned short next, bool perPort)
{
	auto mappings = std::make_shared<std::map<std::tuple<int, int, int>, unsigned short>>();
	auto counter = std::make_shared<unsigned short>(next);
	return [mappings, counter, perPort](Query const & query) -> unsigned short {
		auto const key = std::make_tuple(query.Host, perPort ? query.To : 0, query.From);
		auto const found = mappings->find(key);
		if (found != mappings->end()) {
			return found->second;
		}
		unsigned short const port = (*counter)++;
		(*mappings)[key] = port;
		return port;
	};
}

void TestUserPort()
{
	FirewallHelperClass & helper = FirewallHelperClass::Instance;
	Fresh();
	SessionClass::Instance.unknown_301C = 5000;
	bool changed = true;
	Check("user port: 1, unchanged, nothing asked", helper.Detect_Behavior(&changed) == 1 && !changed
		&& Asked.empty() && Queries.empty() && udp->Calls.empty());
	SessionClass::Instance.unknown_2F48 = true;
	Check("user port with the Netgear switch: 9", helper.Detect_Behavior(&changed) == 9 && !changed);
}

void TestLookups()
{
	FirewallHelperClass & helper = FirewallHelperClass::Instance;
	bool changed = true;

	// Two different addresses among the four names: 1, nothing opened.
	Fresh();
	Hosts["mangler2.westwood.com"] = Ip(10, 0, 0, 1);
	Hosts["mangler.westwood.com"] = Ip(10, 0, 0, 3);
	Check("lookups: two addresses, 1", helper.Detect_Behavior(&changed) == 1 && !changed);
	Check("lookups: the four names, then the empty fifth", Asked == std::vector<std::string>{
		"mangler1.westwood.com", "mangler2.westwood.com", "mangler3.westwood.com", "mangler.westwood.com"});
	Check("lookups: nothing opened or sent", udp->Calls.empty() && Queries.empty() && helper.PortPool == 0x1000);

	// A name not found ends the lookups.
	Fresh();
	Hosts.erase("mangler2.westwood.com");
	Check("lookups: a name not found, 1", helper.Detect_Behavior(&changed) == 1);
	Check("lookups: no more names after it", Asked == std::vector<std::string>{"mangler1.westwood.com",
		"mangler2.westwood.com"});

	// The server list's hosts first, the last one's port for all; the
	// built-in names after them by their own index.
	Fresh();
	WOL::ManglerCount = 2;
	std::strcpy(WOL::ManglerHosts[0], "a.example");
	std::strcpy(WOL::ManglerHosts[1], "b.example");
	WOL::ManglerPorts[0] = 0x1111;
	WOL::ManglerPorts[1] = 0x52222; // its low word
	Hosts["a.example"] = Ip(10, 0, 0, 11);
	Hosts["b.example"] = Ip(10, 0, 0, 12);
	Nat = [](Query const & query) { return query.From; }; // not mangled
	Check("server list: not mangled, 1, changed, Delta 0", helper.Detect_Behavior(&changed) == 1 && changed
		&& helper.Delta == 0);
	Check("server list: its hosts, then the third and fourth built-in names", Asked == std::vector<std::string>{
		"a.example", "b.example", "mangler3.westwood.com", "mangler.westwood.com"});
	Check("server list: the first mangler asked at the last port given", Queries.size() == 1
		&& Queries[0] == Query{11, 0x2222, 0x1001, 0x7F000000});
	std::vector<std::string> calls;
	Expect_Opened(calls, 0x1001);
	calls.push_back("listen");
	calls.push_back(Hex("close", 0x1001));
	Check("server list: one port found, opened, listened on, closed", udp->Calls == calls
		&& Spare_Ports().empty() && helper.PortPool == 0x1001);
	std::memset(WOL::ManglerHosts, 0, sizeof WOL::ManglerHosts);
	std::memset(WOL::ManglerPorts, 0, sizeof WOL::ManglerPorts);
}

void TestNotMangled()
{
	FirewallHelperClass & helper = FirewallHelperClass::Instance;
	bool changed = false;

	// The second mangler sees the port as it is: 1, not changed.
	Fresh();
	helper.Delta = 7;
	Nat = [](Query const & query) -> unsigned short { return query.Host == 1 ? 0x5000 : query.From; };
	Check("second mangler unmangled: 1, unchanged", helper.Detect_Behavior(&changed) == 1 && !changed
		&& helper.Delta == 7);
	Check("second mangler unmangled: both asked from the port",
		Queries == std::vector<Query>{{1, 0x10E1, 0x1001, 0x7F000000}, {2, 0x10E1, 0x1001, 0x7F000001}});
	Check("second mangler unmangled: the port closed", Spare_Ports().empty() && udp->Calls.back() == Hex("close", 0x1001));

	// No port opens (not an internet game: one try): 1, nothing sent.
	Fresh();
	SessionClass::Instance.GameMode = 3;
	udp->Refused = [](unsigned short) { return true; };
	Nat = [](Query const & query) { return query.From; };
	Check("no port: 1", helper.Detect_Behavior(&changed) == 1 && Queries.empty()
		&& udp->Calls == std::vector<std::string>{Hex("open", 0x1001)} && helper.PortPool == 0x1001);
	SessionClass::Instance.GameMode = 4;
}

// Each new mapping the next port from 30000; the destination port counted
// or not.
void TestIncremental()
{
	FirewallHelperClass & helper = FirewallHelperClass::Instance;
	for (int perPort = 1; perPort >= 0; --perPort) {
		Fresh();
		Nat = Counting_Nat(30000, perPort != 0);
		bool changed = false;
		unsigned const behavior = helper.Detect_Behavior(&changed);
		if (perPort != 0) {
			Check("incremental, per destination port: 4 | 0x10 | 0x40", behavior == 0x54);
		} else {
			Check("incremental, one mapping per host: 4 | 0x10", behavior == 0x14);
		}
		Check("incremental: changed, Delta 1", changed && helper.Delta == 1);
		std::vector<Query> const queries{{1, 0x10E1, 0x1001, 0x7F000000}, {2, 0x10E1, 0x1001, 0x7F000001},
			{1, 0x10E1, 0x1002, 0x7F00000A}, {1, 0x10E1, 0x1003, 0x7F00000B}, {1, 0x10E1, 0x1005, 0x7F00000C},
			{1, 0x10E1, 0x1008, 0x7F00000D}, {1, 0x10E1, 0x1009, 0x7F000014}, {1, 0x10E2, 0x1009, 0x7F000014},
			{1, 0x10E2, 0x1009, 0x7F000014}, {1, 0x10E2, 0x1009, 0x7F000014}, {1, 0x10E1, 0x100A, 0x7F000015}};
		Check("incremental: the queries", Queries == queries);
		std::vector<std::string> calls;
		Expect_Opened(calls, 0x1001);
		calls.push_back("listen");
		calls.push_back(Hex("close", 0x1001));
		for (unsigned short const port : {0x1002, 0x1003, 0x1005, 0x1008}) {
			Expect_Opened(calls, port);
		}
		calls.push_back("listen");
		for (unsigned short const port : {0x1002, 0x1003, 0x1005, 0x1008}) {
			calls.push_back(Hex("close", port));
		}
		Expect_Opened(calls, 0x1009);
		Expect_Opened(calls, 0x100A);
		calls.push_back("listen");
		Check("incremental: the sockets (the last two left open)", udp->Calls == calls
			&& Spare_Ports() == std::vector<unsigned short>{0x1009, 0x100A} && helper.PortPool == 0x100A);
	}
}

// Each new mapping at its source port plus 5000 plus 100 a mapping: a
// relative range; with the Netgear router named.
void TestRelative()
{
	FirewallHelperClass & helper = FirewallHelperClass::Instance;
	Fresh();
	WOL::RouterKind = 2;
	auto count = std::make_shared<int>(0);
	auto mappings = std::make_shared<std::map<std::tuple<int, int, int>, unsigned short>>();
	Nat = [count, mappings](Query const & query) -> unsigned short {
		auto const key = std::make_tuple(query.Host, static_cast<int>(query.To), static_cast<int>(query.From));
		auto const found = mappings->find(key);
		if (found != mappings->end()) {
			return found->second;
		}
		unsigned short const port = static_cast<unsigned short>(query.From + 5000 + 100 * (*count)++);
		(*mappings)[key] = port;
		return port;
	};
	bool changed = false;
	Check("relative: 4 | 0x20 | 0x40 | 8", helper.Detect_Behavior(&changed) == 0x6C);
	Check("relative: changed, Delta 100", changed && helper.Delta == 100);
	Check("relative: no per-destination test (six queries)", Queries.size() == 6 && Spare_Ports().empty()
		&& helper.PortPool == 0x1008);
}

// A NAT that adds 1000 to every port: both manglers see the same (2); the
// four ports' steps 1, 2, 3, the same 1000 off each: a relative delta of 0,
// so no pattern, three rounds; SavedDelta restored each time.
void TestNoPattern()
{
	FirewallHelperClass & helper = FirewallHelperClass::Instance;
	Fresh();
	helper.SavedDelta = 5;
	helper.SavedBehavior = 2;
	Nat = [](Query const & query) { return static_cast<unsigned short>(query.From + 1000); };
	bool changed = true;
	Check("no pattern: 2, unchanged", helper.Detect_Behavior(&changed) == 2 && !changed);
	Check("no pattern: SavedDelta restored", helper.Delta == 5);
	bool idsOk = Queries.size() == 14;
	unsigned short const ports[12] = {0x1002, 0x1003, 0x1005, 0x1008, 0x1009, 0x100A, 0x100C, 0x100F, 0x1010, 0x1011,
		0x1013, 0x1016};
	for (int i = 0; idsOk && i < 12; ++i) {
		Query const expected{1, 0x10E1, ports[i], 0x7F00000A + 10 * (i / 4) + i % 4};
		idsOk = Queries[static_cast<std::size_t>(2 + i)] == expected;
	}
	Check("no pattern: three rounds of four, ids ten apart", idsOk && helper.PortPool == 0x1016
		&& Spare_Ports().empty());

	// SavedBehavior 1: Delta kept; the Netgear switch adds 8.
	Fresh();
	helper.Delta = 3;
	helper.SavedDelta = 5;
	helper.SavedBehavior = 1;
	SessionClass::Instance.unknown_2F48 = true;
	Nat = [](Query const & query) { return static_cast<unsigned short>(query.From + 1000); };
	Check("no pattern, SavedBehavior 1: Delta kept, 2 | 8", helper.Detect_Behavior(&changed) == 10
		&& helper.Delta == 3);
}

// The third port of a round never opens: the two before it closed, the
// behaviour so far.
void TestRefused()
{
	FirewallHelperClass & helper = FirewallHelperClass::Instance;
	Fresh();
	Nat = Counting_Nat(30000, true);
	udp->Refused = [](unsigned short port) { return port >= 0x1005; };
	bool changed = true;
	Check("refused: 4, unchanged", helper.Detect_Behavior(&changed) == 4 && !changed);
	std::vector<std::string> calls;
	Expect_Opened(calls, 0x1001);
	calls.push_back("listen");
	calls.push_back(Hex("close", 0x1001));
	Expect_Opened(calls, 0x1002);
	Expect_Opened(calls, 0x1003);
	for (int i = 0; i < 256; ++i) {
		calls.push_back(Hex("open", static_cast<unsigned short>(0x1005 + 2 * i)));
	}
	calls.push_back(Hex("open", 0x1203)); // the last tried, again
	calls.push_back(Hex("close", 0x1002));
	calls.push_back(Hex("close", 0x1003));
	Check("refused: 256 tries, then the two before closed", udp->Calls == calls && Spare_Ports().empty()
		&& helper.PortPool == 0x1203 && Queries.size() == 2);
}

void TestPattern()
{
	FirewallHelperClass const & helper = FirewallHelperClass::Instance;
	struct Case
	{
		char const * what;
		unsigned short original[4];
		unsigned short seen[4];
		int delta;
		bool relative;
		bool good;
	};
	Case const cases[] = {
		{"incremental (sorted first)", {4, 1, 3, 2}, {13, 10, 12, 11}, 1, false, true},
		{"semi-incremental", {1, 2, 3, 4}, {10, 12, 14, 16}, 2, false, true},
		{"absolute, all steps equal", {1, 2, 3, 4}, {10, 15, 20, 25}, 5, false, true},
		{"absolute, the first two steps", {1, 2, 3, 4}, {10, 15, 20, 26}, 5, false, false},
		{"absolute, the last two steps", {1, 2, 3, 4}, {10, 14, 20, 26}, 6, false, false},
		// Relative: what is left after the original ports are taken off.
		{"relative, all equal", {100, 110, 125, 150}, {200, 220, 245, 280}, 10, true, true},
		{"relative, the first two", {100, 110, 125, 150}, {200, 220, 245, 290}, 10, true, false},
		{"relative, the first and third", {100, 110, 125, 150}, {200, 220, 248, 283}, 10, true, false},
		{"relative, the second and third", {100, 110, 125, 150}, {200, 221, 245, 279}, 9, true, false},
		{"relative, none", {100, 110, 125, 150}, {200, 219, 250, 300}, 0, false, false},
		{"relative, negative", {100, 120, 150, 190}, {400, 415, 440, 475}, -5, true, true},
	};
	for (Case const & test : cases) {
		unsigned short original[4];
		unsigned short seen[4];
		std::memcpy(original, test.original, sizeof original);
		std::memcpy(seen, test.seen, sizeof seen);
		bool relative = !test.relative;
		bool good = !test.good;
		int const delta = helper.Port_Allocation_Delta(4, original, seen, &relative, &good);
		bool const ok = delta == test.delta && relative == test.relative && good == test.good;
		std::string const what = std::string("pattern: ") + test.what;
		Check(what.c_str(), ok);
	}
	// The sort moves the original ports with the seen ones; the relative
	// case leaves the differences in `seen`.
	unsigned short original[4] = {4, 1, 3, 2};
	unsigned short seen[4] = {13, 10, 12, 11};
	bool relative = true;
	bool good = false;
	helper.Port_Allocation_Delta(4, original, seen, &relative, &good);
	Check("pattern: sorted together", original[0] == 1 && original[1] == 2 && original[2] == 3 && original[3] == 4
		&& seen[0] == 10 && seen[3] == 13);
	unsigned short original2[4] = {100, 110, 125, 150};
	unsigned short seen2[4] = {200, 220, 245, 280};
	helper.Port_Allocation_Delta(4, original2, seen2, &relative, &good);
	Check("pattern: the differences left", seen2[0] == 100 && seen2[1] == 110 && seen2[2] == 120 && seen2[3] == 130);
}

void TestNextPort()
{
	FirewallHelperClass & helper = FirewallHelperClass::Instance;

	// Nothing detected, or bit 0: the port as it is, nothing asked.
	Fresh();
	int const id = FirewallHelperClass::NextQueryId;
	Check("next: nothing detected", helper.Next_Mangled_Port(0x2000) == 0x2000);
	helper.Behavior = 0x11;
	Check("next: bit 0", helper.Next_Mangled_Port(0x2000) == 0x2000 && Asked.empty() && Queries.empty()
		&& FirewallHelperClass::NextQueryId == id);

	// Without bit 2: no socket, the query from port 0, the seen port.
	Fresh();
	helper.Behavior = 0x12;
	helper.Delta = 9;
	Nat = [](Query const & query) -> unsigned short { return query.From == 0 ? 0x7777 : 0; };
	Check("next: without bit 2, the seen port", helper.Next_Mangled_Port(0x2000) == 0x7777);
	Check("next: mangler1 asked at 0x10E1 from port 0 with the next id",
		Asked == std::vector<std::string>{"mangler1.westwood.com"}
			&& Queries == std::vector<Query>{{1, 0x10E1, 0, id}} && FirewallHelperClass::NextQueryId == id + 1
			&& udp->Calls.empty());

	// The server list's current mangler.
	Fresh();
	helper.Behavior = 2;
	WOL::ManglerCount = 3;
	WOL::CurrentMangler = 2;
	std::strcpy(WOL::ManglerHosts[2], "c.example");
	WOL::ManglerPorts[2] = 0x3456;
	Hosts["c.example"] = Ip(10, 0, 0, 13);
	Nat = [](Query const &) -> unsigned short { return 0x4444; };
	Check("next: the current mangler", helper.Next_Mangled_Port(0x2000) == 0x4444
		&& Asked == std::vector<std::string>{"c.example"} && Queries.size() == 1 && Queries[0].Host == 13
		&& Queries[0].To == 0x3456);
	std::memset(WOL::ManglerHosts, 0, sizeof WOL::ManglerHosts);
	std::memset(WOL::ManglerPorts, 0, sizeof WOL::ManglerPorts);

	// Bit 2: a socket on the next free port, closed after.
	struct Case
	{
		char const * what;
		unsigned behavior;
		int delta;
		unsigned short seen;
		unsigned short port;
		unsigned short next;
	};
	Case const cases[] = {
		{"absolute: Delta on", 0x14, 3, 0x5000, 0x2000, 0x5003},
		{"absolute: past 0xFFFF, less 0xFFFF, then 0x400 more", 0x14, 0x20, 0xFFF0, 0x2000, 0x11 + 0x400},
		{"Delta 100: seen less the socket's port, 100, the port", 0x24, 100, 0x5000, 0x2000, 0x5000 - 0x1001 + 100 + 0x2000},
		{"Delta 7: the next multiple, the port modulo 7", 0x24, 7, 0x5000, 0x2000, (0x5000 / 7 + 1) * 7 + 0x2000 % 7},
		{"Delta 0: the seen port (fix)", 0x04, 0, 0x5000, 0x2000, 0x5000},
		{"below 0x400: 0x400 more", 0x14, -0x4F00, 0x5000, 0x2000, 0x100 + 0x400},
	};
	for (Case const & test : cases) {
		if (!Fixes::Enabled && test.delta == 0) {
			continue; // FIX FirewallZeroDelta: the executable divides by 0
		}
		Fresh();
		helper.Behavior = test.behavior;
		helper.Delta = test.delta;
		unsigned short const seen = test.seen;
		Nat = [seen](Query const & query) -> unsigned short { return query.From == 0x1001 ? seen : 0; };
		unsigned short const expected = test.next;
		unsigned short const next = helper.Next_Mangled_Port(test.port);
		std::string const what = std::string("next: ") + test.what;
		std::vector<std::string> calls;
		Expect_Opened(calls, 0x1001);
		calls.push_back("listen");
		calls.push_back(Hex("close", 0x1001));
		Check(what.c_str(), next == expected && udp->Calls == calls && Spare_Ports().empty()
			&& Queries.size() == 1 && Queries[0].From == 0x1001);
	}

	// No host: the port.
	Fresh();
	helper.Behavior = 0x14;
	Hosts.clear();
	Check("next: no host", helper.Next_Mangled_Port(0x2000) == 0x2000 && Queries.empty());

	// No port opens: the port, nothing sent.
	Fresh();
	helper.Behavior = 0x14;
	udp->Refused = [](unsigned short) { return true; };
	Check("next: no socket", helper.Next_Mangled_Port(0x2000) == 0x2000 && Queries.empty()
		&& udp->Calls.size() == 257 && helper.PortPool == 0x1100);

	// No answer in 180 ticks: the port, the socket closed, the id one on.
	Fresh();
	helper.Behavior = 0x14;
	int const before = FirewallHelperClass::NextQueryId;
	Check("next: no answer", helper.Next_Mangled_Port(0x2000) == 0x2000 && !Queries.empty()
		&& Spare_Ports().empty() && FirewallHelperClass::NextQueryId == before + 1
		&& udp->Calls.back() == Hex("close", 0x1001));
}

} // namespace

int main()
{
	IPXAddressClass::SetProtocol(2);
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 4;
	session.InLobby = true;
	channel = new Channel;
	channel->Init();
	IPXManagerClass & manager = IPXManagerClass::Instance;
	manager.GlobalChannel = channel;
	manager.IPXStatus = 1;
	manager.Listening = 1;
	udp = new RecordingUdp;
	WinsockInterfaceClass::Instance = udp;
	Platform::GetHostByNameHandler = &Lookup;

	// VERIFIES 0x5D9410
	TestUserPort();
#ifndef _WIN32
	// Not on Windows (wave 28d): there the call is the real one (a null window, or real sockets).
	TestLookups();
	TestNotMangled();
	TestIncremental();
	TestRelative();
	TestNoPattern();
	TestRefused();
	// VERIFIES 0x5D9DB0
	TestPattern();
	// VERIFIES 0x5DA0B0
	TestNextPort();
#endif

	Platform::GetHostByNameHandler = nullptr;
	Fresh();
	WinsockInterfaceClass::Instance = nullptr;
	delete udp;
	manager.GlobalChannel = nullptr;
	manager.IPXStatus = 0;
	manager.Listening = 0;
	delete channel;
	session.GameMode = 0;
	session.InLobby = false;
	FirewallHelperClass::Instance = FirewallHelperClass{};
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
