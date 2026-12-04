// VERIFIES 0x53F5F0 (IPXConnClass::Open_Socket, the socket given)
// VERIFIES 0x53F630 (IPXConnClass::Close_Sockets)
// VERIFIES 0x540C50 (IPXManagerClass::Get_IPX_Status)
// VERIFIES 0x5410C0 (IPXManagerClass::Set_Connection_Info)
// VERIFIES 0x5422C0 (IPXManagerClass::Get_Bad_Connection)
// VERIFIES 0x5424E0 (IPXManagerClass::Global2_Response_Time)
// VERIFIES 0x5430A0 (IPXManagerClass::Discard_Global_Sends_To)
//
// The IPX code found between the functions (wave 25b, middle range).
// Expected values by hand from the disassembly. The interface is a fake
// whose slots record what they are asked (as in w16n_ipxconn_test.cpp);
// the global channel's slot 16 is recorded by a subclass.
#include "ipx/commbufferclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdio>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::string calls;

class FakeWinsock : public WinsockInterfaceClass
{
public:
	bool Open_Socket(unsigned short socket) override
	{
		calls += 'O';
		Opened = socket;
		return OpenAnswer;
	}
	void Set_Net_Card(int card) override
	{
		calls += 'N';
		Card = card;
	}
	void Close_Sockets() override { calls += 'C'; }
	bool StartListening() override
	{
		calls += 'L';
		return true;
	}

	unsigned short Opened = 0;
	bool OpenAnswer = true;
	int Card = -1;
};

// A global channel whose slot 16 records its arguments.
struct Channel : IPXGlobalConnClass
{
	Channel() : IPXGlobalConnClass(2, 2, 20, 0x1234, 0x5678) {}
	int Discard_Sends_To(IPXAddressClass const * address, unsigned short port) override
	{
		++Asked;
		Address = address;
		Port = port;
		return 9;
	}
	int Asked = 0;
	IPXAddressClass const * Address = nullptr;
	unsigned short Port = 0;
};

void TestSockets()
{
	FakeWinsock winsock;
	WinsockInterfaceClass * const saved = WinsockInterfaceClass::Instance;
	WinsockInterfaceClass::Instance = &winsock;
	IPXConnClass::NetCard = 3;
	IPXConnClass::SocketOpened = 7;
	IPXConnClass::Listening = 0;
	IPXConnClass::Open_Socket(static_cast<unsigned short>(0x1A2B));
	Check("open socket: the card, then the socket given", calls == "NO" && winsock.Card == 3
		&& winsock.Opened == 0x1A2B);
	Check("open socket: opened, not listening", IPXConnClass::SocketOpened == 1 && IPXConnClass::Listening == 0);
	winsock.OpenAnswer = false;
	IPXConnClass::Open_Socket(static_cast<unsigned short>(5));
	Check("open socket: refused", IPXConnClass::SocketOpened == 0 && winsock.Opened == 5);

	calls.clear();
	IPXConnClass::SocketOpened = 1;
	IPXConnClass::Close_Sockets();
	Check("close sockets: closed, not opened", calls == "C" && IPXConnClass::SocketOpened == 0);
	WinsockInterfaceClass::Instance = saved;
	IPXConnClass::NetCard = 0;
}

void TestManager()
{
	IPXManagerClass manager;
	manager.IPXStatus = 0xA5;
	manager.BadConnection = -4;
	Check("IPX status", manager.Get_IPX_Status() == 0xA5);
	Check("bad connection", manager.Get_Bad_Connection() == -4);

	// The second global connection's response time.
	Check("second response time: none, 0", manager.Global2_Response_Time() == 0);
	IPXGlobalConnClass second(2, 2, 20, 0x1234, 0x5678);
	second.Init();
	second.Queue->AverageResponseTime = 17;
	manager.IPXGlobalConn2 = &second;
	Check("second response time", manager.Global2_Response_Time() == 17);
	manager.IPXGlobalConn2 = nullptr;

	// The global channel's discard: nothing without one.
	IPXAddressClass const address;
	manager.Discard_Global_Sends_To(&address, 0x99);
	Channel channel;
	manager.GlobalChannel = &channel;
	manager.Discard_Global_Sends_To(&address, 0x99);
	Check("discard sends: its slot 16 with the address and port", channel.Asked == 1 && channel.Address == &address
		&& channel.Port == 0x99);
	manager.GlobalChannel = nullptr;

	// A connection's id and name.
	IPXConnClass first;
	IPXConnClass other;
	manager.Connection[0] = &first;
	manager.Connection[1] = &other;
	manager.NumConnections = 2;
	manager.Set_Connection_Info(1, 6, u"Ann");
	Check("connection info: id and name", other.ID == 6 && other.Name[0] == u'A' && other.Name[2] == u'n'
		&& other.Name[3] == 0 && first.ID == 0 && first.Name[0] == 0);
	manager.Set_Connection_Info(2, 8, u"no");
	Check("connection info: past the count, nothing", other.ID == 6 && first.ID == 0);
	manager.Connection[0] = nullptr;
	manager.Connection[1] = nullptr;
	manager.NumConnections = 0;
}

} // namespace

int main()
{
	TestSockets();
	TestManager();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
