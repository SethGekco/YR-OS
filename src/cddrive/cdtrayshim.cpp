#include "cddrive/cdtrayshim.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace Platform {

void * (*DeviceOpenHandler)(char const * name, unsigned access, unsigned share, unsigned creation,
	unsigned flags) = nullptr;
void * DiocParameterBlock = nullptr;

void * Device_Open(char const * name, unsigned access, unsigned share, unsigned creation, unsigned flags)
{
	if (DeviceOpenHandler != nullptr) {
		return DeviceOpenHandler(name, access, share, creation, flags);
	}
#ifdef _WIN32
	return ::CreateFileA(name, access, share, nullptr, creation, flags, nullptr); // 0x7E11BC
#else
	return Device_Invalid();
#endif
}

} // namespace Platform
