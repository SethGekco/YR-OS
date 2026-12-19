#pragma once
#include "platform/systemcall.h"

// (?) A bit cursor over a byte buffer, bit 0 first: the reading and
// writing steps of the seven-bit packing (Wstring::PackSevenBits, 0x4335E0,
// does them in line; these are the out-of-line copies beside it). Eight
// bytes in the executable: the byte pointer, then the bit number. The
// functions take the cursor in ECX and the buffer or the bit in EDX; no
// caller in the executable. Named by behavior.
struct SevenBitCursor
{
	// At bit 0 of `at`; answers that bit.
	bool OPENYR_FASTCALL StartRead(unsigned char const * at);
	// On to the next bit (the next byte after bit 7); answers it.
	bool NextBit();
	// At bit 0 of `at`, which is set to `first` whole.
	void OPENYR_FASTCALL StartWrite(unsigned char * at, unsigned char first);
	// On to the next bit (the next byte, cleared, after bit 7), which
	// `bit` shifted to it is or-ed into (any bits of `bit` above the
	// first spill into the higher bits of the byte).
	void OPENYR_FASTCALL PutBit(unsigned char bit);

	unsigned char * At = nullptr; // +0x00
	unsigned char Bit = 0;        // +0x04
};

namespace SevenBits {

// (?) Undoes Wstring::PackSevenBits: `bits` bits (counting the first)
// from `packed` into `out`, every eighth bit of the packed stream (a 1
// before each run of seven) skipped. Answers (`bits` + 7) / 8, unsigned.
// Quirk kept: `bits` of 0 runs the loop until the count wraps. Takes
// `packed` in ECX and `out` in EDX; no caller in the executable. Named by
// behavior.
unsigned Unpack(unsigned char const * packed, unsigned char * out, int bits);

} // namespace SevenBits
