#pragma once

// Platform shim, not a conversion: stands in for the Win32 calls the mouse
// code imports. There is no system cursor, no window capture and only one
// thread here, so each call keeps the state the game could observe and
// counts what it was asked, for the tests.
// Wave 28b: on Windows (_WIN32) ShowCursor, GetCapture, SetCapture and
// ReleaseCapture are the real calls, the counts kept as here
// (Mouse_CursorDisplayCount the count the system answered). Modelling: a
// count a test writes into Mouse_CursorDisplayCount stands for the system
// from then on, and a capture window that is no window of the system
// answers as stored, as a handler would.
// Wave 28d: Mouse_Lock and Mouse_Unlock carry the mouse mutex's handle
// (0xB78168, WWMouseClass::MutexHandle); on Windows they are the real
// WaitForSingleObject (10 seconds) and ReleaseMutex on it, the counts
// kept as here. On the host there is one thread and no mutex: they only
// count.
namespace Platform {

// ShowCursor(BOOL): the system cursor's display count goes up (show) or
// down (hide) by one; the cursor shows while the count is 0 or more.
// Answers the new count, as the Win32 call does. Starts at 0.
int Mouse_ShowCursor(bool show);
extern int Mouse_CursorDisplayCount;

// WaitForSingleObject(mutex, 10000) (0x7E11DC) / ReleaseMutex(mutex)
// (0x7E1198) on the mouse mutex (the handle at 0xB78168): the wait's
// answer (WAIT_OBJECT_0 0, WAIT_TIMEOUT 0x102, WAIT_FAILED 0xFFFFFFFF for
// a null or closed handle) and ReleaseMutex's (nonzero when it was given
// back). The executable only logs a time-out (to the compiled-out log
// 0x4068E0) and never looks at the release. On the host, with one thread,
// the wait never times out: 0 and 1, and the pair keeps a nesting depth
// (on Windows too).
unsigned Mouse_Lock(void * mutex = nullptr);
int Mouse_Unlock(void * mutex = nullptr);
extern int Mouse_LockDepth;
extern int Mouse_LocksTaken;

// GetCapture / ReleaseCapture: the window that has the mouse captured
// (null: none); releasing forgets it.
void * Mouse_GetCapture();
void Mouse_ReleaseCapture();
extern void * Mouse_CaptureWindow;
extern int Mouse_CaptureReleases;

// SetCapture (0x7E13FC; wave 24a, for the campaign menu 0x52EC00): `window`
// takes the mouse (what Mouse_GetCapture then answers); the window that
// had it before (null: none) is answered. Counted in Mouse_CaptureTakes.
void * Mouse_SetCapture(void * window);
extern int Mouse_CaptureTakes;

} // namespace Platform
