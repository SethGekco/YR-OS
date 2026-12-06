#include "platform/deviceio.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace Platform {

int (*DeviceIoControlHandler)(void * device, unsigned code, void * in, unsigned inSize, void * out,
	unsigned outSize, unsigned * returned, void * overlapped) = nullptr;

int Device_Io_Control(void * device, unsigned code, void * in, unsigned inSize, void * out, unsigned outSize,
	unsigned * returned, void * overlapped)
{
	if (DeviceIoControlHandler != nullptr) {
		return DeviceIoControlHandler(device, code, in, inSize, out, outSize, returned, overlapped);
	}
#ifdef _WIN32
	static_assert(sizeof(unsigned) == sizeof(DWORD), "the count is a DWORD");
	return ::DeviceIoControl(static_cast<HANDLE>(device), code, in, inSize, out, outSize,
		reinterpret_cast<DWORD *>(returned), static_cast<OVERLAPPED *>(overlapped)); // 0x7E11B8
#else
	return 0;
#endif
}

} // namespace Platform
