#include "platform/winsock.h"

#include <cstring>
#include <map>
#include <tuple>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <winsock.h>
#include <nspapi.h>
#endif

namespace Platform {

int (*CloseSocketHandler)(int socket) = nullptr;
int (*AsyncSelectHandler)(int socket, void * window, unsigned message, long events) = nullptr;
int (*CleanupHandler)() = nullptr;
int (*StartupHandler)(unsigned short version, void * data) = nullptr;
int (*EnumProtocolsHandler)(int const * protocols, WinsockProtocolInfo * buffer, unsigned long * length) = nullptr;
int (*SocketHandler)(int family, int type, int protocol) = nullptr;
int (*GetSockOptHandler)(int socket, int level, int option, void * value, int * length) = nullptr;
int (*BindHandler)(int socket, WinsockAddress const * address, int length) = nullptr;
WinsockHost * (*GetHostByNameHandler)(char const * name) = nullptr;
int (*RecvFromHandler)(int socket, void * buffer, int length, int flags, WinsockAddress * from, int * fromLength) =
	nullptr;
int (*SendToHandler)(int socket, void const * buffer, int length, int flags, WinsockAddress const * to,
	int toLength) = nullptr;

int WinsockOptionLog = 0;
namespace {
char const DefaultHostName[] = "host";
} // namespace
char const * WinsockHostName = DefaultHostName;
int WinsockLastError = 0;

namespace {

std::map<std::tuple<int, int, int>, int> & Options()
{
	static std::map<std::tuple<int, int, int>, int> options;
	return options;
}

#ifdef _WIN32

// The sockets are the system's, carried as plain numbers (a SOCKET is 32
// bits in this build; INVALID_SOCKET is -1).
SOCKET Native(int socket)
{
	return static_cast<SOCKET>(static_cast<unsigned>(socket));
}

// The records the calls fill are the system's, field for field.
static_assert(sizeof(WinsockAddress) == sizeof(sockaddr_in), "WinsockAddress is a sockaddr_in");
static_assert(sizeof(WinsockHost) == sizeof(hostent), "WinsockHost is a hostent");
static_assert(sizeof(WinsockProtocolInfo) == sizeof(PROTOCOL_INFOA), "WinsockProtocolInfo is a PROTOCOL_INFOA");

#endif

} // namespace

int Winsock_CloseSocket(int socket)
{
	if (CloseSocketHandler != nullptr) {
		return CloseSocketHandler(socket);
	}
#ifdef _WIN32
	return ::closesocket(Native(socket)); // 0x7C8992, ordinal 3
#else
	return 0;
#endif
}

int Winsock_AsyncSelect(int socket, void * window, unsigned message, long events)
{
	if (AsyncSelectHandler != nullptr) {
		return AsyncSelectHandler(socket, window, message, events);
	}
#ifdef _WIN32
	return ::WSAAsyncSelect(Native(socket), static_cast<HWND>(window), message, events); // 0x7C89BC, ordinal 101
#else
	return 0;
#endif
}

int Winsock_Cleanup()
{
	if (CleanupHandler != nullptr) {
		return CleanupHandler();
	}
#ifdef _WIN32
	return ::WSACleanup(); // 0x7C89B6, ordinal 116
#else
	return 0;
#endif
}

int Winsock_Startup(unsigned short version, void * data)
{
	if (StartupHandler != nullptr) {
		return StartupHandler(version, data);
	}
#ifdef _WIN32
	// The caller's block is the system's WSADATA (0x190 bytes).
	return ::WSAStartup(version, static_cast<WSADATA *>(data)); // 0x7C89C8, ordinal 115
#endif
	unsigned char * const bytes = static_cast<unsigned char *>(data);
	bytes[0] = static_cast<unsigned char>(version);      // wVersion
	bytes[1] = static_cast<unsigned char>(version >> 8);
	bytes[2] = 2;                                        // wHighVersion 2.2
	bytes[3] = 2;
	return 0;
}

int Winsock_EnumProtocols(int const * protocols, WinsockProtocolInfo * buffer, unsigned long * length)
{
	if (EnumProtocolsHandler != nullptr) {
		return EnumProtocolsHandler(protocols, buffer, length);
	}
#ifdef _WIN32
	static_assert(sizeof(unsigned long) == sizeof(DWORD), "the length is a DWORD");
	return ::EnumProtocolsA(const_cast<int *>(protocols), buffer, reinterpret_cast<DWORD *>(length)); // 0x7C89C2, ordinal 1111
#endif
	(void)protocols;
	(void)buffer;
	(void)length;
	return 0;
}

int Winsock_Socket(int family, int type, int protocol)
{
	if (SocketHandler != nullptr) {
		return SocketHandler(family, type, protocol);
	}
#ifdef _WIN32
	return static_cast<int>(::socket(family, type, protocol)); // 0x7C899E, ordinal 23
#endif
	static int next = 100;
	return next++;
}

int Winsock_Bind(int socket, WinsockAddress const * address, int length)
{
	if (BindHandler != nullptr) {
		return BindHandler(socket, address, length);
	}
#ifdef _WIN32
	return ::bind(Native(socket), reinterpret_cast<sockaddr const *>(address), length); // 0x7C8998, ordinal 2
#else
	return 0;
#endif
}

WinsockHost * Winsock_GetHostByName(char const * name)
{
	if (GetHostByNameHandler != nullptr) {
		return GetHostByNameHandler(name);
	}
#ifdef _WIN32
	return reinterpret_cast<WinsockHost *>(::gethostbyname(name)); // 0x7C8980, ordinal 52
#endif
	static unsigned char loopback[4] = {127, 0, 0, 1};
	static unsigned char * addresses[2] = {loopback, nullptr};
	static WinsockHost host;
	host.Name = WinsockHostName;
	host.Addresses = addresses;
	return &host;
}

int Winsock_RecvFrom(int socket, void * buffer, int length, int flags, WinsockAddress * from, int * fromLength)
{
	if (RecvFromHandler != nullptr) {
		return RecvFromHandler(socket, buffer, length, flags, from, fromLength);
	}
#ifdef _WIN32
	return ::recvfrom(Native(socket), static_cast<char *>(buffer), length, flags, reinterpret_cast<sockaddr *>(from),
		fromLength); // 0x7C89AA, ordinal 17
#endif
	WinsockLastError = 10035; // WSAEWOULDBLOCK
	return -1;
}

int Winsock_SendTo(int socket, void const * buffer, int length, int flags, WinsockAddress const * to, int toLength)
{
	if (SendToHandler != nullptr) {
		return SendToHandler(socket, buffer, length, flags, to, toLength);
	}
#ifdef _WIN32
	return ::sendto(Native(socket), static_cast<char const *>(buffer), length, flags, reinterpret_cast<sockaddr const *>(to),
		toLength); // 0x7C89B0, ordinal 20
#else
	return length;
#endif
}

int Winsock_SetSockOpt(int socket, int level, int option, void const * value, int length)
{
	++WinsockOptionLog;
	int stored = 0;
	std::memcpy(&stored, value, static_cast<std::size_t>(length < 4 ? (length > 0 ? length : 0) : 4));
	Options()[{socket, level, option}] = stored;
#ifdef _WIN32
	// Modelling: the value is kept for the tests (Winsock_Option) on
	// Windows too; a socket that is no socket of the system (a number a
	// test made up) answers as on the host, as a handler would.
	int const result = ::setsockopt(Native(socket), level, option, static_cast<char const *>(value), length); // 0x7C89A4, ordinal 21
	if (result != 0 && ::WSAGetLastError() == WSAENOTSOCK) {
		return 0;
	}
	return result;
#else
	return 0;
#endif
}

int Winsock_GetSockOpt(int socket, int level, int option, void * value, int * length)
{
	if (GetSockOptHandler != nullptr) {
		return GetSockOptHandler(socket, level, option, value, length);
	}
#ifdef _WIN32
	{
		int const result = ::getsockopt(Native(socket), level, option, static_cast<char *>(value), length); // 0x7C898C, ordinal 7
		if (result == 0 || ::WSAGetLastError() != WSAENOTSOCK) {
			return result;
		}
		// Modelling: a socket that is no socket of the system (a number a
		// test made up) answers what was set, as on the host.
	}
#endif
	int stored = 0;
	auto const found = Options().find({socket, level, option});
	if (found != Options().end()) {
		stored = found->second;
	}
	int const size = *length < 4 ? (*length > 0 ? *length : 0) : 4;
	std::memcpy(value, &stored, static_cast<std::size_t>(size));
	*length = size;
	return 0;
}

int Winsock_GetHostName(char * name, int length)
{
#ifdef _WIN32
	// Modelling: a name a test set (WinsockHostName no longer the
	// default) answers as on the host; the game never sets it.
	if (WinsockHostName == DefaultHostName) {
		return ::gethostname(name, length); // 0x7C89CE, ordinal 57
	}
#endif
	std::size_t const needed = std::strlen(WinsockHostName) + 1;
	if (length < 0 || static_cast<std::size_t>(length) < needed) {
		WinsockLastError = 10014; // WSAEFAULT
		return -1;
	}
	std::memcpy(name, WinsockHostName, needed);
	return 0;
}

int Winsock_GetLastError()
{
#ifdef _WIN32
	// Modelling: an error a test set (WinsockLastError not 0) answers as
	// on the host; the game never sets it on Windows.
	if (WinsockLastError == 0) {
		return ::WSAGetLastError(); // 0x7C897A, ordinal 111
	}
#endif
	return WinsockLastError;
}

bool Winsock_Option(int socket, int level, int option, int * value)
{
	auto const found = Options().find({socket, level, option});
	if (found == Options().end()) {
		return false;
	}
	*value = found->second;
	return true;
}

void Winsock_Reset()
{
	Options().clear();
	WinsockOptionLog = 0;
	WinsockLastError = 0;
}

} // namespace Platform
