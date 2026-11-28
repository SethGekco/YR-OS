#include "platform/mouse.h"

namespace Platform {

int Mouse_CursorDisplayCount = 0;
int Mouse_LockDepth = 0;
int Mouse_LocksTaken = 0;
void * Mouse_CaptureWindow = nullptr;
int Mouse_CaptureReleases = 0;
int Mouse_CaptureTakes = 0;

int Mouse_ShowCursor(bool show)
{
	Mouse_CursorDisplayCount += show ? 1 : -1;
	return Mouse_CursorDisplayCount;
}

void Mouse_Lock()
{
	++Mouse_LockDepth;
	++Mouse_LocksTaken;
}

void Mouse_Unlock()
{
	--Mouse_LockDepth;
}

void * Mouse_GetCapture()
{
	return Mouse_CaptureWindow;
}

void Mouse_ReleaseCapture()
{
	Mouse_CaptureWindow = nullptr;
	++Mouse_CaptureReleases;
}

void * Mouse_SetCapture(void * window)
{
	void * const before = Mouse_CaptureWindow;
	Mouse_CaptureWindow = window;
	++Mouse_CaptureTakes;
	return before;
}

} // namespace Platform
