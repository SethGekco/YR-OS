#pragma once

// Platform shim, not a conversion: the WSOCK32 calls the converted network
// code makes. There are no sockets on the host: an in-memory loopback
// stands in, which tests read back and steer.
//   closesocket (0x7C8992, ordinal 3), WSAAsyncSelect (0x7C89BC, ordinal
//   101) and WSACleanup (0x7C89B6, ordinal 116) go to the handler a test
//   installs; without one each answers 0 (success).
//   setsockopt (0x7C89A4, ordinal 21) and getsockopt (0x7C898C, ordinal 7)
//   keep the values set per socket, level and option (an int each; a
//   value never set reads 0); WinsockOptionLog counts the setsockopt calls.
//   A getsockopt handler a test installs answers instead (the IPX options
//   read whole records).
//   gethostname (0x7C89CE, ordinal 57) copies WinsockHostName (SOCKET_ERROR
//   -1 and the error WSAEFAULT, 10014, when the buffer is too short).
//   WSAGetLastError (0x7C897A, ordinal 111) answers WinsockLastError.
//   WSAStartup (0x7C89C8, ordinal 115) and EnumProtocolsA (0x7C89C2,
//   ordinal 1111) go to the handler a test installs; without one
//   WSAStartup fills the version words of the WSADATA block (wVersion the
//   version asked for, wHighVersion 2.2) and answers 0, and EnumProtocols
//   finds no protocols (0, the buffer untouched).
//   socket (0x7C899E, ordinal 23), bind (0x7C8998, ordinal 2),
//   gethostbyname (0x7C8980, ordinal 52), recvfrom (0x7C89AA, ordinal 17)
//   and sendto (0x7C89B0, ordinal 20) go to the handler a test installs;
//   without one socket answers a new number each call (from 100 on), bind
//   0, gethostbyname a host with the one address 127.0.0.1, recvfrom -1
//   with WinsockLastError WSAEWOULDBLOCK (10035, nothing waiting) and
//   sendto the length given.
// Wave 28d: on Windows (_WIN32), without a handler, each call is the real
// WSOCK32 one with the caller's arguments (sockets the system's, carried
// as numbers; WinsockAddress, WinsockHost and WinsockProtocolInfo are the
// system's sockaddr_in, hostent and PROTOCOL_INFOA): real networks, where
// the host's loopback stands in. What is said above of no handler is the
// host's. Modelling, for the tests: setsockopt's values are kept on
// Windows too, and on a socket that is no socket of the system
// (WSAENOTSOCK) setsockopt and getsockopt answer as on the host; a host
// name or an error a test set (WinsockHostName, a WinsockLastError not
// 0) answers first; the game sets neither.
namespace Platform {

int Winsock_CloseSocket(int socket);
int Winsock_AsyncSelect(int socket, void * window, unsigned message, long events);
int Winsock_Cleanup();

extern int (*CloseSocketHandler)(int socket);
extern int (*AsyncSelectHandler)(int socket, void * window, unsigned message, long events);
extern int (*CleanupHandler)();

int Winsock_SetSockOpt(int socket, int level, int option, void const * value, int length);
int Winsock_GetSockOpt(int socket, int level, int option, void * value, int * length);
extern int (*GetSockOptHandler)(int socket, int level, int option, void * value, int * length);
int Winsock_GetHostName(char * name, int length);
int Winsock_GetLastError();

// A sockaddr_in as the executable builds it (16 bytes): the family, then
// the port and the internet address as they travel (network byte order),
// eight bytes of padding.
struct WinsockAddress
{
	unsigned short Family = 0;  // +0x00
	unsigned short Port = 0;    // +0x02
	unsigned Address = 0;       // +0x04
	unsigned char Zero[8] = {}; // +0x08
};

// A sockaddr_ipx (14 bytes): the family (6, AF_IPX), the network number,
// the node, the socket number as it travels (network byte order). The
// IPX code hands it to the calls above in the first 14 bytes of a
// WinsockAddress (the calls take any sockaddr).
struct WinsockIpxAddress
{
	unsigned short Family = 0;     // +0x00
	unsigned char Network[4] = {}; // +0x02
	unsigned char Node[6] = {};    // +0x06
	unsigned short Socket = 0;     // +0x0C
};
static_assert(sizeof(WinsockIpxAddress) == 14, "sockaddr_ipx is 14 bytes");

// A hostent as far as the game reads it: the 0-terminated list of
// pointers to four-byte internet addresses (+0x0C in the original).
struct WinsockHost
{
	char const * Name = nullptr;          // +0x00
	char ** Aliases = nullptr;            // +0x04
	short AddressType = 2;                // +0x08 AF_INET
	short Length = 4;                     // +0x0A
	unsigned char ** Addresses = nullptr; // +0x0C
};

int Winsock_Socket(int family, int type, int protocol);
extern int (*SocketHandler)(int family, int type, int protocol);
int Winsock_Bind(int socket, WinsockAddress const * address, int length);
extern int (*BindHandler)(int socket, WinsockAddress const * address, int length);
WinsockHost * Winsock_GetHostByName(char const * name);
extern WinsockHost * (*GetHostByNameHandler)(char const * name);
int Winsock_RecvFrom(int socket, void * buffer, int length, int flags, WinsockAddress * from, int * fromLength);
extern int (*RecvFromHandler)(int socket, void * buffer, int length, int flags, WinsockAddress * from, int * fromLength);
int Winsock_SendTo(int socket, void const * buffer, int length, int flags, WinsockAddress const * to, int toLength);
extern int (*SendToHandler)(int socket, void const * buffer, int length, int flags, WinsockAddress const * to,
	int toLength);

// One record of EnumProtocolsA's buffer (PROTOCOL_INFOA, 0x20 bytes in
// the original: the name pointer is the last field, +0x1C).
struct WinsockProtocolInfo
{
	unsigned ServiceFlags = 0; // +0x00
	int AddressFamily = 0;     // +0x04
	int MaxSockAddr = 0;       // +0x08
	int MinSockAddr = 0;       // +0x0C
	int SocketType = 0;        // +0x10
	int Protocol = 0;          // +0x14
	unsigned MessageSize = 0;  // +0x18
	char const * Name = nullptr; // +0x1C
};

// WSAStartup: `data` is the caller's WSADATA block (its first two words
// the version given and the highest supported). 0, or an error code.
int Winsock_Startup(unsigned short version, void * data);
extern int (*StartupHandler)(unsigned short version, void * data);

// EnumProtocolsA: the protocols of the 0-terminated list `protocols` into
// `buffer` (`*length` bytes, records of WinsockProtocolInfo); the count,
// or -1 (SOCKET_ERROR).
int Winsock_EnumProtocols(int const * protocols, WinsockProtocolInfo * buffer, unsigned long * length);
extern int (*EnumProtocolsHandler)(int const * protocols, WinsockProtocolInfo * buffer, unsigned long * length);

// The loopback's state, for tests: the option value set (false when none
// was), the setsockopt calls made, the host name and the last error.
bool Winsock_Option(int socket, int level, int option, int * value);
extern int WinsockOptionLog;
extern char const * WinsockHostName;
extern int WinsockLastError;
// Forgets every option and zeroes the log and the last error.
void Winsock_Reset();

} // namespace Platform
