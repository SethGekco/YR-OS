// The network interface over UDP (wave 16b, upper range): every slot of
// UDPInterfaceClass over the platform's WSOCK32 stand-ins (socket, bind,
// gethostbyname, recvfrom, sendto, closesocket and WSAAsyncSelect steered
// and recorded by handlers). Expected values by hand from the disassembly;
// the packets' CRC words from the class's own Build_Packet_CRC (slot 21,
// converted and tested in w16n_winsock_test).
// VERIFIES 0x7B2DB0
// VERIFIES 0x7B2E50
// VERIFIES 0x7B4170
// VERIFIES 0x7B36C0
// VERIFIES 0x7B3720
// VERIFIES 0x7B3890
// VERIFIES 0x7B3900
// VERIFIES 0x7B2FF0
// VERIFIES 0x7B2F90
// VERIFIES 0x7B40F0
// VERIFIES 0x7B4100
// VERIFIES 0x7B3450
// VERIFIES 0x7B3AA0
// VERIFIES 0x7B4140
// VERIFIES 0x7B4150
// VERIFIES 0x7B30B0
// VERIFIES 0x7B4160
// VERIFIES 0x7B3430
// VERIFIES 0x7B31E0
// VERIFIES 0x7B3310
// VERIFIES 0x7B3A20
// VERIFIES 0x7B33D0
// VERIFIES 0x7B3920
// VERIFIES 0x7B39D0
#include "game/globals.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxconnclass.h"
#include "platform/byteorder.h"
#include "platform/window.h"
#include "platform/winsock.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "session/nodenametype.h"
#include "winsock/udpinterfaceclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what.c_str());
		++failures;
	}
}

char windowStandIn = 0;
std::vector<std::string> calls;
std::vector<int> socketsToMake;
int bindAnswer = 0;
std::vector<unsigned short> boundPorts;
std::vector<int> boundSockets;

struct Sent
{
	int Socket;
	std::vector<unsigned char> Data;
	unsigned Address;
	unsigned short Port;
};
std::vector<Sent> sent;
int sendAnswer = 0; // 0: the length
int sendError = 0;

struct Waiting
{
	std::vector<unsigned char> Data;
	unsigned Address;
	unsigned short Port;
};
Waiting waiting;
int recvAnswer = 0; // 0: the data's length

unsigned Net(unsigned char a, unsigned char b, unsigned char c, unsigned char d)
{
	// The address as it travels, read as a little-endian word.
	return static_cast<unsigned>(a) | static_cast<unsigned>(b) << 8 | static_cast<unsigned>(c) << 16
		| static_cast<unsigned>(d) << 24;
}

void Install()
{
	Platform::SocketHandler = [](int family, int type, int protocol) {
		calls.push_back("socket " + std::to_string(family) + " " + std::to_string(type) + " "
			+ std::to_string(protocol));
		if (socketsToMake.empty()) {
			return -1;
		}
		int const made = socketsToMake.front();
		socketsToMake.erase(socketsToMake.begin());
		return made;
	};
	Platform::BindHandler = [](int socket, Platform::WinsockAddress const * address, int length) {
		calls.push_back("bind " + std::to_string(socket));
		boundSockets.push_back(socket);
		boundPorts.push_back(Platform_SwapBytes16(address->Port));
		Check("bind: AF_INET, any interface, 16 bytes", address->Family == 2 && address->Address == 0 && length == 16);
		return bindAnswer;
	};
	Platform::CloseSocketHandler = [](int socket) {
		calls.push_back("close " + std::to_string(socket));
		return 0;
	};
	Platform::AsyncSelectHandler = [](int socket, void * window, unsigned message, long events) {
		calls.push_back("select " + std::to_string(socket) + (window == &windowStandIn ? " window " : " other ")
			+ std::to_string(message) + " " + std::to_string(events));
		return 0;
	};
	Platform::CleanupHandler = []() {
		calls.push_back("cleanup");
		return 0;
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		calls.push_back("message " + std::string(window == &windowStandIn ? "window " : "other ")
			+ std::to_string(message) + " " + std::to_string(wParam) + " " + std::to_string(lParam));
		return 0;
	};
	Platform::SendToHandler = [](int socket, void const * buffer, int length, int flags,
		Platform::WinsockAddress const * to, int toLength) {
		Check("sendto: no flags, 16 bytes of address", flags == 0 && toLength == 16 && to->Family == 2);
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		sent.push_back(Sent{socket, std::vector<unsigned char>(bytes, bytes + length), to->Address,
			Platform_SwapBytes16(to->Port)});
		if (sendAnswer != 0) {
			Platform::WinsockLastError = sendError;
			return sendAnswer;
		}
		return length;
	};
	Platform::RecvFromHandler = [](int socket, void * buffer, int length, int flags, Platform::WinsockAddress * from,
		int * fromLength) {
		calls.push_back("recvfrom " + std::to_string(socket));
		Check("recvfrom: 0x280 bytes, no flags, 16 bytes of address", length == 0x280 && flags == 0
			&& *fromLength == 16);
		std::memcpy(buffer, waiting.Data.data(), waiting.Data.size());
		from->Family = 2;
		from->Address = waiting.Address;
		from->Port = Platform_SwapBytes16(waiting.Port);
		return recvAnswer != 0 ? recvAnswer : static_cast<int>(waiting.Data.size());
	};
}

void Uninstall()
{
	Platform::SocketHandler = nullptr;
	Platform::BindHandler = nullptr;
	Platform::CloseSocketHandler = nullptr;
	Platform::AsyncSelectHandler = nullptr;
	Platform::CleanupHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	Platform::SendToHandler = nullptr;
	Platform::RecvFromHandler = nullptr;
	Platform::GetHostByNameHandler = nullptr;
}

void TestConstruction()
{
	auto udp = std::make_unique<UDPInterfaceClass>();
	Check("constructed: no port, no spare sockets, none selected, nothing marked", udp->Port == 0
		&& udp->NextSpareSocket == 0 && udp->Socket == -1 && udp->NextAddressPort == 0);
	Check("constructed: both lists empty, growing by 10", udp->BroadcastAddresses.Count == 0
		&& udp->BroadcastAddresses.CapacityIncrement == 10 && udp->LocalAddresses.Count == 0
		&& udp->LocalAddresses.CapacityIncrement == 10);
	Check("constructed: the base class's part", udp->MaxPacketSize == 0x240 && udp->WinsockInterfaceClass::Socket == -1
		&& udp->AlternateSocket == -1 && !udp->WinsockInitialised);
	Check("the protocol: 2", udp->Slot_13() == 2);
}

void TestBroadcastAddresses()
{
	auto udp = std::make_unique<UDPInterfaceClass>();
	udp->Slot_11("10.0.0.255", 0);
	udp->Slot_11("192.168.1.255", 5000);
	udp->Slot_11("7.8", 6); // two numbers parsed, the rest the stack's (0 under FIX UDPAddressUnparsed)
	Check("broadcast addresses: three", udp->BroadcastAddresses.Count == 3);
	Check("broadcast addresses: the bytes", std::memcmp(udp->BroadcastAddresses.Items[0], "\x0A\x00\x00\xFF", 4) == 0
		&& std::memcmp(udp->BroadcastAddresses.Items[1], "\xC0\xA8\x01\xFF", 4) == 0
		&& std::memcmp(udp->BroadcastAddresses.Items[2], "\x07\x08", 2) == 0);
	if constexpr (Fixes::Enabled) {
		Check("broadcast addresses: the unparsed numbers 0 (FIX UDPAddressUnparsed)",
			std::memcmp(udp->BroadcastAddresses.Items[2], "\x07\x08\x00\x00", 4) == 0);
	}
	Check("broadcast addresses: the ports, the game port for 0", udp->words3F350[0] == 1234
		&& udp->words3F350[1] == 5000 && udp->words3F350[2] == 6);
	udp->Slot_12();
	Check("broadcast addresses: all forgotten", udp->BroadcastAddresses.Count == 0);
}

void TestSockets()
{
	auto udp = std::make_unique<UDPInterfaceClass>();
	udp->WinsockInterfaceClass::Socket = 3;
	socketsToMake = {7};
	Check("open: true", udp->OpenSocket(0));
	Check("open: the old socket closed, a UDP socket bound to the game port", calls == (std::vector<std::string>{
		"close 3", "socket 2 2 0", "bind 7"}) && boundPorts.back() == 1234 && udp->Port == 0
		&& udp->WinsockInterfaceClass::Socket == 7);
	int value = -1;
	Check("open: no lingering, the buffer sizes set", Platform::Winsock_Option(7, 0xFFFF, 0x80, &value) && value == 0
		&& Platform::Winsock_Option(7, 0xFFFF, 0x1002, &value) && value == 0x20000);
	calls.clear();
	socketsToMake = {8};
	Check("open on 4000: true", udp->OpenSocket(4000) && udp->Port == 4000 && boundPorts.back() == 4000
		&& udp->WinsockInterfaceClass::Socket == 8);
	calls.clear();
	socketsToMake = {9};
	bindAnswer = -1;
	udp->AlternateSocket = 11;
	Check("open, the bind failing: false, every socket closed", !udp->OpenSocket(4001)
		&& calls == (std::vector<std::string>{"close 8", "socket 2 2 0", "bind 9", "close 9", "close 11"})
		&& udp->WinsockInterfaceClass::Socket == -1 && udp->AlternateSocket == -1);
	bindAnswer = 0;
	calls.clear();
	socketsToMake = {};
	Check("open, no socket: false", !udp->OpenSocket(0) && calls == (std::vector<std::string>{"socket 2 2 0"}));
	calls.clear();

	// Spare sockets.
	Check("spare: port 0 refused", !udp->Open_Spare_Socket(0) && calls.empty());
	socketsToMake = {20, 21};
	Check("spare: two opened", udp->Open_Spare_Socket(5000) && udp->Open_Spare_Socket(5001)
		&& udp->NextSpareSocket == 2 && udp->SpareSockets[0] == 20 && udp->SpareSockets[1] == 21
		&& udp->SpareSocketPorts[1] == 5001 && boundPorts.back() == 5001);
	Check("spare: the options set", Platform::Winsock_Option(21, 0xFFFF, 0x1001, &value) && value == 0x20000);
	calls.clear();
	Check("spare: a port with one already", !udp->Open_Spare_Socket(5000) && calls.empty());
	socketsToMake = {22};
	bindAnswer = -1;
	Check("spare: the bind failing, closed", !udp->Open_Spare_Socket(5002) && calls == (std::vector<std::string>{
		"socket 2 2 0", "bind 22", "close 22"}) && udp->NextSpareSocket == 2);
	bindAnswer = 0;
	calls.clear();

	udp->Select_Spare_Socket(5001);
	Check("select: the spare socket of the port", udp->Socket == 21);
	udp->Select_Spare_Socket(1234);
	Check("select: the game port, none", udp->Socket == -1);
	udp->Select_Spare_Socket(5000);
	udp->Select_Spare_Socket(4999);
	Check("select: no such port, none", udp->Socket == -1);
	udp->Select_Spare_Socket(5000);
	udp->Close_Spare_Socket(5000);
	Check("close spare: the one closed, the rest moved down, the selection dropped",
		calls == (std::vector<std::string>{"close 20"}) && udp->NextSpareSocket == 1 && udp->SpareSockets[0] == 21
		&& udp->SpareSocketPorts[0] == 5001 && udp->Socket == -1);
	calls.clear();
	udp->Close_Spare_Socket(5000);
	Check("close spare: none for the port", calls.empty());
	socketsToMake = {23, 24, 25, 26, 27, 28, 29, 30};
	for (unsigned short port = 6000; port < 6007; ++port) {
		udp->Open_Spare_Socket(port);
	}
	Check("spare: eight", udp->NextSpareSocket == 8);
	calls.clear();
	if constexpr (Fixes::Enabled) { // the executable writes a ninth past the eight slots
		Check("spare: a ninth refused (FIX UDPSpareSocketBound)", !udp->Open_Spare_Socket(6100)
			&& udp->NextSpareSocket == 8 && calls == (std::vector<std::string>{"socket 2 2 0", "bind 30", "close 30"}));
	} else {
		socketsToMake.clear(); // the socket the FIX case makes and closes
	}
	calls.clear();
	Game::hWnd = &windowStandIn;
	udp->Socket = 25;
	udp->Close_Spare_Sockets();
	Check("close spares: each turned off and closed", calls.size() == 16 && calls[0] == "select 21 window 0 0"
		&& calls[1] == "close 21" && calls[15] == "close 29" && udp->NextSpareSocket == 0 && udp->Socket == -1);
	calls.clear();
	boundPorts.clear();
}

void TestMarks()
{
	auto udp = std::make_unique<UDPInterfaceClass>();
	unsigned const a = Net(10, 0, 0, 5);
	unsigned const b = Net(10, 0, 0, 6);
	Check("reachable: nothing marked", udp->Is_Reachable(&a, 1234));
	udp->Mark_Unreachable(&a, 1234);
	udp->Mark_Unreachable(&a, 1234);
	Check("marked: once", udp->NextAddressPort == 1 && udp->Addresses[0] == static_cast<int>(a) && udp->Ports[0] == 1234);
	Check("reachable: the address on another port, another address", udp->Is_Reachable(&a, 1235)
		&& udp->Is_Reachable(&b, 1234) && !udp->Is_Reachable(&a, 1234));
	for (unsigned short port = 1; port < 20; ++port) {
		udp->Mark_Unreachable(&b, port);
	}
	Check("marked: sixteen at most", udp->NextAddressPort == 16 && udp->Ports[15] == 15 && udp->Is_Reachable(&b, 16));
}

void TestOpenAndListen()
{
	Game::hWnd = &windowStandIn;
	auto udp = std::make_unique<UDPInterfaceClass>();
	udp->NextSpareSocket = 5; // the set-up forgets them
	Platform::GetHostByNameHandler = [](char const * name) -> Platform::WinsockHost * {
		calls.push_back(std::string("gethostbyname ") + name);
		static unsigned char first[4] = {192, 168, 1, 20};
		static unsigned char second[4] = {10, 0, 0, 20};
		static unsigned char * list[3] = {first, second, nullptr};
		static Platform::WinsockHost host;
		host.Addresses = list;
		return &host;
	};
	socketsToMake = {7, 8};
	Check("open sockets: true", udp->Open_Socket(99));
#ifndef _WIN32
	// Not on Windows (wave 28d): there the call is the real one (a null window, or real sockets).
	Check("open sockets: set up, the primary, the host looked up, the alternate", udp->WinsockInitialised
		&& udp->NextSpareSocket == 0 && calls == (std::vector<std::string>{"socket 2 2 0", "bind 7",
			"gethostbyname host", "socket 2 2 0", "bind 8"}) && boundPorts == (std::vector<unsigned short>{1234, 1236})
		&& udp->WinsockInterfaceClass::Socket == 7 && udp->AlternateSocket == 8);
#endif
	int value = -1;
	Check("open sockets: the alternate lingers no more, has its sizes", Platform::Winsock_Option(8, 0xFFFF, 0x80, &value)
		&& value == 0 && Platform::Winsock_Option(8, 0xFFFF, 0x1002, &value) && value == 0x20000);
	Check("local addresses: two", udp->Slot_18() == 2 && std::memcmp(udp->Slot_19(0), "\xC0\xA8\x01\x14", 4) == 0
		&& std::memcmp(udp->Slot_19(1), "\x0A\x00\x00\x14", 4) == 0);
	Check("messages: 0x474 primary and -1, 0x475 alternate, 0 other", udp->Socket_Message(7) == 0x474
		&& udp->Socket_Message(-1) == 0x474 && udp->Socket_Message(8) == 0x475 && udp->Socket_Message(9) == 0);
	calls.clear();

	// Listening: the base class's two, then the spare sockets.
	socketsToMake = {20};
	udp->Open_Spare_Socket(5000);
	calls.clear();
	Check("listen: true", udp->StartListening());
	Check("listen: primary, alternate, then the spare one as the primary's", calls == (std::vector<std::string>{
		"select 7 window 1140 3", "select 8 window 1141 3", "select 20 window 1140 3"}));
	calls.clear();
	Platform::AsyncSelectHandler = [](int socket, void *, unsigned, long) {
		calls.push_back("select " + std::to_string(socket));
		return socket == 7 ? -1 : 0;
	};
	Check("listen: the base failing still answers true (quirk)", udp->StartListening()
		&& calls == (std::vector<std::string>{"select 7"}));
	calls.clear();
	Platform::AsyncSelectHandler = [](int socket, void *, unsigned, long) {
		calls.push_back("select " + std::to_string(socket));
		return socket == 20 ? -1 : 0;
	};
	Check("listen: a spare socket failing, false", !udp->StartListening()
		&& calls == (std::vector<std::string>{"select 7", "select 8", "select 20"}));
	Install();
	calls.clear();
	udp->StopListening();
	Check("stop: the base class's two, then the spare sockets closed", calls == (std::vector<std::string>{
		"select 7 window 0 0", "select 8 window 0 0", "select 20 window 0 0", "close 20"}) && udp->NextSpareSocket == 0);
	calls.clear();

	// A second set-up: the local addresses replaced. No host found (the
	// executable reads the null host's list, FIX UDPNoHostEntry): a host
	// of no addresses in the default build.
	Platform::GetHostByNameHandler = [](char const *) -> Platform::WinsockHost * {
		if constexpr (Fixes::Enabled) {
			return nullptr;
		}
		static unsigned char * none[1] = {nullptr};
		static Platform::WinsockHost empty;
		empty.Addresses = none;
		return &empty;
	};
	socketsToMake = {9, 10};
	Check("open sockets again: true", udp->Open_Socket(0) && udp->Slot_18() == 0);
	calls.clear();
	Platform::GetHostByNameHandler = nullptr;

	// Destroyed: Close through this class's slots.
	socketsToMake = {21};
	udp->Open_Spare_Socket(5005);
	udp->Slot_11("10.0.0.255", 0);
	calls.clear();
	udp.reset();
	Check("destroyed: stop listening (spare sockets too), the sockets closed, WSACleanup",
		calls == (std::vector<std::string>{"select 9 window 0 0", "select 10 window 0 0", "select 21 window 0 0",
			"close 21", "close 9", "close 10", "cleanup"}));
	calls.clear();
	boundPorts.clear();
}

// A set-up interface with the primary socket 7 and the alternate 8.
std::unique_ptr<UDPInterfaceClass> Ready()
{
	auto udp = std::make_unique<UDPInterfaceClass>();
	udp->WinsockInterfaceClass::Socket = 7;
	udp->AlternateSocket = 8;
	return udp;
}

void TestWrite()
{
	Game::hWnd = &windowStandIn;
	auto udp = Ready();
	udp->Slot_11("10.0.0.255", 0);
	udp->Slot_11("192.168.1.255", 5000);
	IPXAddressClass const everyone; // the broadcast address
	char const data[] = "hello";
	udp->WriteTo(data, 5, &everyone, 12, false, false, 77);
	Check("write to all: one buffer per broadcast address", udp->OutBuffers.Count == 2
		&& udp->StaticOutBuffersInUse == 2);
	UDPInterfaceClass::WinsockBufferType const * first = udp->OutBuffers.Items[0];
	UDPInterfaceClass::WinsockBufferType const * second = udp->OutBuffers.Items[1];
	unsigned word = 0;
	std::memcpy(&word, first->Header + 4, 4);
	Check("write to all: the first's address, port, data, broadcast", word == Net(10, 0, 0, 255)
		&& first->SrcPort == 1234 && first->BufferLen == 5 && std::memcmp(first->Buffer, "hello", 5) == 0
		&& first->IsBroadcast && first->Header[0] == 0 && first->Header[8] == 0);
	std::memcpy(&word, second->Header + 4, 4);
	Check("write to all: the second's", word == Net(192, 168, 1, 255) && second->SrcPort == 5000);
	Check("write to all: the window told for each", calls == (std::vector<std::string>{
		"message window 1140 0 2", "message window 1140 0 2"}));
	calls.clear();
	unsigned const crc = static_cast<unsigned>(first->CRC);

	// Sent in order on FD_WRITE.
	Check("FD_WRITE: 0", udp->Slot_16(&windowStandIn, 0x474, 7, 2) == 0);
	Check("FD_WRITE: the CRC word and the data to the address and port", sent.size() == 1 && sent[0].Socket == 7
		&& sent[0].Data.size() == 9 && sent[0].Address == Net(10, 0, 0, 255) && sent[0].Port == 1234
		&& sent[0].Data[0] == (crc & 0xFF) && std::memcmp(sent[0].Data.data() + 4, "hello", 5) == 0);
	Check("FD_WRITE: off the queue, handed back", udp->OutBuffers.Count == 1 && udp->StaticOutBuffersInUse == 1
		&& !first->InUse);

	// sendto failing: kept, the socket's error cleared.
	sendAnswer = -1;
	sendError = 10054;
	int const options = Platform::WinsockOptionLog;
	udp->Slot_16(&windowStandIn, 0x474, 7, 2);
	Check("FD_WRITE, sendto failing: kept, the error cleared", udp->OutBuffers.Count == 1
		&& Platform::WinsockOptionLog == options + 1);
	// WSAEWOULDBLOCK: dropped unsent (quirk).
	sendError = 10035;
	udp->Slot_16(&windowStandIn, 0x474, 7, 2);
	Check("FD_WRITE, would block: dropped", udp->OutBuffers.Count == 0 && udp->StaticOutBuffersInUse == 0);
	sendAnswer = 0;
	sent.clear();
	Check("FD_WRITE, nothing queued: 0, nothing sent", udp->Slot_16(&windowStandIn, 0x474, 7, 2) == 0 && sent.empty());

	// An address marked unreachable: dropped unsent.
	IPXAddressClass::Protocol = IPXAddressClass::ProtocolPort;
	unsigned char to[16] = {};
	unsigned const peer = Net(10, 0, 0, 9);
	std::memcpy(to + 4, &peer, 4);
	udp->Mark_Unreachable(&peer, 4444);
	udp->WriteTo(data, 5, to, 16, false, false, 4444);
	Check("write to one: the base class's WriteTo", udp->OutBuffers.Count == 1 && !udp->OutBuffers.Items[0]->IsBroadcast);
	udp->Slot_16(&windowStandIn, 0x474, 7, 2);
	Check("FD_WRITE, unreachable: dropped unsent", sent.empty() && udp->OutBuffers.Count == 0);
	// Port 0: the game port.
	udp->WriteTo(data, 5, to, 16, false, false, 0);
	udp->Slot_16(&windowStandIn, 0x474, 7, 2);
	Check("FD_WRITE, port 0: the game port", sent.size() == 1 && sent[0].Port == 1234 && sent[0].Address == peer);
	sent.clear();

	// The alternate socket: anything not for this computer to 127.0.0.1:1235.
	udp->WriteTo(data, 5, to, 16, true, false, 4000);
	calls.clear();
	udp->Slot_16(&windowStandIn, 0x475, 8, 2);
	Check("FD_WRITE, alternate: to this computer's port 1235", sent.size() == 1 && sent[0].Socket == 8
		&& sent[0].Address == Net(127, 0, 0, 1) && sent[0].Port == 1235 && udp->AltOutBuffers.Count == 0
		&& udp->StaticAltOutBuffersInUse == 0);
	sent.clear();
	unsigned char local[16] = {};
	unsigned const loopback = Net(127, 0, 0, 1);
	std::memcpy(local + 4, &loopback, 4);
	udp->WriteTo(data, 5, local, 16, true, false, 4000);
	udp->Slot_16(&windowStandIn, 0x475, 8, 2);
	Check("FD_WRITE, alternate to 127.0.0.1: as addressed", sent.size() == 1 && sent[0].Port == 4000
		&& sent[0].Address == loopback);
	sent.clear();

	// A packet for LoopbackAddress's internet address: to the route server
	// process when there are no nodes.
	unsigned const routed = Net(1, 2, 3, 4);
	std::memcpy(UDPInterfaceClass::LoopbackAddress.NodeAddress, &routed, 4);
	unsigned char server[16] = {};
	std::memcpy(server + 4, &routed, 4);
	udp->WriteTo(data, 5, server, 16, false, false, 4000);
	udp->Slot_16(&windowStandIn, 0x474, 7, 2);
	Check("FD_WRITE, for the loopback address, no nodes: the route server process", sent.size() == 1
		&& sent[0].Address == loopback && sent[0].Port == static_cast<unsigned short>(RouteServer::Port));
	sent.clear();

	// A selected spare socket sends.
	udp->SpareSockets[0] = 20;
	udp->SpareSocketPorts[0] = 5000;
	udp->NextSpareSocket = 1;
	udp->Socket = 20;
	udp->WriteTo(data, 5, to, 16, false, false, 4000);
	udp->Slot_16(&windowStandIn, 0x474, 7, 2);
	Check("FD_WRITE, a spare socket selected: sent on it", sent.size() == 1 && sent[0].Socket == 20);
	sent.clear();
	udp->Socket = 21; // not one of them
	udp->WriteTo(data, 5, to, 16, false, false, 4000);
	udp->Slot_16(&windowStandIn, 0x474, 7, 2);
	Check("FD_WRITE, a selection that is no spare socket: the primary", sent.size() == 1 && sent[0].Socket == 7);
	sent.clear();
	udp->NextSpareSocket = 0;
	udp->Socket = -1;

	// An error code in the event: the error cleared, nothing sent.
	udp->WriteTo(data, 5, to, 16, false, false, 4000);
	Check("FD_WRITE with an error: 0, kept", udp->Slot_16(&windowStandIn, 0x474, 7, 2 | (10054 << 16)) == 0
		&& sent.empty() && udp->OutBuffers.Count == 1);
	Check("another message: 1", udp->Slot_16(&windowStandIn, 0x400, 7, 2) == 1);
	Check("another event: 0", udp->Slot_16(&windowStandIn, 0x474, 7, 8) == 0 && udp->OutBuffers.Count == 1);
	IPXAddressClass::Protocol = IPXAddressClass::ProtocolNetwork;
	std::memset(UDPInterfaceClass::LoopbackAddress.NodeAddress, 0xFF, 6);
	calls.clear();
}

// A packet as it arrives: its CRC word (as Build_Packet_CRC makes it,
// spoiled when `bad`) and the data.
std::vector<unsigned char> Packet(UDPInterfaceClass & udp, char const * text, bool bad)
{
	auto * const scratch = new UDPInterfaceClass::WinsockBufferType;
	scratch->BufferLen = static_cast<int>(std::strlen(text));
	std::memcpy(scratch->Buffer, text, static_cast<std::size_t>(scratch->BufferLen));
	udp.Build_Packet_CRC(scratch);
	unsigned crc = static_cast<unsigned>(scratch->CRC) + (bad ? 1u : 0u);
	delete scratch;
	std::vector<unsigned char> data(4);
	std::memcpy(data.data(), &crc, 4);
	data.insert(data.end(), text, text + std::strlen(text));
	return data;
}

void TestRead()
{
	auto udp = Ready();
	unsigned char own[4] = {10, 0, 0, 20};
	unsigned char * const copy = new unsigned char[4];
	std::memcpy(copy, own, 4);
	udp->LocalAddresses.AddItem(copy);

	waiting = Waiting{Packet(*udp, "abcdef", false), Net(10, 0, 0, 5), 1234};
	Check("FD_READ: 0", udp->Slot_16(&windowStandIn, 0x474, 7, 1) == 0);
	Check("FD_READ: read on the primary socket", calls == (std::vector<std::string>{"recvfrom 7"}));
	calls.clear();
	Check("FD_READ: one packet in", udp->InBuffers.Count == 1 && udp->StaticInBuffersInUse == 1);
	UDPInterfaceClass::WinsockBufferType const * packet = udp->InBuffers.Items[0];
	unsigned word = 0;
	std::memcpy(&word, packet->Header + 4, 4);
	Check("FD_READ: the data, the sender and its port", packet->BufferLen == 6
		&& std::memcmp(packet->Buffer, "abcdef", 6) == 0 && word == Net(10, 0, 0, 5) && packet->SrcPort == 1234
		&& !packet->Bool1 && !packet->Bool2 && packet->Header[0] == 0);

	// From this computer's own address: ignored, unless over a route server.
	waiting.Address = Net(10, 0, 0, 20);
	udp->Slot_16(&windowStandIn, 0x474, 7, 1);
	Check("FD_READ: an echo of our own ignored", udp->InBuffers.Count == 1);
	Game::Network::UseRouteServer = true;
	udp->Slot_16(&windowStandIn, 0x474, 7, 1);
	Game::Network::UseRouteServer = false;
	Check("FD_READ: over a route server taken", udp->InBuffers.Count == 2);
	// On the alternate socket: taken, marked alternate.
	udp->Slot_16(&windowStandIn, 0x475, 8, 1);
	Check("FD_READ, alternate: taken from socket 8, marked", udp->InBuffers.Count == 3 && udp->InBuffers.Items[2]->Bool1
		&& calls.back() == "recvfrom 8");

	// From 127.0.0.1: LoopbackAddress, port 0.
	waiting.Address = Net(127, 0, 0, 1);
	udp->Slot_16(&windowStandIn, 0x474, 7, 1);
	packet = udp->InBuffers.Items[3];
	Check("FD_READ, from 127.0.0.1: the loopback address, port 0", udp->InBuffers.Count == 4 && packet->SrcPort == 0
		&& std::memcmp(packet->Header, &UDPInterfaceClass::LoopbackAddress, 12) == 0);

	// A spare socket's message reads on it.
	udp->SpareSockets[0] = 20;
	udp->NextSpareSocket = 1;
	calls.clear();
	udp->Slot_16(&windowStandIn, 0x474, 20, 1);
	Check("FD_READ, a spare socket's: read on it", calls == (std::vector<std::string>{"recvfrom 20"}));
	calls.clear();
	udp->Slot_16(&windowStandIn, 0x474, 21, 1);
	Check("FD_READ, an unknown socket: the primary", calls == (std::vector<std::string>{"recvfrom 7"}));
	calls.clear();
	udp->NextSpareSocket = 0;
	int const before = udp->InBuffers.Count;

	// A malformed packet: dropped, the out buffers' count goes down (quirk).
	waiting = Waiting{Packet(*udp, "abcdef", true), Net(10, 0, 0, 5), 1234};
	UDPInterfaceClass::MalformedPacketSeen = false;
	int const outInUse = udp->StaticOutBuffersInUse;
	int const inInUse = udp->StaticInBuffersInUse;
	udp->Slot_16(&windowStandIn, 0x474, 7, 1);
	Check("FD_READ, malformed: dropped, noted", udp->InBuffers.Count == before && UDPInterfaceClass::MalformedPacketSeen);
	Check("FD_READ, malformed: the in buffer freed, the out count lowered (quirk)",
		udp->StaticOutBuffersInUse == outInUse - 1 && udp->StaticInBuffersInUse == inInUse + 1);
	UDPInterfaceClass::MalformedPacketSeen = false;

	// Simulated loss of 100 percent: every packet dropped.
	waiting = Waiting{Packet(*udp, "abcdef", false), Net(10, 0, 0, 5), 1234};
	WinsockInterfaceClass::Unknown_B780A0 = 100;
	udp->Slot_16(&windowStandIn, 0x474, 7, 1);
	WinsockInterfaceClass::Unknown_B780A0 = 0;
	Check("FD_READ, all lost: dropped", udp->InBuffers.Count == before);

	// Nothing read, an error from recvfrom, an error code in the event.
	recvAnswer = -1;
	int const options = Platform::WinsockOptionLog;
	udp->Slot_16(&windowStandIn, 0x474, 7, 1);
	Check("FD_READ, recvfrom failing: the error cleared", udp->InBuffers.Count == before
		&& Platform::WinsockOptionLog == options + 1);
	recvAnswer = 0;
	waiting.Data.clear();
	udp->Slot_16(&windowStandIn, 0x474, 7, 1);
	Check("FD_READ, nothing: nothing", udp->InBuffers.Count == before);
	calls.clear();
	udp->Slot_16(&windowStandIn, 0x474, 7, 1 | (10054 << 16));
	Check("FD_READ with an error: not read, the error cleared", calls.empty()
		&& Platform::WinsockOptionLog == options + 2);
}

} // namespace

int main()
{
	void * const savedWindow = Game::hWnd;
	Install();
	TestConstruction();
	TestBroadcastAddresses();
	TestSockets();
	TestMarks();
	TestOpenAndListen();
	TestWrite();
	TestRead();
	Uninstall();
	Game::hWnd = savedWindow;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
