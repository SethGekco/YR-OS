#pragma once

// Platform shim, not a conversion: stands in for the two Win32 calls the
// key-state code imports. There is no keyboard and no mouse driver here,
// so each call answers what the tests (or, later, the platform layer) set.
// Wave 28b: on Windows (_WIN32) the system's key states, button swap,
// keyboard layout and key names answer (the host's are stand-ins: no key
// down, no layout). Modelling: a nonzero state a test sets in
// Keyboard_AsyncStates, Keyboard_SyncStates or Keyboard_SwapButtons
// answers first there, as a handler would; the game never sets one. A
// handler still answers first.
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

namespace Platform {

// GetKeyState(int) (user32, 0x7E13A8): the state word of virtual key
// `key` as of the message being handled (bit 15: down). Answers the entry
// of Keyboard_SyncStates for a key from 0 to 255, 0 for any other key.
short Keyboard_GetKeyState(int key);
extern short Keyboard_SyncStates[256];

// MapVirtualKeyA (user32, 0x7E13E8) and ToAscii (0x7E13E4): there is no
// keyboard layout on the host, so each answers what the handler a test
// installs answers; without one MapVirtualKeyA answers 0 (no scan code)
// and ToAscii 0 (no character), writing nothing.
unsigned Keyboard_MapVirtualKey(unsigned code, unsigned mapType);
extern unsigned (*Keyboard_MapVirtualKeyHandler)(unsigned code, unsigned mapType);
int Keyboard_ToAscii(unsigned key, unsigned scanCode, unsigned char const * keyStates, unsigned short * characters,
	unsigned flags);
extern int (*Keyboard_ToAsciiHandler)(unsigned key, unsigned scanCode, unsigned char const * keyStates,
	unsigned short * characters, unsigned flags);

// GetKeyNameTextA (user32, 0x7E1454): the name of the key whose message
// word (the scan code in bits 16-23, flags above) is `keyWord`, written
// into `buffer` (at most `size` bytes with the NUL); answers the length.
// There is no keyboard layout on the host, so it answers what the handler
// a test installs answers; without one it writes nothing and answers 0.
// After a handler the buffer is ended at its last byte, as Windows ends
// it.
int Keyboard_GetKeyNameText(long keyWord, char * buffer, int size);
extern int (*Keyboard_GetKeyNameTextHandler)(long keyWord, char * buffer, int size);

} // namespace Platform
