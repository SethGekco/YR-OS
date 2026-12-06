#include "platform/keyboard.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace Platform {

short Keyboard_AsyncStates[256] = {};
int Keyboard_SwapButtons = 0;

short Keyboard_GetAsyncKeyState(int key)
{
#ifdef _WIN32
	// Modelling: a state a test set (nonzero) answers first, as a handler
	// would; the game never sets one, so there the system answers.
	if (key >= 0 && key <= 255 && Keyboard_AsyncStates[key] != 0) {
		return Keyboard_AsyncStates[key];
	}
	return ::GetAsyncKeyState(key); // 0x7E13E0
#else
	if (key < 0 || key > 255) {
		return 0;
	}
	return Keyboard_AsyncStates[key];
#endif
}

int Keyboard_GetSwapButtonMetric()
{
#ifdef _WIN32
	// Modelling: as the key states, a swap a test set answers first.
	if (Keyboard_SwapButtons != 0) {
		return Keyboard_SwapButtons;
	}
	return ::GetSystemMetrics(SM_SWAPBUTTON); // 0x7E13EC
#else
	return Keyboard_SwapButtons;
#endif
}

} // namespace Platform

namespace Platform {

short Keyboard_SyncStates[256] = {};
unsigned (*Keyboard_MapVirtualKeyHandler)(unsigned code, unsigned mapType) = nullptr;
int (*Keyboard_ToAsciiHandler)(unsigned key, unsigned scanCode, unsigned char const * keyStates,
	unsigned short * characters, unsigned flags) = nullptr;

short Keyboard_GetKeyState(int key)
{
#ifdef _WIN32
	// Modelling: a state a test set (nonzero) answers first.
	if (key >= 0 && key <= 255 && Keyboard_SyncStates[key] != 0) {
		return Keyboard_SyncStates[key];
	}
	return ::GetKeyState(key); // 0x7E13A8
#else
	if (key < 0 || key > 255) {
		return 0;
	}
	return Keyboard_SyncStates[key];
#endif
}

unsigned Keyboard_MapVirtualKey(unsigned code, unsigned mapType)
{
	if (Keyboard_MapVirtualKeyHandler != nullptr) {
		return Keyboard_MapVirtualKeyHandler(code, mapType);
	}
#ifdef _WIN32
	return ::MapVirtualKeyA(code, mapType); // 0x7E13E8
#else
	return 0;
#endif
}

int Keyboard_ToAscii(unsigned key, unsigned scanCode, unsigned char const * keyStates, unsigned short * characters,
	unsigned flags)
{
	if (Keyboard_ToAsciiHandler == nullptr) {
#ifdef _WIN32
		return ::ToAscii(key, scanCode, keyStates, reinterpret_cast<WORD *>(characters), flags); // 0x7E13E4
#else
		return 0;
#endif
	}
	return Keyboard_ToAsciiHandler(key, scanCode, keyStates, characters, flags);
}

int (*Keyboard_GetKeyNameTextHandler)(long keyWord, char * buffer, int size) = nullptr;

int Keyboard_GetKeyNameText(long keyWord, char * buffer, int size)
{
	if (Keyboard_GetKeyNameTextHandler == nullptr) {
#ifdef _WIN32
		return ::GetKeyNameTextA(keyWord, buffer, size); // 0x7E1454
#else
		return 0;
#endif
	}
	int const length = Keyboard_GetKeyNameTextHandler(keyWord, buffer, size);
	if (buffer != nullptr && size > 0) {
		buffer[size - 1] = '\0';
	}
	return length;
}

} // namespace Platform
