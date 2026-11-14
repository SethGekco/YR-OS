#include "platform/comm.h"

namespace Platform {

int CommDevice::Open(char const *)
{
	return -1;
}

bool CommDevice::Close(int)
{
	return false;
}

bool CommDevice::Setup(int, unsigned, unsigned)
{
	return false;
}

bool CommDevice::Purge(int, unsigned)
{
	return false;
}

int CommDevice::Create_Event(bool, bool)
{
	return 0;
}

bool CommDevice::Reset_Event(int)
{
	return false;
}

bool CommDevice::Get_State(int, CommState *)
{
	return false;
}

bool CommDevice::Set_State(int, CommState const *)
{
	return false;
}

bool CommDevice::Set_Timeouts(int, CommTimeouts const *)
{
	return false;
}

bool CommDevice::Clear_Error(int, unsigned *, CommStatus *)
{
	return false;
}

bool CommDevice::Get_Mask(int, unsigned *)
{
	return false;
}

bool CommDevice::Escape(int, unsigned)
{
	return false;
}

bool CommDevice::Get_Modem_Status(int, unsigned *)
{
	return false;
}

bool CommDevice::Get_Overlapped_Result(int, CommOverlapped *, unsigned *, bool)
{
	return false;
}

bool CommDevice::Read(int, void *, unsigned, unsigned *, CommOverlapped *)
{
	return false;
}

bool CommDevice::Write(int, void const *, unsigned, unsigned *, CommOverlapped *)
{
	return false;
}

unsigned CommDevice::Last_Error()
{
	return 0;
}

CommDevice & Default_Comm()
{
	static CommDevice device;
	return device;
}

CommDevice * Comm = &Default_Comm();

} // namespace Platform
