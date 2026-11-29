#include "platform/deviceio.h"

namespace Platform {

int (*DeviceIoControlHandler)(void * device, unsigned code, void * in, unsigned inSize, void * out,
	unsigned outSize, unsigned * returned, void * overlapped) = nullptr;

int Device_Io_Control(void * device, unsigned code, void * in, unsigned inSize, void * out, unsigned outSize,
	unsigned * returned, void * overlapped)
{
	if (DeviceIoControlHandler == nullptr) {
		return 0;
	}
	return DeviceIoControlHandler(device, code, in, inSize, out, outSize, returned, overlapped);
}

} // namespace Platform
