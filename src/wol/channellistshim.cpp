// Platform shim, not a conversion: the KERNEL32 calls of wol/channellist.h
// (WaitForMultipleObjects, ResetEvent), kept apart from the conversions so
// that only this file includes the SDK's headers (wave 28d).

#include "wol/channellist.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

unsigned (*WOL::WaitEventsHandler)(void * const * events, unsigned count, unsigned milliseconds) = nullptr;
bool (*WOL::ResetEventHandler)(void * event) = nullptr;

unsigned WOL::Wait_Events(void * const * events, unsigned count, unsigned milliseconds)
{
	if (WaitEventsHandler != nullptr) {
		return WaitEventsHandler(events, count, milliseconds);
	}
#ifdef _WIN32
	// Any of them (bWaitAll FALSE), as Get_Channel_List asks (0x77F177).
	return ::WaitForMultipleObjects(count, events, FALSE, milliseconds); // 0x7E113C
#else
	(void)events;
	(void)count;
	(void)milliseconds;
	return 0xFFFFFFFFu;
#endif
}

bool WOL::Reset_Event(void * event)
{
	if (ResetEventHandler != nullptr) {
		return ResetEventHandler(event);
	}
#ifdef _WIN32
	return ::ResetEvent(event) != FALSE; // 0x7E1178
#else
	(void)event;
	return false;
#endif
}
