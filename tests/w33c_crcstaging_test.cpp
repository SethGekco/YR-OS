// Wave 33c: the CRC engine's value of a short word (1 to 3 bytes staged)
// pads the word inside the engine's own staging buffer, the count first,
// then the first staged byte repeated, and the engine keeps that padding
// until later bytes overwrite it. tools/oracle/match compared the whole
// engine with the executable's after staged bytes and a value
// (2026-12-07, 1,200 runs, staged one at a time or through the buffer
// form, which answers the value and so pads after every call);
// HouseClass::ComputeCRC had shown the padding.
//
// VERIFIES 0x4A1DE0
#include "runtime/crc.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

struct Raw
{
	unsigned CRC;
	unsigned Index;
	unsigned char Staging[4];
};
static_assert(sizeof(Raw) == sizeof(CRCEngine));

void Check(char const * what, CRCEngine const & engine, unsigned crc, unsigned index,
	unsigned char const (&staging)[4])
{
	Raw raw;
	std::memcpy(&raw, &engine, sizeof raw);
	if (raw.CRC != crc || raw.Index != index || std::memcmp(raw.Staging, staging, 4) != 0) {
		std::printf("FAIL %s: crc %08x index %u staging %02x %02x %02x %02x\n", what, raw.CRC, raw.Index,
			raw.Staging[0], raw.Staging[1], raw.Staging[2], raw.Staging[3]);
		++failures;
	}
}

} // namespace

int main()
{
	CRCEngine engine(0x12345678u);
	engine('A');
	engine('B');
	Check("two staged", engine, 0x12345678u, 2, {0x41, 0x42, 0x00, 0x00});
	engine();
	Check("two staged, the value taken", engine, 0x12345678u, 2, {0x41, 0x42, 0x02, 0x41});
	engine('C');
	Check("a third overwrites the count", engine, 0x12345678u, 3, {0x41, 0x42, 0x43, 0x41});
	engine();
	Check("three staged, the value taken", engine, 0x12345678u, 3, {0x41, 0x42, 0x43, 0x03});

	// The value with padding is the CRC of the padded word, the same
	// whether or not it was taken before.
	CRCEngine fresh(0x12345678u);
	fresh('A');
	fresh('B');
	fresh('C');
	if (fresh() != engine()) {
		std::printf("FAIL the padded value depends on an earlier value\n");
		++failures;
	}

	// The fourth folds the word in (the staging bytes as staged); the next
	// byte clears the word first.
	engine('D');
	Raw raw;
	std::memcpy(&raw, &engine, sizeof raw);
	unsigned char const abcd[4] = {0x41, 0x42, 0x43, 0x44};
	Check("the fourth folds", engine, Crc32_Words(0x12345678u, abcd, 4), 0, {0x41, 0x42, 0x43, 0x44});
	engine('E');
	Check("a new word cleared", engine, raw.CRC, 1, {0x45, 0x00, 0x00, 0x00});

	// The buffer form answers the value, so it leaves the padding after
	// every call: here three bytes left over.
	CRCEngine buffer(0);
	unsigned char const bytes[7] = {1, 2, 3, 4, 0x10, 0x20, 0x30};
	buffer(bytes, 7);
	unsigned const before = Crc32_Words(0, bytes, 4);
	Check("three left over, padded", buffer, before, 3, {0x10, 0x20, 0x30, 0x03});
	unsigned char const one = 0x40;
	buffer(&one, 1);
	unsigned char const word[4] = {0x10, 0x20, 0x30, 0x40};
	Check("the padding overwritten and folded", buffer, Crc32_Words(before, word, 4), 0, {0x10, 0x20, 0x30, 0x40});

	if (failures == 0)
		std::printf("w33c_crcstaging_test: all passed\n");
	return failures == 0 ? 0 : 1;
}
