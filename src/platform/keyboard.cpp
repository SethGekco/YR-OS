#include "platform/keyboard.h"

namespace Platform {

short Keyboard_AsyncStates[256] = {};
int Keyboard_SwapButtons = 0;

short Keyboard_GetAsyncKeyState(int key)
{
	if (key < 0 || key > 255) {
		return 0;
	}
	return Keyboard_AsyncStates[key];
}

int Keyboard_GetSwapButtonMetric()
{
	return Keyboard_SwapButtons;
}

} // namespace Platform

namespace Platform {

short Keyboard_SyncStates[256] = {};
unsigned (*Keyboard_MapVirtualKeyHandler)(unsigned code, unsigned mapType) = nullptr;
int (*Keyboard_ToAsciiHandler)(unsigned key, unsigned scanCode, unsigned char const * keyStates,
	unsigned short * characters, unsigned flags) = nullptr;

short Keyboard_GetKeyState(int key)
{
	if (key < 0 || key > 255) {
		return 0;
	}
	return Keyboard_SyncStates[key];
}

unsigned Keyboard_MapVirtualKey(unsigned code, unsigned mapType)
{
	return Keyboard_MapVirtualKeyHandler != nullptr ? Keyboard_MapVirtualKeyHandler(code, mapType) : 0;
}

int Keyboard_ToAscii(unsigned key, unsigned scanCode, unsigned char const * keyStates, unsigned short * characters,
	unsigned flags)
{
	if (Keyboard_ToAsciiHandler == nullptr) {
		return 0;
	}
	return Keyboard_ToAsciiHandler(key, scanCode, keyStates, characters, flags);
}

int (*Keyboard_GetKeyNameTextHandler)(long keyWord, char * buffer, int size) = nullptr;

int Keyboard_GetKeyNameText(long keyWord, char * buffer, int size)
{
	if (Keyboard_GetKeyNameTextHandler == nullptr) {
		return 0;
	}
	int const length = Keyboard_GetKeyNameTextHandler(keyWord, buffer, size);
	if (buffer != nullptr && size > 0) {
		buffer[size - 1] = '\0';
	}
	return length;
}

} // namespace Platform
