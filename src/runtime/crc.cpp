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

void CRCEngine::Stage(unsigned char datum)
{
	if (Index == 0) {
		std::memset(Staging, 0, sizeof(Staging));
	}
	Staging[Index++] = datum;
	if (Index == 4) {
		// The value computation inlined with a full buffer: its padding
		// store lands at Staging[4], one byte past the object, and its fill
		// loop runs zero times. The store is dropped here (memory-unsafe,
		// nothing reads it); the word is folded in as the original does.
		CRC = Crc32_Words(CRC, Staging, 4);
		Index = 0;
	}
}

// gamemd 0x4A1C10 CRCEngine::operator()(char)
void CRCEngine::operator()(char datum)
{
	Stage(static_cast<unsigned char>(datum));
}

// gamemd 0x4A1CA0 CRCEngine::operator()(bool)
void CRCEngine::operator()(bool datum)
{
	// Any non-zero byte is staged as 1.
	Stage(datum ? 1 : 0);
}

// gamemd 0x4A1D30 CRCEngine::operator()(short)
void CRCEngine::operator()(short datum)
{
	(*this)(&datum, 2);
}

// gamemd 0x4A1D50 CRCEngine::operator()(int)
void CRCEngine::operator()(int datum)
{
	(*this)(&datum, 4);
}

// gamemd 0x4A1D70 CRCEngine::operator()(float)
void CRCEngine::operator()(float datum)
{
	(*this)(&datum, 4);
}

// gamemd 0x4A1D90 CRCEngine::operator()(double)
void CRCEngine::operator()(double datum)
{
	(*this)(&datum, 8);
}

// gamemd 0x4A1DB0 CRCEngine::operator()(char const *)
void CRCEngine::operator()(char const * string)
{
	if (string != nullptr) {
		int length = 0;
		while (string[length] != '\0') {
			++length;
		}
		(*this)(string, length);
	}
}

// gamemd 0x4A1FF0 Crc32_String(char const *, unsigned) (?)
unsigned Crc32_String(char const * string, unsigned crc)
{
	Table const & table = The_Table(); // 0x81F7B4
	unsigned c = ~crc;
	for (unsigned char const * p = reinterpret_cast<unsigned char const *>(string); *p != 0; ++p) {
		c = (c >> 8) ^ table.Entry[(c & 0xFF) ^ *p];
	}
	return ~c;
}
