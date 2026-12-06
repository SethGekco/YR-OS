// The route server's process (wave 19a, network pass: OwnerTalkClass's
// Start_Router 0x663DB0, Choose_Host 0x664440 and Wait_For_Router
// 0x664610) over the process shim (platform/process.h, its handlers
// installed here) and a network interface that answers its local address.
// The router's hello arrives on the manager's second global connection (a
// real queue, as tests/w17n_ownertalk_test.cpp); the game's callback runs
// while the host waits for it (seen at its in-game movie question,
// tests/w19l_callbackprobe.h; the
// global channel's service, Game::Service_Global_Channel 0x48D1E0, real
// since wave 19a, finds the manager's empty global channel). Not covered:
// the 1,800-tick wait that
// ends without a hello (the system clock is not the test's). Expected
// values by hand from the disassembly.
// VERIFIES 0x663DB0
// VERIFIES 0x664440
// VERIFIES 0x664610
#include "game/globals.h"
#include "house/houseclass.h"
#include "ipx/commbufferclass.h"
#include "ipx/connectionclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "platform/process.h"
#include "platform/windowops.h"
#include "runtime/pending.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/sessionclass.h"
#include "winsock/udpinterfaceclass.h"
#include "winsock/winsockinterfaceclass.h"
#include "w19l_callbackprobe.h"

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

using Record = OwnerTalkClass::ConnectionListStruct;

unsigned short const Magic = 0x4444;
unsigned short const Product = 0x00BB;

// This computer's network interface: a local address or none.
class FakeWinsock : public WinsockInterfaceClass
{
public:
	int Slot_18() override { return Count; }
	unsigned char * Slot_19(int index) override
	{
		static unsigned char address[4] = {192, 168, 1, 5};
		return index == 0 ? address : nullptr;
	}
	int Count = 1;
};

// The programs started, the waits and the stops asked of the shim.
std::vector<std::string> Started;
void * NextProcess = nullptr;
unsigned WaitAnswer = 0;
int TerminateAnswer = 1;
std::vector<unsigned> Waits;
int Terminates = 0;
int Callbacks = 0;
void * Focused = nullptr;

// The manager's second global connection, the houses and three lobby
// nodes.
struct World
{
	IPXGlobalConnClass Second{4, 4, 0x200, Product, Magic};
	// The global channel, empty (another magic number).
	IPXGlobalConnClass Global{4, 4, 0x200, Product, 0x1111};
	HouseClass * Houses[3] = {};
	NodeNameType Nodes[3] = {};
	unsigned NextID = 1;

	World()
	{
		IPXManagerClass & manager = IPXManagerClass::Instance;
		Second.Init();
		Global.Init();
		manager.IPXGlobalConn2 = &Second;
		manager.GlobalChannel = &Global;
		manager.IPXStatus = 1;
		manager.Listening = 1;
		for (int i = 0; i < 3; ++i) {
			Houses[i] = new HouseClass;
			Houses[i]->ArrayIndex = i;
			Houses[i]->IsHumanPlayer = true;
		}
		HouseClass::ArrayItems = Houses;
		HouseClass::ArrayCount = 3;
		HouseClass::CurrentPlayer = Houses[1];
		SessionClass::Instance.GameMode = 4;
		SessionClass::Instance.MasterPlayerID = 0;
		// Port 0x1234 (the first two bytes, low first), the internet
		// address in the first four node bytes.
		unsigned char const addresses[3][10] = {
			{0x34, 0x12, 0, 0, 10, 0, 0, 1, 0x77, 0x88},
			{0x78, 0x56, 0, 0, 10, 0, 0, 2, 0x99, 0xAA},
			{0x11, 0x11, 0, 0, 10, 0, 0, 3, 0xBB, 0xCC},
		};
		for (int i = 0; i < 3; ++i) {
			std::memcpy(Nodes[i].Address, addresses[i], 10);
			Nodes[i].HouseIndex = static_cast<decltype(Nodes[i].HouseIndex)>(i);
			NodeNameType::Array.AddItem(&Nodes[i]);
		}
	}

	~World()
	{
		IPXManagerClass & manager = IPXManagerClass::Instance;
		manager.IPXGlobalConn2 = nullptr;
		manager.GlobalChannel = nullptr;
		manager.IPXStatus = 0;
		manager.Listening = 0;
		HouseClass::ArrayItems = nullptr;
		HouseClass::ArrayCount = 0;
		HouseClass::CurrentPlayer = nullptr;
		for (HouseClass * house : Houses) {
			delete house;
		}
		NodeNameType::Array.Clear();
		SessionClass::Instance.GameMode = 0;
		SessionClass::Instance.MasterPlayerID = -1;
		SessionClass::Instance.unknown_3094 = 0;
	}

	// A packet from the route server as it arrives (no acknowledgement
	// asked): `data` after the header and the product id.
	void Arrive(unsigned char const * data, int length)
	{
		CommHeaderType header;
		header.MagicNumber = Magic;
		header.Code = CommHeaderType::PACKET_DATA_NOACK;
		header.PacketID = NextID++;
		std::string packet(reinterpret_cast<char const *>(&header), sizeof(header));
		packet.append(reinterpret_cast<char const *>(&Product), 2);
		packet.append(reinterpret_cast<char const *>(data), static_cast<std::size_t>(length));
		IPXAddressClass const from;
		Second.Receive_Packet(packet.data(), static_cast<int>(packet.size()), &from, 0);
	}

	void Hello()
	{
		unsigned char const hello[2] = {4, 0};
		Arrive(hello, 2);
	}
};

void Reset_Shim()
{
	Started.clear();
	Waits.clear();
	Terminates = 0;
	Callbacks = 0;
	Focused = nullptr;
}

bool Same(IPXAddressClass const & address, unsigned char const (&bytes)[10])
{
	return std::memcmp(address.NetworkNumber, bytes, 4) == 0 && std::memcmp(address.NodeAddress, bytes + 4, 6) == 0;
}

void TestStart(FakeWinsock & winsock)
{
	World world;
	OwnerTalkClass talk;
	int process = 0;

	// No local address: nothing started.
	Reset_Shim();
	winsock.Count = 0;
	NextProcess = &process;
	Check("no local address: false", !talk.Start_Router(nullptr) && Started.empty() && talk.RouterProcess == nullptr);
	winsock.Count = 1;

	// The program does not start.
	Reset_Shim();
	NextProcess = nullptr;
	RouteServer::OwnPort = 0x7FFF5555;
	IPXAddressClass const savedLoopback = UDPInterfaceClass::LoopbackAddress;
	Check("not started: false", !talk.Start_Router(nullptr));
	Check("not started: the first node's address", Started.size() == 1 && Started[0] == "mphmd.exe 10.0.0.1");
	unsigned char const first[10] = {0x34, 0x12, 0, 0, 10, 0, 0, 1, 0x77, 0x88};
	Check("no address given: the loopback is the first node's", Same(UDPInterfaceClass::LoopbackAddress, first));
	Check("no address given: the own port's low word cleared", RouteServer::OwnPort == 0x7FFF0000);
	Check("not started: no process, no wait", talk.RouterProcess == nullptr && Callbacks == 0 && !talk.unknown_18);

	// Started; the hello is there at the first look.
	Reset_Shim();
	NextProcess = &process;
	world.Hello();
	Check("started, a hello: true", talk.Start_Router(nullptr));
	Check("started: the process kept, the router in use", talk.RouterProcess == &process && talk.unknown_18);
	Check("started: the game's window focused, one callback", Focused == Game::hWnd && Callbacks == 1);

	// No lobby node: this computer's own address.
	Reset_Shim();
	talk.unknown_18 = false;
	NodeNameType::Array.Clear();
	world.Second.Service_Receive_Queue();
	world.Hello();
	Check("no node: true", talk.Start_Router(nullptr) && talk.unknown_18);
	Check("no node: the local address", Started.size() == 1 && Started[0] == "mphmd.exe 192.168.1.5");
	for (NodeNameType & node : world.Nodes) {
		NodeNameType::Array.AddItem(&node);
	}

	// An address given, under the internet protocol: the loopback is the
	// first node's with that internet address and the node's port; the
	// route server's address the first node's.
	Reset_Shim();
	talk.unknown_18 = false;
	IPXAddressClass::SetProtocol(IPXAddressClass::ProtocolPort);
	RouteServer::OwnPort = 0x7FFF5555;
	RouteServer::Address = IPXAddressClass();
	world.Second.Service_Receive_Queue();
	world.Hello();
	unsigned char const given[4] = {1, 2, 3, 4};
	Check("an address: true", talk.Start_Router(given) && talk.unknown_18);
	Check("an address: its command line", Started.size() == 1 && Started[0] == "mphmd.exe 1.2.3.4");
	unsigned char const loopback[10] = {0x34, 0x12, 0, 0, 1, 2, 3, 4, 0x77, 0x88};
	Check("an address: the loopback", Same(UDPInterfaceClass::LoopbackAddress, loopback));
	Check("an address: the own port's low word the node's", RouteServer::OwnPort == 0x7FFF1234);
	Check("an address: the route server's address the first node's", Same(RouteServer::Address, first));
	IPXAddressClass::SetProtocol(IPXAddressClass::ProtocolNetwork);
	UDPInterfaceClass::LoopbackAddress = savedLoopback;
	RouteServer::Address = IPXAddressClass();
	RouteServer::OwnPort = 0;
	talk.RouterProcess = nullptr;
}

void TestChoose()
{
	World world;
	OwnerTalkClass talk;
	SessionClass & session = SessionClass::Instance;
	auto const add = [&talk](int id, bool active, bool host) {
		Record * const record = new Record;
		record->ID = static_cast<signed char>(id);
		record->IsActive = active;
		record->IsHost = host;
		talk.Connections.AddItem(record);
		return record;
	};
	Record * const zero = add(0, true, true);
	Record * const one = add(1, false, false);
	Record * const two = add(2, true, false);

	// The fallback host named: that record alone marked.
	Reset_Shim();
	session.unknown_3094 = 2;
	Check("named: its id", talk.Choose_Host() == 2);
	Check("named: only it the host", !zero->IsHost && !one->IsHost && two->IsHost);
	Check("named: another computer's player, no router", Started.empty());

	// None named: the last active record that is not the host, each such
	// one marked on the way.
	zero->IsHost = false;
	two->IsHost = false;
	one->IsActive = true;
	session.unknown_3094 = -1;
	int const host = talk.Choose_Host();
	Check("chosen: the last active non-host", host == 2);
	Check("chosen: each marked on the way", zero->IsHost && one->IsHost && two->IsHost);
	Check("chosen: not this computer's player, no router", Started.empty());

	// None to choose.
	session.unknown_3094 = -1;
	Check("none: -1", talk.Choose_Host() == -1);

	// This computer's player chosen, not the master, three nodes: the
	// router started with the internet address of its node.
	int process = 0;
	NextProcess = &process;
	session.unknown_3094 = 1;
	world.Hello();
	Check("this computer: its id", talk.Choose_Host() == 1 && one->IsHost && !zero->IsHost && !two->IsHost);
	Check("this computer: the router started", Started.size() == 1 && Started[0] == "mphmd.exe 10.0.0.2"
		&& talk.RouterProcess == &process && talk.unknown_18);

	// The master already, or two nodes only: no router.
	Reset_Shim();
	session.MasterPlayerID = 1;
	Check("the master: no router", talk.Choose_Host() == 1 && Started.empty());
	session.MasterPlayerID = 0;
	NodeNameType::Array.RemoveItem(2);
	Check("two nodes: no router", talk.Choose_Host() == 1 && Started.empty());
	talk.RouterProcess = nullptr;
}

void TestWait()
{
	OwnerTalkClass talk;
	Reset_Shim();
	Check("no router: true, no wait", talk.Wait_For_Router(500, false) && Waits.empty());

	int process = 0;
	talk.RouterProcess = &process;
	WaitAnswer = 0;
	Check("ended: true, the handle cleared", talk.Wait_For_Router(500, false) && talk.RouterProcess == nullptr
		&& Waits.size() == 1 && Waits[0] == 500);

	talk.RouterProcess = &process;
	WaitAnswer = 0x102;
	Check("still runs: false, kept", !talk.Wait_For_Router(100, false) && talk.RouterProcess == &process
		&& Terminates == 0);
	TerminateAnswer = 0;
	Check("not stopped: false, kept", !talk.Wait_For_Router(100, true) && talk.RouterProcess == &process
		&& Terminates == 1);
	TerminateAnswer = 1;
	Check("stopped: true, cleared", talk.Wait_For_Router(100, true) && talk.RouterProcess == nullptr
		&& Terminates == 2);
	WaitAnswer = 0;
}

} // namespace

int main()
{
	CallBackProbe::Probe audio{[]() { ++Callbacks; }};
	// The route server's start: flags 0x200 and the program's own start-up
	// information; the thread's handle not asked for.
	Platform::CreateProcessHandler = [](char const * application, char const * commandLine, unsigned flags,
										 bool ownStartupInfo, void ** thread) -> void * {
		if (std::strcmp(application, "mphmd.exe") == 0) {
			Started.emplace_back(flags == Platform::CreateNewProcessGroup && ownStartupInfo && thread == nullptr
					? commandLine : "?");
		}
		return NextProcess;
	};
	Platform::WaitProcessHandler = [](void *, unsigned milliseconds) -> unsigned {
		Waits.push_back(milliseconds);
		return WaitAnswer;
	};
	Platform::TerminateProcessHandler = [](void *, unsigned) -> int {
		++Terminates;
		return TerminateAnswer;
	};
	Platform::FocusHandler = [](void * window) -> void * {
		Focused = window;
		return nullptr;
	};
	int window = 0;
	void * const savedWindow = Game::hWnd;
	Game::hWnd = &window;

	FakeWinsock winsock;
	WinsockInterfaceClass * const savedWinsock = WinsockInterfaceClass::Instance;
	WinsockInterfaceClass::Instance = &winsock;

	TestStart(winsock);
	TestChoose();
	TestWait();

	WinsockInterfaceClass::Instance = savedWinsock;
	Game::hWnd = savedWindow;
	Platform::CreateProcessHandler = nullptr;
	Platform::WaitProcessHandler = nullptr;
	Platform::TerminateProcessHandler = nullptr;
	Platform::FocusHandler = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
