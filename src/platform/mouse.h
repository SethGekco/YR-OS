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
// answers as stored, as a handler would. Mouse_Lock and Mouse_Unlock stay
// counters everywhere: they do not carry the mouse mutex's handle
// (0xB78168, WWMouseClass::MutexHandle).
namespace Platform {

// ShowCursor(BOOL): the system cursor's display count goes up (show) or
// down (hide) by one; the cursor shows while the count is 0 or more.
// Answers the new count, as the Win32 call does. Starts at 0.
int Mouse_ShowCursor(bool show);
extern int Mouse_CursorDisplayCount;

// WaitForSingleObject / ReleaseMutex on the mouse mutex (the handle at
// 0xB78168): with one thread the wait never times out (the executable only
// prints a warning when it does), so the pair keeps a nesting depth.
void Mouse_Lock();
void Mouse_Unlock();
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
