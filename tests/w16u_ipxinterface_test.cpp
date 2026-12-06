// The network interface over IPX (wave 16b, upper range): every slot of
// IPXInterfaceClass of its own over the platform's WSOCK32 stand-ins
// (socket, bind, getsockopt, recvfrom, sendto and closesocket steered and
// recorded by handlers), and the Windows version object it reads.
// Expected values by hand from the disassembly; the packets' CRC words from
// the class's own Build_Packet_CRC (slot 21, converted and tested in
// w16n_winsock_test).
// VERIFIES 0x7B0D90
// VERIFIES 0x7B1790
// VERIFIES 0x7B1770
// VERIFIES 0x7B1780
// VERIFIES 0x7B0DD0
// VERIFIES 0x7B0F50
// VERIFIES 0x7B10C0
// VERIFIES 0x7B13D0
// VERIFIES 0x776EB0
#include "game/globals.h"
#include "ipx/ipxaddressclass.h"
#include "platform/byteorder.h"
#include "platform/osversion.h"
#include "platform/winsock.h"
#include "winsock/ipxinterfaceclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#ifdef _WIN32
// GetVersionExA itself, declared here (no <windows.h> in a test of the
// game's headers): OSVERSIONINFOA, 0x94 bytes.
struct NativeVersionInfo
{
	unsigned Size;
	unsigned Major;
	unsigned Minor;
	unsigned Build;
	unsigned PlatformId;
	char ServicePack[128];
};
extern "C" __declspec(dllimport) int __stdcall GetVersionExA(NativeVersionInfo * info);
#endif

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what.c_str());
		++failures;
	}
}

std::vector<std::string> calls;
std::vector<int> socketsToMake;
int bindAnswer = 0;
std::vector<Platform::WinsockIpxAddress> bound;
std::vector<int> boundLengths;

unsigned char const CardNetwork[4] = {0x0A, 0x0B, 0x0C, 0x0D};
unsigned char const CardNode[6] = {1, 2, 3, 4, 5, 6};
int cardCount = 2;
int maxAdapterAnswer = 0;
int addressAnswer = 0;
int askedCard = -1;
int askedLength = -1;

struct Sent
{
	int Socket;
	std::vector<unsigned char> Data;
	Platform::WinsockIpxAddress To;
};
std::vector<Sent> sent;
std::vector<int> sendAnswers; // per call; none left: the length
std::vector<int> sendErrors;

struct Waiting
{
	std::vector<unsigned char> Data;
	Platform::WinsockIpxAddress From;
};
Waiting waiting;
int recvAnswer = 0; // 0: the data's length
int recvError = 0;

Platform::WinsockIpxAddress Ipx(Platform::WinsockAddress const * address)
{
	Platform::WinsockIpxAddress ipx;
	std::memcpy(static_cast<void *>(&ipx), address, sizeof(ipx));
	return ipx;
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
		bound.push_back(Ipx(address));
		boundLengths.push_back(length);
		return bindAnswer;
	};
	Platform::CloseSocketHandler = [](int socket) {
		calls.push_back("close " + std::to_string(socket));
		return 0;
	};
	Platform::GetSockOptHandler = [](int socket, int level, int option, void * value, int * length) {
		if (level == 1000 && option == 0x400D) {
			calls.push_back("max adapters " + std::to_string(socket));
			Check("IPX_MAX_ADAPTER_NUM: an int", *length == 4);
			if (maxAdapterAnswer != 0) {
				return maxAdapterAnswer;
			}
			std::memcpy(value, &cardCount, 4);
			return 0;
		}
		if (level == 1000 && option == 0x4007) {
			calls.push_back("address " + std::to_string(socket));
			unsigned char * const data = static_cast<unsigned char *>(value);
			std::memcpy(&askedCard, data, 4);
			askedLength = *length;
			bool zero = true;
			for (int i = 4; i < 24; ++i) {
				zero = zero && data[i] == 0;
			}
			Check("IPX_ADDRESS: the record zeroed but the card", zero);
			if (addressAnswer != 0) {
				return addressAnswer;
			}
			std::memcpy(data + 4, CardNetwork, 4);
			std::memcpy(data + 8, CardNode, 6);
			return 0;
		}
		// SO_ERROR (Clear_Socket_Error) and the rest: 0.
		std::memset(value, 0, static_cast<std::size_t>(*length));
		return 0;
	};
	Platform::SendToHandler = [](int socket, void const * buffer, int length, int flags,
		Platform::WinsockAddress const * to, int toLength) {
		Check("sendto: no flags, 14 bytes of address", flags == 0 && toLength == 14);
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		sent.push_back(Sent{socket, std::vector<unsigned char>(bytes, bytes + length), Ipx(to)});
		if (!sendAnswers.empty()) {
			int const answer = sendAnswers.front();
			sendAnswers.erase(sendAnswers.begin());
			Platform::WinsockLastError = sendErrors.front();
			sendErrors.erase(sendErrors.begin());
			return answer;
		}
		return length;
	};
	Platform::RecvFromHandler = [](int socket, void * buffer, int length, int flags, Platform::WinsockAddress * from,
		int * fromLength) {
		calls.push_back("recvfrom " + std::to_string(socket));
		Check("recvfrom: 0x280 bytes, no flags, 14 bytes of address", length == 0x280 && flags == 0
			&& *fromLength == 14);
		if (recvAnswer != 0) {
			Platform::WinsockLastError = recvError;
			return recvAnswer;
		}
		std::memcpy(buffer, waiting.Data.data(), waiting.Data.size());
		std::memcpy(static_cast<void *>(from), &waiting.From, sizeof(waiting.From));
		return static_cast<int>(waiting.Data.size());
	};
}

void Uninstall()
{
	Platform::SocketHandler = nullptr;
	Platform::BindHandler = nullptr;
	Platform::CloseSocketHandler = nullptr;
	Platform::GetSockOptHandler = nullptr;
	Platform::SendToHandler = nullptr;
	Platform::RecvFromHandler = nullptr;
}

void Reset()
{
	calls.clear();
	socketsToMake.clear();
	bindAnswer = 0;
	bound.clear();
	boundLengths.clear();
	cardCount = 2;
	maxAdapterAnswer = 0;
	addressAnswer = 0;
	askedCard = -1;
	askedLength = -1;
	sent.clear();
	sendAnswers.clear();
	sendErrors.clear();
	recvAnswer = 0;
	recvError = 0;
}

bool AllFF(unsigned char const * bytes, int count)
{
	for (int i = 0; i < count; ++i) {
		if (bytes[i] != 0xFF) {
			return false;
		}
	}
	return true;
}

void TestOSVersion()
{
	Platform::GetOSVersionHandler = [](Platform::OSVersionInfo * info) {
		info->Major = 4;
		info->Minor = 0;
		info->Build = 950;
		info->PlatformId = 1;
		std::memset(info->ServicePack, 'A', sizeof(info->ServicePack) - 1);
		info->ServicePack[sizeof(info->ServicePack) - 1] = '\0';
	};
	OSVersionClass const win95;
	Check("version: Windows 95's numbers", win95.Major == 4 && win95.Minor == 0 && win95.Build == 950);
	Check("version: 9x, not NT", win95.IsWin9x && !win95.IsWinNT);
	Check("version: the service pack text cut to 127 characters", std::strlen(win95.ServicePack) == 127
		&& win95.ServicePack[126] == 'A');
	Platform::GetOSVersionHandler = [](Platform::OSVersionInfo * info) {
		info->Major = 5;
		info->Minor = 1;
		info->Build = 2600;
		info->PlatformId = 2;
		std::strcpy(info->ServicePack, "Service Pack 2");
	};
	OSVersionClass const xp;
	Check("version: NT", !xp.IsWin9x && xp.IsWinNT && xp.Major == 5 && xp.Minor == 1
		&& std::strcmp(xp.ServicePack, "Service Pack 2") == 0);
	Platform::GetOSVersionHandler = [](Platform::OSVersionInfo * info) {
		info->PlatformId = 0; // Win32s
	};
	OSVersionClass const win32s;
	Check("version: Win32s neither", !win32s.IsWin9x && !win32s.IsWinNT);
	Platform::GetOSVersionHandler = nullptr;
	OSVersionClass const host;
#ifdef _WIN32
	// Windows' own answer.
	NativeVersionInfo native{};
	native.Size = sizeof native;
	Check("version: 0x94 bytes asked", sizeof native == 0x94 && GetVersionExA(&native) != 0);
	Check("version: GetVersionExA's", host.Major == native.Major && host.Minor == native.Minor
		&& host.Build == native.Build && host.IsWinNT == (native.PlatformId == 2)
		&& host.IsWin9x == (native.PlatformId == 1) && std::strcmp(host.ServicePack, native.ServicePack) == 0);
#else
	Check("version: the host's default, NT 5.1", host.IsWinNT && host.Major == 5 && host.Minor == 1
		&& host.Build == 2600 && host.ServicePack[0] == '\0');
#endif
}

void TestConstruction()
{
	auto ipx = std::make_unique<IPXInterfaceClass>();
	Check("constructed: network number, broadcast node and local node all 0xFF", AllFF(ipx->NetworkNumber, 4)
		&& AllFF(ipx->BroadcastNode, 6) && AllFF(ipx->LocalNode, 6));
	Check("constructed: the base class's part", ipx->MaxPacketSize == 0x240 && ipx->Socket == -1
		&& ipx->AlternateSocket == -1 && !ipx->WinsockInitialised);
	Check("the protocol: 1", ipx->Slot_13() == 1);
	Check("the socket message: 0x473 for any", ipx->Socket_Message(-1) == 0x473 && ipx->Socket_Message(9) == 0x473);
	WinsockInterfaceClass * const base = ipx.release();
	delete base; // slot 0 through the base
}

void TestNetCard()
{
	Reset();
	auto owner = std::make_unique<IPXInterfaceClass>();
	IPXInterfaceClass & ipx = *owner;
	Platform::WinsockIpxAddress address;

	Check("net card, no socket: 0", ipx.Get_Net_Card_Address(0, &address) == 0
		&& calls == (std::vector<std::string>{"socket 6 2 1000"}));
	Reset();
	socketsToMake = {30};
	bindAnswer = -1;
	Check("net card, the bind failing: 0, closed", ipx.Get_Net_Card_Address(0, &address) == 0
		&& calls == (std::vector<std::string>{"socket 6 2 1000", "bind 30", "close 30"}));
	Check("net card: the scratch socket bound to any address", bound.size() == 1 && bound[0].Family == 6
		&& bound[0].Socket == 0 && bound[0].Network[0] == 0 && bound[0].Node[5] == 0 && boundLengths[0] == 14);

	Reset();
	socketsToMake = {31};
	address = Platform::WinsockIpxAddress();
	address.Socket = 0x1234;
	Check("net card 1 of 2: 1", ipx.Get_Net_Card_Address(1, &address) == 1);
	Check("net card 1 of 2: the count read, the address read, closed", calls == (std::vector<std::string>{
		"socket 6 2 1000", "bind 31", "max adapters 31", "address 31", "close 31"}) && askedCard == 1
		&& askedLength == 24);
	Check("net card: the address's network number and node, the rest untouched",
		std::memcmp(address.Network, CardNetwork, 4) == 0 && std::memcmp(address.Node, CardNode, 6) == 0
		&& address.Family == 0 && address.Socket == 0x1234);
	Check("net card: the interface's network number", std::memcmp(ipx.NetworkNumber, CardNetwork, 4) == 0);

	Reset();
	socketsToMake = {32};
	Check("net card 2 of 2: 0, the scratch socket left open (quirk)", ipx.Get_Net_Card_Address(2, &address) == 0
		&& calls == (std::vector<std::string>{"socket 6 2 1000", "bind 32", "max adapters 32"}));

	Reset();
	socketsToMake = {33};
	maxAdapterAnswer = -1;
	Check("net card, the count unreadable: read anyway", ipx.Get_Net_Card_Address(7, &address) == 1
		&& askedCard == 7);

	Reset();
	socketsToMake = {34};
	OSVersionClass const saved = OSVersionClass::Instance;
	OSVersionClass::Instance.IsWin9x = true;
	OSVersionClass::Instance.Major = 4;
	OSVersionClass::Instance.Minor = 0;
	Check("net card on Windows 95: the count not asked", ipx.Get_Net_Card_Address(5, &address) == 1
		&& calls == (std::vector<std::string>{"socket 6 2 1000", "bind 34", "address 34", "close 34"}));
	OSVersionClass::Instance.Minor = 10; // Windows 98 asks
	Reset();
	socketsToMake = {35};
	ipx.Get_Net_Card_Address(0, &address);
	Check("net card on Windows 98: the count asked", calls.size() == 5 && calls[2] == "max adapters 35");
	OSVersionClass::Instance = saved;

	Reset();
	socketsToMake = {36};
	addressAnswer = -1;
	Check("net card, the address unreadable: 0, closed", ipx.Get_Net_Card_Address(0, &address) == 0
		&& calls.back() == "close 36");

	// As text.
	Reset();
	char text[64];
	std::strcpy(text, "untouched");
	Check("net card text, sockets not set up: 0", ipx.Get_Net_Card_Address_String(0, text, 64) == 0
		&& calls.empty() && std::strcmp(text, "untouched") == 0);
	ipx.WinsockInitialised = true;
	socketsToMake = {37};
	Check("net card text: 1", ipx.Get_Net_Card_Address_String(0, text, 32) == 1);
	Check("net card text: the network number, then the node",
		std::strcmp(text, "0a 0b 0c 0d : 01 02 03 04 05 06") == 0);
	socketsToMake = {38};
	std::strcpy(text, "untouched");
	Check("net card text, 31 characters in 31 bytes: 0", ipx.Get_Net_Card_Address_String(0, text, 31) == 0
		&& std::strcmp(text, "untouched") == 0);
	socketsToMake = {};
	Check("net card text, not found: 0", ipx.Get_Net_Card_Address_String(0, text, 64) == 0);
	ipx.WinsockInitialised = false; // no WSACleanup on the way out
}

void TestOpen()
{
	Reset();
	auto ipx = std::make_unique<IPXInterfaceClass>();
	ipx->NetCard = 1;
	socketsToMake = {40, 41};
	Check("open: true", ipx->Open_Socket(0x5000));
	Check("open: sockets set up first", ipx->WinsockInitialised);
	Check("open: the socket, the net card's address, the bind", calls == (std::vector<std::string>{
		"socket 6 2 1000", "socket 6 2 1000", "bind 41", "max adapters 41", "address 41", "close 41", "bind 40"})
		&& askedCard == 1 && ipx->Socket == 40);
	Check("open: bound to the card's address and the socket number, a length of 16", bound.size() == 2
		&& bound[1].Family == 6 && std::memcmp(bound[1].Network, CardNetwork, 4) == 0
		&& std::memcmp(bound[1].Node, CardNode, 6) == 0 && bound[1].Socket == Platform_SwapBytes16(0x5000)
		&& boundLengths[1] == 16);
	Check("open: the socket number and local node kept", ipx->SocketNumber == 0x5000
		&& std::memcmp(ipx->LocalNode, CardNode, 6) == 0 && std::memcmp(ipx->NetworkNumber, CardNetwork, 4) == 0
		&& AllFF(ipx->BroadcastNode, 6));
	int value = -1;
	Check("open: broadcasts allowed", Platform::Winsock_Option(40, 0xFFFF, 0x20, &value) && value == 1);
	Check("open: packet type 4 and its filter", Platform::Winsock_Option(40, 1000, 0x4000, &value) && value == 4
		&& Platform::Winsock_Option(40, 1000, 0x4001, &value) && value == 4);
	Check("open: the buffer sizes", Platform::Winsock_Option(40, 0xFFFF, 0x1002, &value) && value == 0x20000
		&& Platform::Winsock_Option(40, 0xFFFF, 0x1001, &value) && value == 0x20000);
	calls.clear();
	Check("open again: false, nothing done", !ipx->Open_Socket(0x5001) && calls.empty() && ipx->SocketNumber == 0x5000);
	ipx->WinsockInitialised = false;

	// Set up already, no socket made: closesocket on -1.
	Reset();
	ipx = std::make_unique<IPXInterfaceClass>();
	ipx->WinsockInitialised = true;
	Check("open, no socket: false", !ipx->Open_Socket(0x5000)
		&& calls == (std::vector<std::string>{"socket 6 2 1000", "close -1"}) && ipx->Socket == -1);

	// The net card not found: closed, kept in Socket (quirk).
	Reset();
	socketsToMake = {42};
	Check("open, no net card: false, closed", !ipx->Open_Socket(0x5000)
		&& calls == (std::vector<std::string>{"socket 6 2 1000", "socket 6 2 1000", "close 42"}));
	Check("open, no net card: the closed socket kept (quirk)", ipx->Socket == 42 && AllFF(ipx->LocalNode, 6));
	calls.clear();
	Check("open after that: false", !ipx->Open_Socket(0x5000) && calls.empty());

	// The bind failing.
	Reset();
	ipx->Socket = -1;
	socketsToMake = {43, 44};
	Platform::BindHandler = [](int socket, Platform::WinsockAddress const * address, int length) {
		calls.push_back("bind " + std::to_string(socket));
		bound.push_back(Ipx(address));
		boundLengths.push_back(length);
		return socket == 43 ? -1 : 0;
	};
	Check("open, the bind failing: false, closed", !ipx->Open_Socket(0x5000) && calls.back() == "close 43"
		&& ipx->Socket == 43 && std::memcmp(ipx->LocalNode, CardNode, 6) == 0);
	Install();
	ipx->WinsockInitialised = false;
}

std::vector<unsigned char> Packet(IPXInterfaceClass & ipx, char const * text, bool bad)
{
	auto * const scratch = new IPXInterfaceClass::WinsockBufferType;
	scratch->BufferLen = static_cast<int>(std::strlen(text));
	std::memcpy(scratch->Buffer, text, static_cast<std::size_t>(scratch->BufferLen));
	ipx.Build_Packet_CRC(scratch);
	unsigned crc = static_cast<unsigned>(scratch->CRC) + (bad ? 1u : 0u);
	delete scratch;
	std::vector<unsigned char> data(4);
	std::memcpy(data.data(), &crc, 4);
	data.insert(data.end(), text, text + std::strlen(text));
	return data;
}

std::unique_ptr<IPXInterfaceClass> Ready()
{
	auto ipx = std::make_unique<IPXInterfaceClass>();
	ipx->Socket = 50;
	ipx->SocketNumber = 0x5000;
	std::memcpy(ipx->NetworkNumber, CardNetwork, 4);
	std::memcpy(ipx->LocalNode, CardNode, 6);
	return ipx;
}

void TestWrite()
{
	Reset();
	auto ipx = Ready();
	Check("another message: 1", ipx->Slot_16(nullptr, 0x474, 50, 2) == 1);
	unsigned char const peerNetwork[4] = {0x22, 0x22, 0x22, 0x22};
	unsigned char const peerNode[6] = {9, 8, 7, 6, 5, 4};
	IPXAddressClass const peer(peerNetwork, peerNode, 0);
	ipx->WriteTo("one", 3, &peer, 12, false, false, 0);
	ipx->Broadcast("two!", 4, false);
	ipx->WriteTo("three", 5, &peer, 12, false, false, 0);
	Check("written: three queued", ipx->OutBuffers.Count == 3 && ipx->StaticOutBuffersInUse == 3);
	IPXInterfaceClass::WinsockBufferType * const first = ipx->OutBuffers.Items[0];
	IPXInterfaceClass::WinsockBufferType * const third = ipx->OutBuffers.Items[2];
	unsigned const crc = static_cast<unsigned>(first->CRC);

	// sendto failing: the error cleared, the packet kept, the rest not tried.
	sendAnswers = {-1};
	sendErrors = {10054};
	int const options = Platform::WinsockOptionLog;
	Check("FD_WRITE, sendto failing: 0", ipx->Slot_16(nullptr, 0x473, 0, 2) == 0);
	Check("FD_WRITE, sendto failing: kept, the error cleared, stopped", ipx->OutBuffers.Count == 3
		&& sent.size() == 1 && Platform::WinsockOptionLog == options + 1);
	sent.clear();

	// All sent, oldest first; the second refused with WSAEWOULDBLOCK and
	// dropped (quirk).
	sendAnswers = {4 + 3, -1};
	sendErrors = {0, 10035};
	Check("FD_WRITE: 0", ipx->Slot_16(nullptr, 0x473, 0, 2) == 0);
	Check("FD_WRITE: every packet tried, the queue empty, the buffers handed back", sent.size() == 3
		&& ipx->OutBuffers.Count == 0 && ipx->StaticOutBuffersInUse == 0 && !first->InUse && !third->InUse);
	Check("FD_WRITE: the first to the peer on the socket number", sent[0].Socket == 50 && sent[0].To.Family == 6
		&& std::memcmp(sent[0].To.Network, peerNetwork, 4) == 0 && std::memcmp(sent[0].To.Node, peerNode, 6) == 0
		&& sent[0].To.Socket == Platform_SwapBytes16(0x5000));
	Check("FD_WRITE: the CRC word and the data", sent[0].Data.size() == 7 && sent[0].Data[0] == (crc & 0xFF)
		&& std::memcmp(sent[0].Data.data() + 4, "one", 3) == 0);
	Check("FD_WRITE: the broadcast to the network's every node", std::memcmp(sent[1].To.Network, CardNetwork, 4) == 0
		&& AllFF(sent[1].To.Node, 6) && std::memcmp(sent[1].Data.data() + 4, "two!", 4) == 0);
	Check("FD_WRITE: the third", std::memcmp(sent[2].Data.data() + 4, "three", 5) == 0
		&& std::memcmp(sent[2].To.Node, peerNode, 6) == 0);

	// Nothing queued; an error code in the event.
	sent.clear();
	Check("FD_WRITE, nothing queued: nothing", ipx->Slot_16(nullptr, 0x473, 0, 2) == 0 && sent.empty());
	ipx->WriteTo("four", 4, &peer, 12, false, false, 0);
	ipx->Slot_16(nullptr, 0x473, 0, 2 | (10054 << 16));
	Check("FD_WRITE with an error: nothing sent, the error cleared", sent.empty() && ipx->OutBuffers.Count == 1
		&& Platform::WinsockOptionLog == options + 2);
	// Another event: nothing.
	Check("another event: 0", ipx->Slot_16(nullptr, 0x473, 0, 8) == 0 && sent.empty());
}

void TestRead()
{
	Reset();
	auto ipx = Ready();
	Platform::WinsockIpxAddress from;
	from.Family = 6;
	unsigned char const peerNetwork[4] = {0x22, 0x22, 0x22, 0x22};
	unsigned char const peerNode[6] = {9, 8, 7, 6, 5, 4};
	std::memcpy(from.Network, peerNetwork, 4);
	std::memcpy(from.Node, peerNode, 6);
	from.Socket = Platform_SwapBytes16(0x5000);
	waiting = Waiting{Packet(*ipx, "abcdef", false), from};
	Check("FD_READ: 0", ipx->Slot_16(nullptr, 0x473, 0, 1) == 0);
	Check("FD_READ: read on the socket", calls == (std::vector<std::string>{"recvfrom 50"}));
	Check("FD_READ: one packet in", ipx->InBuffers.Count == 1 && ipx->StaticInBuffersInUse == 1);
	IPXInterfaceClass::WinsockBufferType const * packet = ipx->InBuffers.Items[0];
	IPXAddressClass sender;
	std::memcpy(&sender, packet->Header, sizeof(sender));
	Check("FD_READ: the data and the sender's network number and node", packet->BufferLen == 6
		&& std::memcmp(packet->Buffer, "abcdef", 6) == 0 && std::memcmp(sender.NetworkNumber, peerNetwork, 4) == 0
		&& std::memcmp(sender.NodeAddress, peerNode, 6) == 0);

	// From this computer: ignored; the same node on another network taken.
	std::memcpy(waiting.From.Network, CardNetwork, 4);
	std::memcpy(waiting.From.Node, CardNode, 6);
	ipx->Slot_16(nullptr, 0x473, 0, 1);
	Check("FD_READ: our own ignored", ipx->InBuffers.Count == 1);
	std::memcpy(waiting.From.Network, peerNetwork, 4);
	ipx->Slot_16(nullptr, 0x473, 0, 1);
	Check("FD_READ: our node on another network taken", ipx->InBuffers.Count == 2);
	std::memcpy(waiting.From.Network, CardNetwork, 4);
	waiting.From.Node[5] = 7;
	ipx->Slot_16(nullptr, 0x473, 0, 1);
	Check("FD_READ: another node on our network taken", ipx->InBuffers.Count == 3);
	int const before = ipx->InBuffers.Count;

	// A malformed packet: dropped, the out buffers' count goes down (quirk).
	waiting = Waiting{Packet(*ipx, "abcdef", true), from};
	IPXInterfaceClass::MalformedPacketSeen = false;
	int const outInUse = ipx->StaticOutBuffersInUse;
	int const inInUse = ipx->StaticInBuffersInUse;
	ipx->Slot_16(nullptr, 0x473, 0, 1);
	Check("FD_READ, malformed: dropped, noted", ipx->InBuffers.Count == before
		&& IPXInterfaceClass::MalformedPacketSeen);
	Check("FD_READ, malformed: the in buffer freed, the out count lowered (quirk)",
		ipx->StaticOutBuffersInUse == outInUse - 1 && ipx->StaticInBuffersInUse == inInUse + 1);
	IPXInterfaceClass::MalformedPacketSeen = false;

	// Simulated loss of 100 percent: every packet dropped.
	waiting = Waiting{Packet(*ipx, "abcdef", false), from};
	WinsockInterfaceClass::Unknown_B780A0 = 100;
	ipx->Slot_16(nullptr, 0x473, 0, 1);
	WinsockInterfaceClass::Unknown_B780A0 = 0;
	Check("FD_READ, all lost: dropped", ipx->InBuffers.Count == before);

	// Nothing waiting, another error, nothing read, an error in the event.
	int const options = Platform::WinsockOptionLog;
	recvAnswer = -1;
	recvError = 10035;
	ipx->Slot_16(nullptr, 0x473, 0, 1);
	Check("FD_READ, nothing waiting: nothing, no error cleared", ipx->InBuffers.Count == before
		&& Platform::WinsockOptionLog == options);
	recvError = 10054;
	ipx->Slot_16(nullptr, 0x473, 0, 1);
	Check("FD_READ, recvfrom failing: the error cleared", ipx->InBuffers.Count == before
		&& Platform::WinsockOptionLog == options + 1);
	recvAnswer = 0;
	waiting.Data.clear();
	ipx->Slot_16(nullptr, 0x473, 0, 1);
	Check("FD_READ, nothing read: nothing", ipx->InBuffers.Count == before);
	calls.clear();
	ipx->Slot_16(nullptr, 0x473, 0, 1 | (10054 << 16));
	Check("FD_READ with an error: not read, the error cleared", calls.empty()
		&& Platform::WinsockOptionLog == options + 2);
}

} // namespace

int main()
{
	Install();
	TestOSVersion();
	TestConstruction();
	TestNetCard();
	TestOpen();
	TestWrite();
	TestRead();
	Uninstall();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
