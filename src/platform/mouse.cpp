#include "platform/mouse.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace Platform {

int Mouse_CursorDisplayCount = 0;
int Mouse_LockDepth = 0;
int Mouse_LocksTaken = 0;
void * Mouse_CaptureWindow = nullptr;
int Mouse_CaptureReleases = 0;
int Mouse_CaptureTakes = 0;

#ifdef _WIN32
namespace {

// The count the system last answered, and whether a test took the count
// over.
int CountAnswered = 0;
bool CountByTest = false;

// Whether `window` is a window a test made up (no window of the system).
bool Made_Up(void * window)
{
	return window != nullptr && !::IsWindow(static_cast<HWND>(window));
}

} // namespace
#endif

int Mouse_ShowCursor(bool show)
{
#ifdef _WIN32
	// Modelling: the system's count, kept in Mouse_CursorDisplayCount. A
	// count a test wrote there (it differs from the one the system last
	// answered) stands for the system from then on, as a handler would;
	// the game never writes it.
	if (!CountByTest && Mouse_CursorDisplayCount != CountAnswered) {
		CountByTest = true;
	}
	if (!CountByTest) {
		CountAnswered = ::ShowCursor(show ? TRUE : FALSE); // 0x7E13DC
		Mouse_CursorDisplayCount = CountAnswered;
		return CountAnswered;
	}
	Mouse_CursorDisplayCount += show ? 1 : -1;
	return Mouse_CursorDisplayCount;
#else
	Mouse_CursorDisplayCount += show ? 1 : -1;
	return Mouse_CursorDisplayCount;
#endif
}

unsigned Mouse_Lock(void * mutex)
{
	++Mouse_LockDepth;
	++Mouse_LocksTaken;
#ifdef _WIN32
	return ::WaitForSingleObject(static_cast<HANDLE>(mutex), 10000); // 0x7E11DC
#else
	(void)mutex;
	return 0;
#endif
}

int Mouse_Unlock(void * mutex)
{
	--Mouse_LockDepth;
#ifdef _WIN32
	return ::ReleaseMutex(static_cast<HANDLE>(mutex)); // 0x7E1198
#else
	(void)mutex;
	return 1;
#endif
}

void * Mouse_GetCapture()
{
#ifdef _WIN32
	// Modelling: a window a test stored that is no window of the system
	// answers as stored, as a handler would; the game stores only its own.
	if (Made_Up(Mouse_CaptureWindow)) {
		return Mouse_CaptureWindow;
	}
	return ::GetCapture(); // 0x7E13B0
#else
	return Mouse_CaptureWindow;
#endif
}

void Mouse_ReleaseCapture()
{
#ifdef _WIN32
	::ReleaseCapture(); // 0x7E13F8
#endif
	Mouse_CaptureWindow = nullptr;
	++Mouse_CaptureReleases;
}

void * Mouse_SetCapture(void * window)
{
#ifdef _WIN32
	void * const stored = Mouse_CaptureWindow;
	HWND const previous = ::SetCapture(static_cast<HWND>(window)); // 0x7E13FC
	Mouse_CaptureWindow = window;
	++Mouse_CaptureTakes;
	return Made_Up(stored) ? stored : previous;
#else
	void * const before = Mouse_CaptureWindow;
	Mouse_CaptureWindow = window;
	++Mouse_CaptureTakes;
	return before;
#endif
}

} // namespace Platform
