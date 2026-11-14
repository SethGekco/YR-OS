#include "platform/winsock.h"

#include <cstring>
#include <map>
#include <tuple>

namespace Platform {

int (*CloseSocketHandler)(int socket) = nullptr;
int (*AsyncSelectHandler)(int socket, void * window, unsigned message, long events) = nullptr;
int (*CleanupHandler)() = nullptr;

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
