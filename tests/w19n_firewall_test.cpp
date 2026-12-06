// The internet game's firewall helper (wave 19a, network pass):
// FirewallHelperClass::Reset, Detect_Once (already found: nothing; found
// now, unchanged: no INI; changed: the INI's two keys and RA2MD.INI
// written, in a directory of the test's own; the detection is real since
// wave 19b: a source port given by the user answers 1 unchanged, and a
// mangler that sees the port as it is answers 1 with Delta 0, changed),
// Read_Settings
// (the keys, their defaults; Behavior and Delta untouched), the two
// behaviour scores, Reach_Cost and Contact_Retries (every bit, mixes, the
// high bits and the bits they ignore), Send_Mangler_Query (the packet,
// the spare socket selected while it is sent and deselected after, the
// flag; the wait while the interface has packets to write or, without an
// interface, while the channel holds more sends) and Get_Mangler_Answer
// (the first packet of the product, command and id, later in the list;
// the index back to 0; no answer by the time; the 60-tick default). The
// IPX manager is up with a stand-in global channel that records its sends
// and serves a list of received packets; Game::CallBack is watched at its
// in-game movie question (tests/w19l_callbackprobe.h), which counts the
// rounds and may change the world; the game mode is 0 so CallBack does nothing else. Expected
// values by hand from the disassembly.
// VERIFIES 0x5D8FC0
// VERIFIES 0x5D8FD0
// VERIFIES 0x5D93D0
// VERIFIES 0x5DA040
// VERIFIES 0x5DA080
// VERIFIES 0x5D90E0
// VERIFIES 0x5D9220
#include "ini/cciniclass.h"
#include "ipx/commbufferclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "platform/winsock.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "winsock/firewallhelperclass.h"
#include "winsock/udpinterfaceclass.h"
#include "winsock/winsockinterfaceclass.h"
#include "w19l_callbackprobe.h"

#include <cstdio>
#include <cstring>
#include <functional>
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

bool Holds(std::string const & text, char const * part)
{
	return text.find(part) != std::string::npos;
}


// Runs Detect_Once in a directory of its own and answers what it wrote to
// RA2MD.INI ("" for no file).
std::string Detect_Written()
{
	mkdir("w19n_firewall.d", 0755);
	if (chdir("w19n_firewall.d") != 0) {
		std::printf("FAIL cannot enter w19n_firewall.d\n");
		++failures;
		return "";
	}
	std::remove("RA2MD.INI");
	FirewallHelperClass::Instance.Detect_Once();
	std::string text;
	if (std::FILE * const file = std::fopen("RA2MD.INI", "rb")) {
		char buffer[4096];
		std::size_t got;
		while ((got = std::fread(buffer, 1, sizeof(buffer), file)) != 0) {
			text.append(buffer, got);
		}
		std::fclose(file);
	}
	std::remove("RA2MD.INI");
	if (chdir("..") == 0) {
		rmdir("w19n_firewall.d");
	}
	return text;
}

void TestRead()
{
	FirewallHelperClass & helper = FirewallHelperClass::Instance;
	CCINIClass::INI_RA2MD.Clear(nullptr, nullptr);
	helper.Behavior = 9;
	helper.Delta = 4;
	helper.SavedBehavior = 77;
	helper.SavedDelta = 77;
	helper.Read_Settings();
	Check("read: the defaults", helper.SavedBehavior == 0 && helper.SavedDelta == 1);
	CCINIClass::INI_RA2MD.WriteInteger("MultiPlayer", "FirewallSettings", 18, 0);
	CCINIClass::INI_RA2MD.WriteInteger("MultiPlayer", "FirewallDelta", 7, 0);
	helper.Read_Settings();
	Check("read: the keys", helper.SavedBehavior == 18 && helper.SavedDelta == 7);
	Check("read: Behavior and Delta untouched", helper.Behavior == 9 && helper.Delta == 4);
	CCINIClass::INI_RA2MD.Clear(nullptr, nullptr);
}

void TestScores()
{
	FirewallHelperClass const & helper = FirewallHelperClass::Instance;
	int const costs[8] = {1, 2, 3, 10, 1, 2, 0, 0}; // bits 0 .. 7
	int const retries[8] = {3, 3, 3, 2, 2, 7, 2, 2};
	bool costsOk = helper.Reach_Cost(0) == 0;
	bool retriesOk = helper.Contact_Retries(0) == 2;
	for (int bit = 0; bit < 8; ++bit) {
		unsigned char const behavior = static_cast<unsigned char>(1u << bit);
		costsOk = costsOk && helper.Reach_Cost(behavior) == costs[bit];
		retriesOk = retriesOk && helper.Contact_Retries(behavior) == retries[bit];
	}
	Check("cost: each bit", costsOk);
	Check("retries: each bit", retriesOk);
	Check("cost: mixes", helper.Reach_Cost(0x3F) == 19 && helper.Reach_Cost(0x09) == 11
		&& helper.Reach_Cost(0xFF) == 19 && helper.Reach_Cost(0x26) == 7);
	Check("retries: mixes", helper.Contact_Retries(0x3F) == 10 && helper.Contact_Retries(0x07) == 5
		&& helper.Contact_Retries(0x21) == 8 && helper.Contact_Retries(0xD8) == 2);
}

// What the channel was asked to send.
struct Sent
{
	std::vector<unsigned char> Bytes;
	int Host;
	unsigned short Port;
	int Ack;
	int Id;
	int SocketThen; // the UDP interface's selected socket at the send
};

// A packet the channel holds as received.
struct Held
{
	std::vector<unsigned char> Bytes;
	unsigned short Product;
	int Id;
};

int Rounds = 0;                   // Game::CallBack's audio service calls
std::function<void()> OnRound;    // run in each
int RaiseOnSend = 0;              // added to the channel's send count by each send

struct Channel : IPXGlobalConnClass
{
	Channel() : IPXGlobalConnClass(4, 4, 0x200, 0xAA04, 0x2222) {}

	int Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int ack_req, unsigned short port,
		int id) override
	{
		auto const * const udp = dynamic_cast<UDPInterfaceClass const *>(WinsockInterfaceClass::Instance);
		unsigned char const * const bytes = static_cast<unsigned char const *>(buf);
		Sends.push_back(Sent{std::vector<unsigned char>(bytes, bytes + buflen),
			address != nullptr ? address->NodeAddress[3] : -1, port, ack_req, id, udp != nullptr ? udp->Socket : -2});
		Queue->SendQueued += RaiseOnSend;
		return 1;
	}
	int Get_Packet(int index, void * buf, int * buflen, IPXAddressClass *, unsigned short * productid,
		int * id) override
	{
		Asked.push_back(index);
		if (index < 0 || index >= static_cast<int>(Received.size())) {
			return 0;
		}
		Held const & held = Received[static_cast<std::size_t>(index)];
		std::memcpy(buf, held.Bytes.data(), held.Bytes.size());
		*buflen = static_cast<int>(held.Bytes.size());
		*productid = held.Product;
		*id = held.Id;
		return 1;
	}
	void Mark_Read(int index) override { Marked.push_back(index); }

	std::vector<Sent> Sends;
	std::vector<Held> Received;
	std::vector<int> Asked;
	std::vector<int> Marked;
};

Channel * channel = nullptr;

// A received packet: `command`, the port the mangler saw at +0x2F and the
// port the query came from at +0x35.
Held Answer(int command, unsigned short product, int id, unsigned short seen, unsigned short from)
{
	Held held{std::vector<unsigned char>(0x38, 0), product, id};
	std::memcpy(held.Bytes.data(), &command, 4);
	std::memcpy(held.Bytes.data() + 0x2F, &seen, 2);
	std::memcpy(held.Bytes.data() + 0x35, &from, 2);
	return held;
}

void Fresh_Channel(std::vector<Held> received)
{
	channel->Sends.clear();
	channel->Received = std::move(received);
	channel->Queue->ReceiveQueued = static_cast<int>(channel->Received.size());
	channel->Queue->SendQueued = 0;
	channel->Asked.clear();
	channel->Marked.clear();
	Rounds = 0;
	OnRound = nullptr;
}

// The mangler 1.2.3.4 at port 0x10E1 (protocol 2: the port in the first
// word).
IPXAddressClass Mangler()
{
	IPXAddressClass address;
	std::memset(address.NetworkNumber, 0, sizeof address.NetworkNumber);
	std::memset(address.NodeAddress, 0, sizeof address.NodeAddress);
	address.NetworkNumber[0] = 0xE1;
	address.NetworkNumber[1] = 0x10;
	address.NodeAddress[0] = 1;
	address.NodeAddress[1] = 2;
	address.NodeAddress[2] = 3;
	address.NodeAddress[3] = 4;
	return address;
}

std::vector<unsigned char> Query(unsigned short port, unsigned char flag)
{
	std::vector<unsigned char> bytes(0x38, 0);
	int const command = 0x2B;
	std::memcpy(bytes.data(), &command, 4);
	bytes[4] = 'W';
	bytes[5] = 'W';
	std::memcpy(bytes.data() + 0x35, &port, 2);
	bytes[0x37] = flag;
	return bytes;
}

// The detection's lookups (three different addresses for the built-in
// names).
Platform::WinsockHost * Three_Manglers(char const * name)
{
	static unsigned char bytes[4][4] = {{10, 0, 0, 1}, {10, 0, 0, 2}, {10, 0, 0, 3}, {10, 0, 0, 3}};
	static unsigned char * addresses[2] = {nullptr, nullptr};
	static Platform::WinsockHost host;
	char const * const names[4] = {"mangler1.westwood.com", "mangler2.westwood.com", "mangler3.westwood.com",
		"mangler.westwood.com"};
	for (int i = 0; i < 4; ++i) {
		if (std::strcmp(name, names[i]) == 0) {
			addresses[0] = bytes[i];
			host.Addresses = addresses;
			return &host;
		}
	}
	return nullptr;
}

void TestDetect()
{
	FirewallHelperClass & helper = FirewallHelperClass::Instance;
	CCINIClass::INI_RA2MD.Clear(nullptr, nullptr);

	helper.Behavior = 6;
	SessionClass::Instance.unknown_301C = 0x1234; // the user's source port
	Check("detect: already found, not asked, nothing written", Detect_Written().empty() && helper.Behavior == 6);

	helper.Reset();
	Check("reset: Behavior 0", helper.Behavior == 0);

	Check("detect: the user's port, 1 unchanged, nothing written", Detect_Written().empty() && helper.Behavior == 1);
	Check("detect: unchanged, the INI untouched",
		CCINIClass::INI_RA2MD.ReadInteger("MultiPlayer", "FirewallSettings", -5) == -5);
	SessionClass::Instance.unknown_301C = 0;

	// Three manglers; the first sees the spare socket's port (the pool's
	// next, 0x3001) as it is: 1, Delta 0, changed.
	helper.Reset();
	helper.Delta = 3;
	helper.PortPool = 0x3000;
	auto * const udp = new UDPInterfaceClass();
	WinsockInterfaceClass::Instance = udp;
	Platform::GetHostByNameHandler = &Three_Manglers;
	Fresh_Channel({Answer(0x2C, 0xAA04, 0x7F000000, 0x3001, 0x3001)});
	std::string const written = Detect_Written();
	Check("detect: changed, found and written", helper.Behavior == 1 && helper.Delta == 0
		&& Holds(written, "[MultiPlayer]") && Holds(written, "FirewallSettings=1") && Holds(written, "FirewallDelta=0"));
	Check("detect: changed, the first mangler asked from the port, the socket closed", channel->Sends.size() == 1
		&& channel->Sends[0].Host == 1 && channel->Sends[0].Port == 0x10E1 && channel->Sends[0].Id == 0x7F000000
		&& channel->Sends[0].SocketThen != -1 && udp->NextSpareSocket == 0 && helper.PortPool == 0x3001);
	Check("detect: changed, the INI object holds them",
		CCINIClass::INI_RA2MD.ReadInteger("MultiPlayer", "FirewallSettings", -5) == 1
			&& CCINIClass::INI_RA2MD.ReadInteger("MultiPlayer", "FirewallDelta", -5) == 0);
	Platform::GetHostByNameHandler = nullptr;
	WinsockInterfaceClass::Instance = nullptr;
	delete udp;
	CCINIClass::INI_RA2MD.Clear(nullptr, nullptr);
}

void TestQuery()
{
	FirewallHelperClass & helper = FirewallHelperClass::Instance;
	auto * const udp = new UDPInterfaceClass();
	udp->SpareSockets[0] = 70;
	udp->SpareSocketPorts[0] = 0x1FFF;
	udp->SpareSockets[1] = 77;
	udp->SpareSocketPorts[1] = 0x2000;
	udp->NextSpareSocket = 2;
	WinsockInterfaceClass::Instance = udp;
	IPXAddressClass const mangler = Mangler();

	Fresh_Channel({});
	Check("query: true", helper.Send_Mangler_Query(&mangler, 0x2000, 0x7F000000, 0));
	Check("query: one send", channel->Sends.size() == 1);
	if (channel->Sends.size() == 1) {
		Sent const & sent = channel->Sends[0];
		Check("query: the packet", sent.Bytes == Query(0x2000, 0));
		Check("query: to the mangler at its port, no acknowledgement, the id",
			sent.Host == 4 && sent.Port == 0x10E1 && sent.Ack == 0 && sent.Id == 0x7F000000);
		Check("query: sent from the port's spare socket", sent.SocketThen == 77);
	}
	Check("query: the socket deselected after, no wait", udp->Socket == -1 && Rounds == 0);

	Fresh_Channel({});
	helper.Send_Mangler_Query(&mangler, 0x2000, 1, 1);
	helper.Send_Mangler_Query(&mangler, 0x1FFF, 2, 2);
	Check("query: the flag byte is whether the flag is 1", channel->Sends.size() == 2
		&& channel->Sends[0].Bytes == Query(0x2000, 1) && channel->Sends[1].Bytes == Query(0x1FFF, 0)
		&& channel->Sends[1].SocketThen == 70);

	// Packets still to write: the IPX manager serviced and CallBack run
	// until the interface has none (the third round empties it).
	Fresh_Channel({});
	udp->OutBuffers.Count = 1;
	OnRound = [udp]() {
		if (Rounds == 3) {
			udp->OutBuffers.Count = 0;
		}
	};
	helper.Send_Mangler_Query(&mangler, 0x2000, 3, 0);
	Check("query: waits while the interface has packets to write", Rounds == 3 && udp->Socket == -1);

	// The wait counts the channel's sends against those before the query:
	// one before, three once sent (the stand-in raises the count by two),
	// one taken off in each round.
	Fresh_Channel({});
	channel->Queue->SendQueued = 1;
	RaiseOnSend = 2;
	OnRound = []() { --channel->Queue->SendQueued; };
	helper.Send_Mangler_Query(&mangler, 0x2000, 5, 0);
	RaiseOnSend = 0;
	Check("query: waits while the channel holds more sends", Rounds == 2 && channel->Queue->SendQueued == 1);

	// No interface: no socket chosen, and with as many sends held as
	// before the query, no wait (FIX FirewallNoInterface; the executable
	// calls through the null interface).
	WinsockInterfaceClass::Instance = nullptr;
	delete udp;
	if constexpr (Fixes::Enabled) {
		Fresh_Channel({});
		channel->Queue->SendQueued = 1;
		helper.Send_Mangler_Query(&mangler, 0x2000, 4, 0);
		Check("query: no interface, nothing selected, no wait at the same count (fix)",
			channel->Sends.size() == 1 && channel->Sends[0].SocketThen == -2 && Rounds == 0);
	}
}

void TestAnswer()
{
	FirewallHelperClass & helper = FirewallHelperClass::Instance;
	WinsockInterfaceClass::Instance = nullptr;

	Fresh_Channel({Answer(0x2C, 0x1111, 5, 0x0101, 0x2000), Answer(0x2B, 0xAA04, 5, 0x0202, 0x2000),
		Answer(0x2C, 0xAA04, 6, 0x0303, 0x2000), Answer(0x2C, 0xAA04, 5, 0x4321, 0x2000)});
	Check("answer: the port the mangler saw", helper.Get_Mangler_Answer(5, 0) == 0x4321);
	Check("answer: one packet a round, the fourth marked read", Rounds == 4
		&& channel->Asked == std::vector<int>{0, 1, 2, 3} && channel->Marked == std::vector<int>{3});

	Fresh_Channel({Answer(0x2C, 0xAA04, 6, 0x0303, 0x2000), Answer(0x2B, 0xAA04, 9, 0x0202, 0x2000)});
	OnRound = []() {
		if (Rounds == 3) {
			channel->Received[0] = Answer(0x2C, 0xAA04, 9, 0x0777, 0x2001);
		}
	};
	Check("answer: the index back to 0", helper.Get_Mangler_Answer(9, 30) == 0x0777 && Rounds == 3
		&& channel->Asked == std::vector<int>{0, 1, 0} && channel->Marked == std::vector<int>{0});

	Fresh_Channel({Answer(0x2C, 0xAA04, 6, 0x0303, 0x2000)});
	Check("answer: none by the time", helper.Get_Mangler_Answer(5, 2) == 0 && Rounds > 0
		&& channel->Marked.empty());

	Fresh_Channel({});
	OnRound = []() {
		if (Rounds == 2) {
			channel->Received.push_back(Answer(0x2C, 0xAA04, 7, 0x0888, 0x2000));
			channel->Queue->ReceiveQueued = 1;
		}
	};
	Check("answer: timeout 0 waits (60 ticks), the answer in the second round",
		helper.Get_Mangler_Answer(7, 0) == 0x0888 && Rounds == 2);
}

} // namespace

int main()
{
	IPXAddressClass::SetProtocol(2);
	SessionClass::Instance.GameMode = 0;
	channel = new Channel;
	channel->Init();
	IPXManagerClass & manager = IPXManagerClass::Instance;
	manager.GlobalChannel = channel;
	manager.IPXStatus = 1;
	manager.Listening = 1;
	CallBackProbe::Probe audio{[]() {
		++Rounds;
		if (OnRound) {
			OnRound();
		}
	}};
#ifndef _WIN32
	// Not on Windows (wave 28d): there the call is the real one (a null window, or real sockets).
	TestDetect();
#endif
	TestRead();
	TestScores();
#ifndef _WIN32
	// Not on Windows (wave 28d): there the call is the real one (a null window, or real sockets).
	TestQuery();
	TestAnswer();
#endif

	manager.GlobalChannel = nullptr;
	manager.IPXStatus = 0;
	manager.Listening = 0;
	delete channel;

	FirewallHelperClass::Instance = FirewallHelperClass{};
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
