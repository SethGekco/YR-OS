#include "platform/winsock.h"

namespace Platform {

int (*CloseSocketHandler)(int socket) = nullptr;
int (*AsyncSelectHandler)(int socket, void * window, unsigned message, long events) = nullptr;
int (*CleanupHandler)() = nullptr;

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

} // namespace Platform
