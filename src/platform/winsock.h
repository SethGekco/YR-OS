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
//   gethostname (0x7C89CE, ordinal 57) copies WinsockHostName (SOCKET_ERROR
//   -1 and the error WSAEFAULT, 10014, when the buffer is too short).
//   WSAGetLastError (0x7C897A, ordinal 111) answers WinsockLastError.
namespace Platform {

int Winsock_CloseSocket(int socket);
int Winsock_AsyncSelect(int socket, void * window, unsigned message, long events);
int Winsock_Cleanup();

extern int (*CloseSocketHandler)(int socket);
extern int (*AsyncSelectHandler)(int socket, void * window, unsigned message, long events);
extern int (*CleanupHandler)();

int Winsock_SetSockOpt(int socket, int level, int option, void const * value, int length);
int Winsock_GetSockOpt(int socket, int level, int option, void * value, int * length);
int Winsock_GetHostName(char * name, int length);
int Winsock_GetLastError();

// The loopback's state, for tests: the option value set (false when none
// was), the setsockopt calls made, the host name and the last error.
bool Winsock_Option(int socket, int level, int option, int * value);
extern int WinsockOptionLog;
extern char const * WinsockHostName;
extern int WinsockLastError;
// Forgets every option and zeroes the log and the last error.
void Winsock_Reset();

} // namespace Platform
