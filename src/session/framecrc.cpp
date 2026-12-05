#include "session/framecrc.h"

#include "runtime/fixes.h"

#include <cstring>
#include <vector>

// gamemd 0x64DE80 Game::Add_CRC(unsigned *, int) (?)
void Game::Add_CRC(unsigned * crc, int value)
{
	unsigned const old = *crc;
	// shr 31, then lea (eax, esi*2): the top bit comes round to the bottom.
	*crc = (old >> 31) + old * 2u + static_cast<unsigned>(value);
}

// gamemd 0x5DAC00 Game::Name_CRC(wchar_t const *) (?)
unsigned Game::Name_CRC(WideChar const * text)
{
	// wcscpy (0x7CA489) into the 0xA0-byte buffer; the original has no
	// bound (a name is 20 characters), the copy here stops at its end.
	WideChar copy[80];
	int length = 0;
	while (text[length] != 0 && length < 79) {
		copy[length] = text[length];
		++length;
	}
	copy[length] = 0;
	// _wcsupr (0x7DDCD6): the C locale's fast path, a to z only.
	for (int i = 0; i < length; ++i) {
		if (copy[i] >= 'a' && copy[i] <= 'z') {
			copy[i] = static_cast<WideChar>(copy[i] - ('a' - 'A'));
		}
	}
	unsigned crc = 0;
	// The length is taken again (wcslen 0x7CA405) each round, unsigned.
	for (unsigned i = 0; i < static_cast<unsigned>(length); ++i) {
		Add_CRC(&crc, copy[i]); // 0x64DE80, the character zero-extended
	}
	return crc;
}

// gamemd 0x5DAB80 Game::Name_CRC(char const *) (?)
unsigned Game::Name_CRC(char const * text)
{
	// strcpy into the 80-byte buffer: a longer name runs on over the
	// stack in the executable. Here the buffer takes the whole name.
	std::size_t length = std::strlen(text);
	if constexpr (Fixes::Enabled) {
		// FIX NameCRCNarrowBound: the executable copies the name into its
		// 80-byte buffer unbounded; this keeps the first 79 characters.
		if (length > 79) {
			length = 79;
		}
	}
	std::vector<char> copy(text, text + length);
	copy.push_back(0);
	// _strupr (0x7DCFC4): the C locale's fast path, a to z only.
	for (std::size_t i = 0; i < length; ++i) {
		if (copy[i] >= 'a' && copy[i] <= 'z') {
			copy[i] = static_cast<char>(copy[i] - ('a' - 'A'));
		}
	}
	unsigned crc = 0;
	// The length is taken again (strlen) each round, unsigned.
	for (unsigned i = 0; i < std::strlen(copy.data()); ++i) {
		Add_CRC(&crc, static_cast<signed char>(copy[i])); // 0x64DE80, movsx
	}
	return crc;
}
