#include "ipx/ipxconnclass.h"

#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "ipx/ipxmanagerclass.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/sessionclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstring>

unsigned short IPXConnClass::ConfiguredSocket = 0; // 0xAA0568
int IPXConnClass::ConfiguredValue548 = 0;          // 0xAA0548
int IPXConnClass::ConfiguredValue55C = 0;          // 0xAA055C
int IPXConnClass::ConfiguredValue578 = 0;          // 0xAA0578
int IPXConnClass::ConfiguredValue530 = 0;          // 0xAA0530
int IPXConnClass::ConfiguredValue508 = 0;          // 0xAA0508
int IPXConnClass::ConfiguredValue56C = 0;          // 0xAA056C
int IPXConnClass::Configured = 0;                  // 0xAA05A4
int IPXConnClass::SocketOpened = 0;                // 0xAA05A8
int IPXConnClass::Listening = 0;                   // 0xAA05AC
int & IPXConnClass::NetCard = GameOptionsClass::Instance.NetCard; // 0xA8EBB4, +0x54

namespace RouteServer {
IPXAddressClass Address; // 0xA8DBA4 (the executable's starts zeroed; the broadcast address here until set)
int Port = 0x4D5;        // 0x841F3C
int OwnPort = 0;         // 0xA8DBBC
} // namespace RouteServer

// gamemd 0x53F430 IPXConnClass::IPXConnClass(int, int, int, unsigned short, IPXAddressClass *, int, wchar_t const *, int) (?)
IPXConnClass::IPXConnClass(int numsend, int numreceive, int maxlen, unsigned short magicnum,
	IPXAddressClass const * address, int id, WideChar const * name, int extralen)
	: ConnectionClass(numsend, numreceive, maxlen, magicnum, 2, 0xFFFFFFFFu, 0x3C, extralen) // 0x48BE60
{
	// Address: the broadcast address (0x53ECB0), then the twelve bytes
	// at `address` when given.
	if (address != nullptr) {
		Address = *address;
	}
	ID = id; // +0x64
	// wcscpy (0x7CA489) in the executable; cut at the name's end here.
	int i = 0;
	for (; i < 39 && name[i] != 0; ++i) {
		Name[i] = name[i];
	}
	Name[i] = 0;
	unsigned char network[4];
	Address.Get(network, Node); // 0x53EDA0; the network number is dropped
	unknown_60 = 0;
}

// The deleting destructor (slot 0): IPXConnClass's vtable, then the body
// of ConnectionClass's (0x48BEE0). (Its marker carried a ';' before wave
// 22b, which the ledger's pattern does not take.)
// gamemd 0x53F850 IPXConnClass::~IPXConnClass()
IPXConnClass::~IPXConnClass() = default;

// gamemd 0x53F4F0 IPXConnClass::Configure(unsigned short, int, int, int, int, int, int) (?)
void IPXConnClass::Configure(unsigned short socket, int value548, int value55C, int value578, int value530,
	int value508, int value56C)
{
	ConfiguredSocket = socket; // the low word of 0xAA0568
	ConfiguredValue548 = value548;
	ConfiguredValue55C = value55C;
	ConfiguredValue578 = value578;
	ConfiguredValue530 = value530;
	ConfiguredValue508 = value508;
	ConfiguredValue56C = value56C;
	Configured = 1;
}

// gamemd 0x53F540 IPXConnClass::Open_Socket() (?)
int IPXConnClass::Open_Socket()
{
	WinsockInterfaceClass * const winsock = WinsockInterfaceClass::Instance; // 0x887628, read unchecked
	winsock->Set_Net_Card(NetCard);                                         // slot 20
	SocketOpened = winsock->Open_Socket(ConfiguredSocket) ? 1 : 0;          // slot 15; the byte answered
	if (SocketOpened != 0) {
		if (winsock->StartListening()) { // slot 7
			Listening = 1;
			return 1;
		}
		winsock->Close_Sockets(); // slot 1
		SocketOpened = 0;
	}
	return 0;
}

// gamemd 0x53F5B0 IPXConnClass::Close_Socket() (?)
int IPXConnClass::Close_Socket()
{
	if (WinsockInterfaceClass::Instance != nullptr) {
		WinsockInterfaceClass::Instance->StopListening(); // slot 8
	}
	Listening = 0;
	return 1;
}

// gamemd 0x53F5F0 IPXConnClass::Open_Socket(unsigned short) (?)
void IPXConnClass::Open_Socket(unsigned short socket)
{
	WinsockInterfaceClass::Instance->Set_Net_Card(NetCard); // 0x887628, read unchecked; slot 20
	SocketOpened = WinsockInterfaceClass::Instance->Open_Socket(socket) ? 1 : 0; // slot 15; the byte answered
}

// gamemd 0x53F630 IPXConnClass::Close_Sockets() (?)
void IPXConnClass::Close_Sockets()
{
	WinsockInterfaceClass::Instance->Close_Sockets(); // 0x887628, read unchecked; slot 1
	SocketOpened = 0; // 0xAA05A8
}

// gamemd 0x53F830 IPXConnClass::Broadcast(void *, int) (?)
int IPXConnClass::Broadcast(void const * buf, int buflen)
{
	if (WinsockInterfaceClass::Instance != nullptr) {
		WinsockInterfaceClass::Instance->Broadcast(buf, buflen, false); // slot 4
	}
	return 1;
}

// gamemd 0x53F5D0 IPXConnClass::Send(void *, int, void *, int, bool, unsigned short) (?)
int IPXConnClass::Send(void const * buf, int buflen, void const *, int, bool alternate, unsigned short)
{
	// The packet buffer is the queue's; Send_To writes into its header.
	return Send_To(const_cast<void *>(buf), buflen, &Address, nullptr, alternate, 0); // slot 10
}

// gamemd 0x53F650 IPXConnClass::Send_To(void *, int, IPXAddressClass *, void *, bool, unsigned short) (?)
int IPXConnClass::Send_To(void * buf, int buflen, IPXAddressClass const * address, void const * network, bool alternate,
	unsigned short)
{
	unsigned char * const packet = static_cast<unsigned char *>(buf);
	IPXAddressClass to = *address; // the broadcast address (0x53ECB0), then the copy
	if (network != nullptr) {
		unsigned char ignored[4];
		unsigned char node[6];
		address->Get(ignored, node);   // 0x53EDA0
		to.Set(static_cast<unsigned char const *>(network), node, 0); // 0x53ED20
	}
	int port = 0;
	bool routed = false;
	if (!alternate && Game::Network::UseRouteServer) { // 0xA8DBA0
		if (packet[3] == 0) { // the header's Forward byte
			char const channel = OwnerTalkClass::Instance.GetChannel(ID); // 0x663D60 on 0xB052D0
			if (channel == 0) { // never: GetChannel answers -1 (0xFF) for none
				return 0;
			}
			packet[3] = static_cast<unsigned char>(channel);
		}
		port = RouteServer::Port; // 0x841F3C
		to = RouteServer::Address; // 0xA8DBA4
		// The first node is this computer's player; the executable reads it
		// without looking at the count (no node: not the route server here).
		bool own = false;
		if (NodeNameType::Array.Count > 0) { // 0xA8DA84
			IPXAddressClass const & mine = reinterpret_cast<IPXAddressClass const &>(NodeNameType::Array.Items[0]->Address); // +0x28
			own = to == mine && to.IsSameNode(mine); // 0x53EE70, 0x53EF30
		}
		if (own) {
			routed = false; // this computer is the route server
		} else {
			port = RouteServer::OwnPort; // 0xA8DBBC
			std::uint16_t const routePort = static_cast<std::uint16_t>(RouteServer::Port);
			std::memcpy(packet + 0x0C, &routePort, 2);
			std::memset(packet + 0x08, 0, 4);
			routed = true;
		}
	}
	if (!routed) {
		std::memset(packet + 0x0C, 0, 2);
		std::memset(packet + 0x08, 0, 4);
	}
	if (SessionClass::Instance.GameMode == 4 && !Game::Network::UseRouteServer) { // 0xA8B238
		int const channel = IPXManagerClass::Instance.Channel_Index(this); // 0x541070
		// (The executable also tests channel 0 with the route server in use,
		// which cannot be here.)
		if (channel == -4) {
			// The multicast connection: 0xA8DBBC when its low word is set.
			if (static_cast<std::uint16_t>(RouteServer::OwnPort) != 0) {
				port = RouteServer::OwnPort;
			}
		} else if (channel >= 0 && channel < IPXManagerClass::Instance.Num_Connections()) { // 0x540F90
			int const house = IPXManagerClass::Instance.Connection_ID(channel); // 0x540FA0
			port = SessionClass::Instance.Port_Of_House(house); // 0x69BC20
		}
	}
	if (WinsockInterfaceClass::Instance != nullptr) { // 0x887628
		WinsockInterfaceClass::Instance->WriteTo(buf, buflen, &to, 0x0C, alternate, false,
			static_cast<unsigned short>(port)); // slot 3
	}
	return 1;
}
