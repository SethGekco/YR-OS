#include "ui/windowplacement.h"

#include "runtime/fixes.h"

#include <cstdio>

char WindowPlacement::KeyBuffer[0x401] = {}; // 0xB73060

// gamemd 0x776D40 WindowPlacement::Key_Name(char const *, int) (?)
char * WindowPlacement::Key_Name(char const * prefix, int number)
{
	std::size_t room = sizeof(KeyBuffer); // wsprintfA: at most 1,024 characters
	if constexpr (Fixes::Enabled) {
		// FIX WindowKeyNameBound: the executable writes the whole text
		// into its 32 bytes; this stops at the 32.
		room = 0x20;
	}
	if (prefix != nullptr) {
		std::snprintf(KeyBuffer, room, "%s%d", prefix, number); // 0x7E14B0; 0x81F31C
		return KeyBuffer;
	}
	std::snprintf(KeyBuffer, room, "%d", number); // 0x817F6C
	return KeyBuffer;
}
