#pragma once

// Platform shim, not a conversion: stands in for the two Win32 calls the
// key-state code imports. There is no keyboard and no mouse driver here,
// so each call answers what the tests (or, later, the platform layer) set.
namespace Platform {

// GetAsyncKeyState(int): the state word of virtual key `key` (bit 15: the
// key is down; bit 0: pressed since the last ask). Answers the entry of
// Keyboard_AsyncStates for a key from 0 to 255, unchanged (the low bit is
// not cleared), and 0 for any other key, as Windows does for a key it
// does not know.
short Keyboard_GetAsyncKeyState(int key);
extern short Keyboard_AsyncStates[256];

// GetSystemMetrics(SM_SWAPBUTTON): 1 when the left and right mouse
// buttons are swapped, else 0. Answers Keyboard_SwapButtons (0 at start).
int Keyboard_GetSwapButtonMetric();
extern int Keyboard_SwapButtons;

} // namespace Platform
