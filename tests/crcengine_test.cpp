// VERIFIES 0x4A1C10 (CRCEngine::operator()(char)), VERIFIES 0x4A1CA0
// (operator()(bool)), VERIFIES 0x4A1D30 (operator()(short)),
// VERIFIES 0x4A1D50 (operator()(int)), VERIFIES 0x4A1D70 (operator()(float)) and
// VERIFIES 0x4A1D90 (operator()(double)). Each feeds the value's bytes;
// the expected values are those of the verified block operator
// (0x4A1DE0, tests/crc_test.cpp) over the same bytes, worked out by hand
// for the staging behaviour: a byte at a time folds a word in after four
// bytes and otherwise leaves it staged.
#include "runtime/crc.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, unsigned got, unsigned want)
{
	if (got != want) {
		std::printf("FAIL %s: got %08x want %08x\n", what, got, want);
		++failures;
	}
}

unsigned Block(void const * bytes, int length)
{
	CRCEngine crc;
	return crc(bytes, length);
}

} // namespace

int main()
{
	// Bytes one at a time: whole words agree with the block form (and with
	// tests/crc_test.cpp's standard CRC-32 of "12345678").
	{
		CRCEngine crc;
		for (char c : "12345678") {
			if (c != 0) {
				crc(c);
			}
		}
		Check("eight chars", crc(), 0x9ae0daafu);
		crc('9');
		Check("ninth char staged", crc(), 0x279637b1u);
		crc('A');
		Check("two staged", crc(), Block("123456789A", 10));
	}

	// bool: staged as 1 or 0.
	{
		CRCEngine crc;
		crc(true);
		crc(false);
		crc(true);
		crc(true);
		unsigned char const bytes[4] = {1, 0, 1, 1};
		Check("four bools", crc(), Block(bytes, 4));
		crc(true);
		unsigned char const five[5] = {1, 0, 1, 1, 1};
		Check("fifth bool staged", crc(), Block(five, 5));
	}

	// The wider values go through the block operator with their size.
	{
		CRCEngine crc;
		crc(static_cast<short>(0x3231)); // "12" little-endian
		Check("short", crc(), Block("12", 2));
		crc(0x36353433);                 // "3456"
		Check("short then int", crc(), Block("123456", 6));
	}
	{
		CRCEngine crc;
		float const f = 1.5f;
		crc(f);
		Check("float", crc(), Block(&f, 4));
		double const d = -2.25;
		crc(d);
		unsigned char bytes[12];
		std::memcpy(bytes, &f, 4);
		std::memcpy(bytes + 4, &d, 8);
		Check("float then double", crc(), Block(bytes, 12));
	}

	// Mixed: an int then two chars equals the six bytes as a block.
	{
		CRCEngine crc;
		crc(0x34333231); // "1234"
		crc('5');
		crc('6');
		Check("int then chars", crc(), Block("123456", 6));
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
