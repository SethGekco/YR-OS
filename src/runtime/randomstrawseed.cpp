// RandomStraw's seeding (wave 22u, upper range; randomstraw.h).

#include "runtime/randomstraw.h"

#include "runtime/shapipe.h"

#include <cstring>

namespace {

// The body Seed_Bit and Seed_Byte share (Seed_Byte inlines it).
void Seed_One(RandomStraw & straw, int seed)
{
	unsigned char * const bytes = reinterpret_cast<unsigned char *>(straw.Random); // +0x14, 256 bytes
	static_assert(sizeof(straw.Random) == 0x100);
	int const bits = straw.SeedBits; // +0x0C
	// cdq / and 7 / add / sar 3: a division toward zero, then the low byte.
	unsigned char & byte = bytes[(bits / 8) & 0xFF];
	if ((seed & 1) != 0) {
		byte = static_cast<unsigned char>(byte ^ (1u << (bits & 7)));
	}
	if (++straw.SeedBits != 0x800) {
		return;
	}
	// A fresh engine on the stack (only IsCached, Acc, Length and
	// PartialCount are set; Partial is not read before it is filled).
	SHAPipe::Engine sha;
	for (unsigned i = 0; i < 0x100; ++i) {
		unsigned char digest[20];
		sha.Hash(bytes, 0x100);  // 0x69D960
		sha.Result(digest);      // 0x69D9E0
		unsigned const count = 0x100 - i < 0x14 ? 0x100 - i : 0x14;
		std::memcpy(bytes + i, digest, count); // 0x7CA090
	}
}

} // namespace

// gamemd 0x661770 RandomStraw::Seed_Bit(int) (?)
void RandomStraw::Seed_Bit(int seed)
{
	Seed_One(*this, seed);
}

// gamemd 0x661850 RandomStraw::Seed_Byte(char) (?)
void RandomStraw::Seed_Byte(char seed)
{
	// The executable shifts the signed byte (sar); only bit 0 is read each
	// time, so the bits seen are the byte's own, lowest first.
	int value = seed;
	for (int i = 0; i < 8; ++i) {
		Seed_One(*this, value);
		value >>= 1;
	}
}
