#include "cddrive/cdtrayshim.h"

namespace Platform {

void * (*DeviceOpenHandler)(char const * name, unsigned access, unsigned share, unsigned creation,
	unsigned flags) = nullptr;
void * DiocParameterBlock = nullptr;

void * Device_Open(char const * name, unsigned access, unsigned share, unsigned creation, unsigned flags)
{
	if (DeviceOpenHandler != nullptr) {
		return DeviceOpenHandler(name, access, share, creation, flags);
	}
	return Device_Invalid();
}

} // namespace Platform
