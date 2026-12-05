#include "platform/commbreak.h"

namespace Platform {

bool (*CommBreakHandler)(int handle, bool on) = nullptr;

bool Set_Comm_Break(int handle)
{
	return CommBreakHandler != nullptr && CommBreakHandler(handle, true);
}

bool Clear_Comm_Break(int handle)
{
	return CommBreakHandler != nullptr && CommBreakHandler(handle, false);
}

} // namespace Platform
