#include "text/strtrim.h"

#include <cstring>

// gamemd 0x727CF0 strtrim(char * text)
void strtrim(char * text)
{
	if (text == nullptr) {
		return;
	}
	// Bytes are compared unsigned: characters 0x80 and above are not space.
	unsigned char * first = reinterpret_cast<unsigned char *>(text);
	if (*first != 0) {
		while (*first != 0 && *first <= 0x20) {
			++first;
		}
		if (first != reinterpret_cast<unsigned char *>(text)) {
			// Overlapping forward copy; the original does it with an inline
			// strcpy, which is safe in this direction.
			std::memmove(text, first, std::strlen(reinterpret_cast<char *>(first)) + 1);
		}
	}
	// Quirk: `first` still points at text[lead] (lead = bytes of leading
	// whitespace removed) and is re-read every round, so the trailing trim
	// stops as soon as that byte is zero: never starts when the rest is exactly
	// lead bytes long (its terminator sits there), and stops after zeroing
	// index lead itself ("   ab  " becomes "ab ", "  x   " becomes "x ").
	// Kept.
	for (int i = static_cast<int>(std::strlen(text)) - 1;
	     i >= 0 && *first != 0 && static_cast<unsigned char>(text[i]) < 0x21; --i) {
		text[i] = 0;
	}
}
