#pragma once

// Platform shim, not a conversion: the WSOCK32 calls the converted network
// code makes, closesocket (0x7C8992, ordinal 3), WSAAsyncSelect (0x7C89BC,
// ordinal 101) and WSACleanup (0x7C89B6, ordinal 116). There are no
// sockets on the host: each call goes to the handler a test installs;
// without one every call answers 0 (success).
namespace Platform {

int Winsock_CloseSocket(int socket);
int Winsock_AsyncSelect(int socket, void * window, unsigned message, long events);
int Winsock_Cleanup();

extern int (*CloseSocketHandler)(int socket);
extern int (*AsyncSelectHandler)(int socket, void * window, unsigned message, long events);
extern int (*CleanupHandler)();

} // namespace Platform
