// Wave 21b (middle range): the bit-array helpers (runtime/bitarray).
// Expected values by hand from the disassembly (signed division and
// remainder by 8; the shift of an 8-bit register by the remainder's low
// five bits).
// VERIFIES 0x54A900
// VERIFIES 0x54A950
// VERIFIES 0x54A990
// VERIFIES 0x54A9E0
#include "runtime/bitarray.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	unsigned char bytes[6] = {};
	BitArray::Set(bytes, 0, 1);
	BitArray::Set(bytes, 9, 7);
	BitArray::Set(bytes, 23, 1);
	Check("set", bytes[0] == 0x01 && bytes[1] == 0x02 && bytes[2] == 0x80);
	Check("get", BitArray::Get(bytes, 0) && BitArray::Get(bytes, 9) && BitArray::Get(bytes, 23)
		&& !BitArray::Get(bytes, 1) && !BitArray::Get(bytes, 8) && !BitArray::Get(bytes, 22));
	BitArray::Set(bytes, 9, 0);
	Check("cleared", bytes[1] == 0 && !BitArray::Get(bytes, 9) && bytes[0] == 0x01 && bytes[2] == 0x80);

	// A negative bit: byte bit / 8 (toward zero), the remainder's shift.
	// -1: byte 0, shift 31: the byte's mask is 0, nothing changes.
	BitArray::Set(bytes, -1, 1);
	Check("bit -1: nothing", bytes[0] == 0x01 && !BitArray::Get(bytes, -1));
	// -9: byte -1 (one before the array), shift (-1 & 31) = 31: nothing.
	BitArray::Set(bytes + 1, -9, 1);
	Check("bit -9: nothing", bytes[0] == 0x01);
	// -8: byte -1, remainder 0: bit 0 of the byte before.
	BitArray::Set(bytes + 1, -8, 1);
	Check("bit -8: the byte before", bytes[0] == 0x01 && BitArray::Get(bytes + 1, -8));
	BitArray::Set(bytes + 1, -8, 0);
	Check("bit -8 cleared", bytes[0] == 0x00);

	// The first set bit: the zero bytes skipped.
	unsigned char scan[4] = {0x00, 0x00, 0x28, 0xFF};
	Check("first set", BitArray::First_Set(scan) == 19);
	scan[0] = 0x80;
	Check("first set: the first byte", BitArray::First_Set(scan) == 7);

	// The first clear bit: the 0xFF bytes skipped.
	unsigned char full[4] = {0xFF, 0xFF, 0x0F, 0x00};
	Check("first clear", BitArray::First_Clear(full) == 20);
	full[0] = 0xFE;
	Check("first clear: the first byte", BitArray::First_Clear(full) == 0);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
