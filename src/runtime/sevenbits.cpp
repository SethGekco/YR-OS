// (?) The seven-bit packing's bit cursor and unpacking (wave 26, lower
// range): unreachable in gamemd.

#include "runtime/sevenbits.h"

// gamemd 0x433560 SevenBitCursor::StartRead(unsigned char const *) (?)
bool SevenBitCursor::StartRead(unsigned char const * at)
{
	At = const_cast<unsigned char *>(at);
	Bit = 0;
	return (*at & 1) != 0;
}

// gamemd 0x433570 SevenBitCursor::NextBit() (?)
bool SevenBitCursor::NextBit()
{
	if (++Bit == 8) {
		Bit = 0;
		++At;
	}
	return (*At & (1u << Bit)) != 0;
}

// gamemd 0x4335A0 SevenBitCursor::StartWrite(unsigned char *, unsigned char) (?)
void SevenBitCursor::StartWrite(unsigned char * at, unsigned char first)
{
	At = at;
	Bit = 0;
	*at = first;
}

// gamemd 0x4335B0 SevenBitCursor::PutBit(unsigned char) (?)
void SevenBitCursor::PutBit(unsigned char bit)
{
	if (++Bit == 8) {
		Bit = 0;
		++At;
		*At = 0;
	}
	*At = static_cast<unsigned char>(*At | (bit << Bit));
}

// gamemd 0x4336C0 SevenBits::Unpack(unsigned char const *, unsigned char *, int) (?)
unsigned SevenBits::Unpack(unsigned char const * packed, unsigned char * out, int bits)
{
	unsigned char inBit = 0;  // BL
	unsigned char outBit = 0;
	unsigned counted = 0;
	unsigned const answer = static_cast<unsigned>(bits) + 7;
	*out = static_cast<unsigned char>(*packed & 1);
	while (--bits != 0) {
		++counted;
		if (counted % 7 == 0) {
			// The 1 bit before the next seven, skipped.
			if (++inBit == 8) {
				inBit = 0;
				++packed;
			}
		}
		if (++inBit == 8) {
			inBit = 0;
			++packed;
		}
		unsigned char const byte = *packed;
		if (++outBit == 8) {
			++out;
			outBit = 0;
			*out = 0;
		}
		unsigned const bit = (byte & (1u << inBit)) != 0 ? 1u : 0u;
		*out = static_cast<unsigned char>(*out | (bit << outBit));
	}
	return answer >> 3;
}
