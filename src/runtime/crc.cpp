#include "runtime/crc.h"

#include <cstring>

namespace {

// The table at 0x81F7B4 is the standard CRC-32 table (checked against the
// executable's bytes); it is generated here instead of copied.
struct Table
{
	unsigned Entry[256];

	Table()
	{
		for (unsigned n = 0; n < 256; ++n) {
			unsigned c = n;
			for (int bit = 0; bit < 8; ++bit) {
				c = (c & 1) ? (c >> 1) ^ 0xEDB88320u : c >> 1;
			}
			Entry[n] = c;
		}
	}
};

Table const & The_Table()
{
	static Table const table;
	return table;
}

} // namespace

// gamemd 0x4A1FB0
unsigned Crc32_Words(unsigned crc, unsigned char const * bytes, int count)
{
	Table const & table = The_Table();
	unsigned c = ~crc;
	for (; count != 0; --count) {
		c = (c >> 8) ^ table.Entry[(c & 0xFF) ^ *bytes++];
	}
	return ~c;
}

// gamemd 0x4A1DE0 CRCEngine::operator()(void const *, int)
unsigned CRCEngine::operator()(void const * buffer, int length)
{
	unsigned char const * p = static_cast<unsigned char const *>(buffer);

	if (p != nullptr && length > 0) {
		// Finish a word that earlier calls left half filled. The original
		// leaves this loop at once when nothing is staged.
		while (length > 0 && Index >= 1 && Index <= 3) {
			Staging[Index++] = *p++;
			--length;
			if (Index == 4) {
				CRC = Crc32_Words(CRC, Staging, 4);
				Index = 0;
			}
		}

		// Whole words straight from the input.
		for (int words = length / 4; words != 0; --words) {
			CRC = Crc32_Words(CRC, p, 4);
			p += 4;
		}
		length %= 4;

		// The rest waits in the staging buffer. The original clears the
		// whole word when the first byte of a new one arrives.
		for (; length != 0; --length) {
			if (Index == 0) {
				std::memset(Staging, 0, sizeof(Staging));
			}
			Staging[Index++] = *p++;
			if (Index == 4) {
				// Unreachable: at most three bytes remain here and Index
				// started at 0. The original has the flush anyway, and its
				// padding store then lands one byte past the object.
				CRC = Crc32_Words(CRC, Staging, 4);
				Index = 0;
			}
		}
	}

	if (Index != 0) {
		// The game's padding of a short word: the count, then the first
		// staged byte repeated. Computed on a copy; the state is untouched
		// (the original writes the padding into its own buffer, which later
		// bytes overwrite, so the effect is the same).
		unsigned char padded[4];
		std::memcpy(padded, Staging, sizeof(padded));
		padded[Index] = static_cast<unsigned char>(Index);
		for (unsigned i = Index + 1; i < 4; ++i) {
			padded[i] = Staging[0];
		}
		return Crc32_Words(CRC, padded, 4);
	}
	return CRC;
}
