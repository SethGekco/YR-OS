#pragma once

// Platform shim, not a conversion: stands in for the Win32 calls the mouse
// code imports. There is no system cursor, no window capture and only one
// thread here, so each call keeps the state the game could observe and
// counts what it was asked, for the tests.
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

} // namespace Platform
