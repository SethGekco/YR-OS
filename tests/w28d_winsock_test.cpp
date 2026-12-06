// The WinSock shim's Windows path (wave 28d, platform/winsock.h). On
// Windows the defaults are the real WSOCK32 calls: two UDP sockets of the
// test talk over 127.0.0.1, and each answer is checked against what the
// API answers directly; on the host the loopback stand-in. The handlers
// answer first everywhere. Expected values by hand.
#include "platform/winsock.h"
#include "w28d_common.h"

#include <cstring>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <winsock.h>
#include <nspapi.h>
#endif

using W28d::Check;
using W28d::Mutate;

namespace {

constexpr int Inet = 2;     // AF_INET
constexpr int Datagram = 2; // SOCK_DGRAM
constexpr int SocketLevel = 0xFFFF;
constexpr int Broadcast = 0x20;

void TestHandlersFirst()
{
	Platform::SocketHandler = [](int, int, int) { return 77; };
	Platform::SendToHandler = [](int, void const *, int, int, Platform::WinsockAddress const *, int) { return 3; };
	Check("handler: socket and sendto", Platform::Winsock_Socket(Inet, Datagram, 0) == 77
		&& Platform::Winsock_SendTo(77, "abcd", 4, 0, nullptr, 0) == 3);
	Platform::SocketHandler = nullptr;
	Platform::SendToHandler = nullptr;
}

Platform::WinsockAddress Loopback(unsigned short port)
{
	Platform::WinsockAddress address;
	address.Family = Inet;
	address.Port = static_cast<unsigned short>((port >> 8) | (port << 8)); // network order
	unsigned char const bytes[4] = {127, 0, 0, 1};
	std::memcpy(&address.Address, bytes, 4);
	return address;
}

#ifdef _WIN32

void TestSockets()
{
	unsigned char data[0x190] = {};
	Check("startup: 1.1 asked and given", Platform::Winsock_Startup(0x0101, data) == 0 && data[0] == 1 && data[1] == 1);

	int const a = Platform::Winsock_Socket(Inet, Datagram, 0);
	int const b = Platform::Winsock_Socket(Inet, Datagram, 0);
	Check("socket: two of the system's", a != -1 && b != -1 && a != b);

	int on = 1;
	Check("option: broadcast set", Platform::Winsock_SetSockOpt(a, SocketLevel, Broadcast, &on, 4) == 0);
	int value = 0;
	int length = 4;
	int direct = 0;
	int directLength = 4;
	Check("option: as getsockopt", Platform::Winsock_GetSockOpt(a, SocketLevel, Broadcast, &value, &length) == 0
		&& ::getsockopt(static_cast<SOCKET>(a), SocketLevel, Broadcast, reinterpret_cast<char *>(&direct), &directLength) == 0
		&& value == direct && value == 1 + Mutate && length == directLength);
	int kept = 0;
	Check("option: kept for the tests", Platform::Winsock_Option(a, SocketLevel, Broadcast, &kept) && kept == 1);

	// b on a free port of 127.0.0.1, a anywhere.
	unsigned short port = 0;
	for (unsigned short candidate = 47811; candidate < 47911 && port == 0; ++candidate) {
		Platform::WinsockAddress const here = Loopback(candidate);
		if (Platform::Winsock_Bind(b, &here, sizeof here) == 0) {
			port = candidate;
		}
	}
	Check("bind: b on 127.0.0.1", port != 0);
	Platform::WinsockAddress const anywhere = Loopback(0);
	Check("bind: a", Platform::Winsock_Bind(a, &anywhere, sizeof anywhere) == 0);
	Check("bind: again fails as the API says", Platform::Winsock_Bind(a, &anywhere, sizeof anywhere) == -1
		&& Platform::Winsock_GetLastError() == ::WSAGetLastError() && Platform::Winsock_GetLastError() == WSAEINVAL);

	Platform::WinsockAddress const to = Loopback(port);
	Check("sendto: four bytes", Platform::Winsock_SendTo(a, "w28d", 4, 0, &to, sizeof to) == 4);
	char buffer[16] = {};
	Platform::WinsockAddress from;
	int fromLength = sizeof from;
	Check("recvfrom: the bytes from 127.0.0.1", Platform::Winsock_RecvFrom(b, buffer, sizeof buffer, 0, &from, &fromLength) == 4
		&& std::memcmp(buffer, "w28d", 4) == 0 && from.Family == Inet && from.Address == to.Address
		&& fromLength == static_cast<int>(sizeof from));

	char name[256] = {};
	char directName[256] = {};
	int const nameShim = Platform::Winsock_GetHostName(name, sizeof name);
	// WSOCK32's (an int length; tests/win32_compat.h has one of its own
	// taking a size_t).
	int const nameDirect = ::gethostname(directName, static_cast<int>(sizeof directName));
	Check("gethostname: the system's", nameShim == 0
		&& nameDirect == 0 && std::strcmp(name, directName) == 0);
	Platform::WinsockHost const * const host = Platform::Winsock_GetHostByName("localhost");
	unsigned char first[4] = {};
	if (host != nullptr && host->Addresses != nullptr && host->Addresses[0] != nullptr) {
		std::memcpy(first, host->Addresses[0], 4);
	}
	hostent const * const directHost = ::gethostbyname("localhost");
	Check("gethostbyname: the system's", host != nullptr && directHost != nullptr
		&& std::memcmp(first, directHost->h_addr_list[0], 4) == 0);

	int protocols[2] = {17, 0}; // IPPROTO_UDP
	unsigned char records[4096];
	unsigned long size = sizeof records;
	int const found = Platform::Winsock_EnumProtocols(protocols, reinterpret_cast<Platform::WinsockProtocolInfo *>(records), &size);
	DWORD directSize = sizeof records;
	unsigned char directRecords[4096];
	int const directFound = ::EnumProtocolsA(protocols, directRecords, &directSize);
	Check("EnumProtocols: as the API", found == directFound
		&& (found <= 0 || reinterpret_cast<Platform::WinsockProtocolInfo *>(records)->Protocol == 17));

	int const asyncShim = Platform::Winsock_AsyncSelect(a, nullptr, 0x400, 0);
	int const asyncError = ::WSAGetLastError();
	int const asyncDirect = ::WSAAsyncSelect(static_cast<SOCKET>(b), nullptr, 0x400, 0);
	Check("WSAAsyncSelect: as the API", asyncShim == asyncDirect && (asyncShim == 0 || asyncError == ::WSAGetLastError()));

	Check("closesocket: both", Platform::Winsock_CloseSocket(a) == 0 && Platform::Winsock_CloseSocket(b) == 0);
	Check("closed: not a socket", Platform::Winsock_SendTo(a, "x", 1, 0, &to, sizeof to) == -1
		&& Platform::Winsock_GetLastError() == WSAENOTSOCK);

	// Modelling: a number a test made up keeps its options as on the host.
	int const made = 4;
	Check("made up: the option kept", Platform::Winsock_SetSockOpt(0x7FFFFF0, SocketLevel, Broadcast, &made, 4) == 0
		&& Platform::Winsock_GetSockOpt(0x7FFFFF0, SocketLevel, Broadcast, &value, &length) == 0 && value == 4);
	Platform::WinsockLastError = 10035;
	Check("made up: an error a test set", Platform::Winsock_GetLastError() == 10035);
	Platform::Winsock_Reset();
	Check("cleanup", Platform::Winsock_Cleanup() == 0);
}

#else

void TestHost()
{
	unsigned char data[0x190] = {};
	Check("host: startup", Platform::Winsock_Startup(0x0101, data) == 0 && data[0] == 1 && data[2] == 2);
	int const a = Platform::Winsock_Socket(Inet, Datagram, 0);
	Check("host: numbered sockets", Platform::Winsock_Socket(Inet, Datagram, 0) == a + 1 && a >= 100);
	Platform::WinsockAddress const to = Loopback(1234);
	Check("host: bind and sendto", Platform::Winsock_Bind(a, &to, sizeof to) == 0
		&& Platform::Winsock_SendTo(a, "w28d", 4, 0, &to, sizeof to) == 4 + Mutate);
	char buffer[8];
	Check("host: nothing waiting", Platform::Winsock_RecvFrom(a, buffer, 8, 0, nullptr, nullptr) == -1
		&& Platform::Winsock_GetLastError() == 10035);
	char name[16] = {};
	Check("host: the name", Platform::Winsock_GetHostName(name, sizeof name) == 0 && std::strcmp(name, "host") == 0);
	Platform::WinsockHost const * const host = Platform::Winsock_GetHostByName("x");
	Check("host: 127.0.0.1", host->Addresses[0][0] == 127 && host->Addresses[0][3] == 1 && host->Addresses[1] == nullptr);
	Check("host: close, cleanup", Platform::Winsock_CloseSocket(a) == 0 && Platform::Winsock_Cleanup() == 0);
	Platform::Winsock_Reset();
}

#endif

} // namespace

int main()
{
	TestHandlersFirst();
#ifdef _WIN32
	TestSockets();
#else
	TestHost();
#endif
	return W28d::Result("w28d_winsock_test");
}
