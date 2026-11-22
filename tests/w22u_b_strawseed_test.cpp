// VERIFIES 0x661770
// VERIFIES 0x661850
// RandomStraw's seeding (wave 22u, upper range): Seed_Bit flips bit
// SeedBits % 8 of byte SeedBits / 8 when the seed's bit 0 is set (counting
// every call); Seed_Byte feeds the eight bits lowest first; at the 0x800th
// bit the 256 bytes are scrambled by a fresh SHA-1 engine (the digest of
// the i-th run over all the bytes written at byte i, 20 bytes or what is
// left). The first values are by hand; the scrambled bytes come from a
// small Python model (hashlib.sha1, updated with the 256 bytes each run,
// the digest of a copy taken).

#include "runtime/randomstraw.h"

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
	RandomStraw straw;
	unsigned char const * const bytes = reinterpret_cast<unsigned char const *>(straw.Random);

	straw.Seed_Bit(1);
	straw.Seed_Bit(0);
	straw.Seed_Bit(3); // bit 0 set: bit 2
	Check("bits: 1, 0, 1 -> 0x05", bytes[0] == 0x05 && straw.SeedBits == 3);
	straw.Seed_Byte(static_cast<char>(0xB4)); // 0,0,1,0,1,1,0,1 at bits 3..10
	Check("byte 0xB4 -> 0xA5 0x05", bytes[0] == 0xA5 && bytes[1] == 0x05 && straw.SeedBits == 11);

	for (int k = 11; k < 0x7FF; ++k) {
		straw.Seed_Bit(k % 3 == 0 ? 1 : 0);
	}
	// By hand: byte 2 holds k = 16..23, set at 18 and 21.
	Check("before the scramble: plain flips", bytes[2] == 0x24 && straw.SeedBits == 0x7FF);
	straw.Seed_Bit(0x7FF % 3 == 0 ? 1 : 0);
	unsigned char const first[16] = {0x6A, 0x8C, 0x7B, 0xC6, 0x2B, 0xA5, 0xE0, 0xE2, 0x87, 0x56, 0x16, 0xEB, 0x2F, 0x0A,
		0x85, 0xAD};
	bool same = true;
	for (int i = 0; i < 16; ++i) {
		same = same && bytes[i] == first[i];
	}
	Check("scrambled: the first 16 bytes (Python model)", same && straw.SeedBits == 0x800);
	Check("scrambled: the last 4 bytes (Python model)", bytes[252] == 0x24 && bytes[253] == 0x04 && bytes[254] == 0xAE
		&& bytes[255] == 0xA2);

	// Past 0x800 the byte index wraps (256 & 0xFF = 0); no second scramble.
	straw.Seed_Bit(1);
	Check("after: byte 0 flipped, no new scramble", bytes[0] == 0x6B && bytes[1] == 0x8C && straw.SeedBits == 0x801);

	if (failures == 0) {
		std::printf("w22u_b_strawseed: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
