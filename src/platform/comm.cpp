#include "platform/comm.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>

#include <cstdint>
#endif

namespace Platform {

#ifdef _WIN32
namespace {

// The device's handles are the system's, carried as plain numbers (a
// HANDLE is 32 bits in this build).
HANDLE Native(int handle)
{
	return reinterpret_cast<HANDLE>(static_cast<std::intptr_t>(handle));
}

// The structures the calls take are the system's, field for field.
static_assert(sizeof(CommState) == sizeof(DCB), "CommState is a DCB");
static_assert(sizeof(CommTimeouts) == sizeof(COMMTIMEOUTS), "CommTimeouts is a COMMTIMEOUTS");
static_assert(sizeof(CommStatus) == sizeof(COMSTAT), "CommStatus is a COMSTAT");
static_assert(sizeof(CommOverlapped) == sizeof(OVERLAPPED), "CommOverlapped is an OVERLAPPED");
static_assert(sizeof(unsigned) == sizeof(DWORD), "the counts are DWORDs");

} // namespace
#endif

int CommDevice::Open(char const * name)
{
#ifdef _WIN32
	// GENERIC_READ | GENERIC_WRITE, no sharing, no security, OPEN_EXISTING,
	// FILE_FLAG_OVERLAPPED, no template (WinModemClass's arguments).
	HANDLE const handle = ::CreateFileA(name, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
		FILE_FLAG_OVERLAPPED, nullptr); // 0x7E11BC
	return static_cast<int>(reinterpret_cast<std::intptr_t>(handle));
#else
	(void)name;
	return -1;
#endif
}

bool CommDevice::Close(int handle)
{
#ifdef _WIN32
	return ::CloseHandle(Native(handle)) != FALSE; // 0x7E11E0
#else
	(void)handle;
	return false;
#endif
}

bool CommDevice::Setup(int handle, unsigned inQueue, unsigned outQueue)
{
#ifdef _WIN32
	return ::SetupComm(Native(handle), inQueue, outQueue) != FALSE; // 0x7E1170
#else
	(void)handle;
	(void)inQueue;
	(void)outQueue;
	return false;
#endif
}

bool CommDevice::Purge(int handle, unsigned flags)
{
#ifdef _WIN32
	return ::PurgeComm(Native(handle), flags) != FALSE; // 0x7E116C
#else
	(void)handle;
	(void)flags;
	return false;
#endif
}

int CommDevice::Create_Event(bool manualReset, bool signalled)
{
#ifdef _WIN32
	HANDLE const event = ::CreateEventA(nullptr, manualReset ? TRUE : FALSE, signalled ? TRUE : FALSE, nullptr); // 0x7E1168
	return static_cast<int>(reinterpret_cast<std::intptr_t>(event));
#else
	(void)manualReset;
	(void)signalled;
	return 0;
#endif
}

bool CommDevice::Reset_Event(int event)
{
#ifdef _WIN32
	return ::ResetEvent(Native(event)) != FALSE; // 0x7E1178
#else
	(void)event;
	return false;
#endif
}

bool CommDevice::Get_State(int handle, CommState * state)
{
#ifdef _WIN32
	return ::GetCommState(Native(handle), reinterpret_cast<DCB *>(state)) != FALSE; // 0x7E1164
#else
	(void)handle;
	(void)state;
	return false;
#endif
}

bool CommDevice::Set_State(int handle, CommState const * state)
{
#ifdef _WIN32
	return ::SetCommState(Native(handle), reinterpret_cast<DCB *>(const_cast<CommState *>(state))) != FALSE; // 0x7E1260
#else
	(void)handle;
	(void)state;
	return false;
#endif
}

bool CommDevice::Set_Timeouts(int handle, CommTimeouts const * timeouts)
{
#ifdef _WIN32
	return ::SetCommTimeouts(Native(handle), reinterpret_cast<COMMTIMEOUTS *>(const_cast<CommTimeouts *>(timeouts)))
		!= FALSE; // 0x7E1258
#else
	(void)handle;
	(void)timeouts;
	return false;
#endif
}

bool CommDevice::Clear_Error(int handle, unsigned * errors, CommStatus * status)
{
#ifdef _WIN32
	return ::ClearCommError(Native(handle), reinterpret_cast<DWORD *>(errors), reinterpret_cast<COMSTAT *>(status))
		!= FALSE; // 0x7E1158
#else
	(void)handle;
	(void)errors;
	(void)status;
	return false;
#endif
}

bool CommDevice::Get_Mask(int handle, unsigned * mask)
{
#ifdef _WIN32
	return ::GetCommMask(Native(handle), reinterpret_cast<DWORD *>(mask)) != FALSE; // 0x7E1174
#else
	(void)handle;
	(void)mask;
	return false;
#endif
}

bool CommDevice::Escape(int handle, unsigned function)
{
#ifdef _WIN32
	return ::EscapeCommFunction(Native(handle), function) != FALSE; // 0x7E1110
#else
	(void)handle;
	(void)function;
	return false;
#endif
}

bool CommDevice::Get_Modem_Status(int handle, unsigned * status)
{
#ifdef _WIN32
	return ::GetCommModemStatus(Native(handle), reinterpret_cast<DWORD *>(status)) != FALSE; // 0x7E117C
#else
	(void)handle;
	(void)status;
	return false;
#endif
}

bool CommDevice::Get_Overlapped_Result(int handle, CommOverlapped * overlapped, unsigned * bytes, bool wait)
{
#ifdef _WIN32
	return ::GetOverlappedResult(Native(handle), reinterpret_cast<OVERLAPPED *>(overlapped),
		reinterpret_cast<DWORD *>(bytes), wait ? TRUE : FALSE) != FALSE; // 0x7E1180
#else
	(void)handle;
	(void)overlapped;
	(void)bytes;
	(void)wait;
	return false;
#endif
}

bool CommDevice::Read(int handle, void * buffer, unsigned count, unsigned * read, CommOverlapped * overlapped)
{
#ifdef _WIN32
	return ::ReadFile(Native(handle), buffer, count, reinterpret_cast<DWORD *>(read),
		reinterpret_cast<OVERLAPPED *>(overlapped)) != FALSE; // 0x7E111C
#else
	(void)handle;
	(void)buffer;
	(void)count;
	(void)read;
	(void)overlapped;
	return false;
#endif
}

bool CommDevice::Write(int handle, void const * buffer, unsigned count, unsigned * written, CommOverlapped * overlapped)
{
#ifdef _WIN32
	return ::WriteFile(Native(handle), buffer, count, reinterpret_cast<DWORD *>(written),
		reinterpret_cast<OVERLAPPED *>(overlapped)) != FALSE; // 0x7E11A0
#else
	(void)handle;
	(void)buffer;
	(void)count;
	(void)written;
	(void)overlapped;
	return false;
#endif
}

unsigned CommDevice::Last_Error()
{
#ifdef _WIN32
	return ::GetLastError(); // 0x7E1200
#else
	return 0;
#endif
}

CommDevice & Default_Comm()
{
	static CommDevice device;
	return device;
}

CommDevice * Comm = &Default_Comm();

} // namespace Platform
