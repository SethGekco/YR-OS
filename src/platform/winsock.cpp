#include "platform/winsock.h"

#include <cstring>
#include <map>
#include <tuple>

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
char const * WinsockHostName = "host";
int WinsockLastError = 0;

namespace {

std::map<std::tuple<int, int, int>, int> & Options()
{
	static std::map<std::tuple<int, int, int>, int> options;
	return options;
}

} // namespace

int Winsock_CloseSocket(int socket)
{
	return CloseSocketHandler != nullptr ? CloseSocketHandler(socket) : 0;
}

int Winsock_AsyncSelect(int socket, void * window, unsigned message, long events)
{
	return AsyncSelectHandler != nullptr ? AsyncSelectHandler(socket, window, message, events) : 0;
}

int Winsock_Cleanup()
{
	return CleanupHandler != nullptr ? CleanupHandler() : 0;
}

int Winsock_Startup(unsigned short version, void * data)
{
	if (StartupHandler != nullptr) {
		return StartupHandler(version, data);
	}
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
	static int next = 100;
	return next++;
}

int Winsock_Bind(int socket, WinsockAddress const * address, int length)
{
	return BindHandler != nullptr ? BindHandler(socket, address, length) : 0;
}

WinsockHost * Winsock_GetHostByName(char const * name)
{
	if (GetHostByNameHandler != nullptr) {
		return GetHostByNameHandler(name);
	}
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
	WinsockLastError = 10035; // WSAEWOULDBLOCK
	return -1;
}

int Winsock_SendTo(int socket, void const * buffer, int length, int flags, WinsockAddress const * to, int toLength)
{
	if (SendToHandler != nullptr) {
		return SendToHandler(socket, buffer, length, flags, to, toLength);
	}
	return length;
}

int Winsock_SetSockOpt(int socket, int level, int option, void const * value, int length)
{
	++WinsockOptionLog;
	int stored = 0;
	std::memcpy(&stored, value, static_cast<std::size_t>(length < 4 ? (length > 0 ? length : 0) : 4));
	Options()[{socket, level, option}] = stored;
	return 0;
}

int Winsock_GetSockOpt(int socket, int level, int option, void * value, int * length)
{
	if (GetSockOptHandler != nullptr) {
		return GetSockOptHandler(socket, level, option, value, length);
	}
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
