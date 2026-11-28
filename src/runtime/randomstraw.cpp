#include "runtime/randomstraw.h"

#include <cstdint>

namespace {

// The mixing function's two four-word tables (0x839644 and 0x839694, the
// ones Randomizer's constructor reads).
std::uint32_t const MixXor[4] = {0xBAA96887u, 0x1E17D32Cu, 0x03BCDC3Cu, 0x0F33D1B2u};
std::uint32_t const MixAdd[4] = {0x4B0F3B58u, 0xE874F0C3u, 0x6955C5A6u, 0x55A7CA46u};

} // namespace

// gamemd 0x4E7D10 RandomStraw::CryptRandom initializer (?)
RandomStraw RandomStraw::CryptRandom; // 0xA8E7B0

// gamemd 0x65C890 HashRandom::HashRandom(unsigned, unsigned) (?)
HashRandom::HashRandom(unsigned seed, unsigned index)
	: Seed(seed)
	, Index(index)
{
}

// gamemd 0x65C8B0 HashRandom::Next() (?)
unsigned HashRandom::Next()
{
	std::uint32_t left = Seed;
	std::uint32_t right = Index;
	Index = Index + 1;
	for (int round = 0; round < 4; ++round) {
		std::uint32_t const x = MixXor[round] ^ right;
		std::uint32_t const high = static_cast<std::uint32_t>(static_cast<std::int32_t>(x) >> 16); // sar: sign-extended
		std::uint32_t const low = x & 0xFFFFu;
		std::uint32_t const square = ~(high * high) + low * low;
		// Not a true rotate: the right shift is arithmetic, so a negative
		// `square` fills the upper half with ones.
		std::uint32_t const swapped = static_cast<std::uint32_t>(static_cast<std::int32_t>(square) >> 16) | (square << 16);
		std::uint32_t const next = ((swapped ^ MixAdd[round]) + high * low) ^ left;
		left = right;
		right = next;
	}
	return right;
}

// gamemd 0x6616B0 RandomStraw::RandomStraw()
RandomStraw::RandomStraw()
{
	// The 32 generators are made with (0, 0) by the member initializers
	// (0x65C890 each); then the counts and every generator byte are
	// cleared again (0x40 dwords from +0x14).
	SeedBits = 0;
	Current = 0;
	for (HashRandom & random : Random) {
		random.Seed = 0;
		random.Index = 0;
	}
}

// gamemd 0x661C70 RandomStraw::~RandomStraw() (deleting)
RandomStraw::~RandomStraw()
{
	SeedBits = 0;
	Current = 0;
	for (HashRandom & random : Random) {
		random.Seed = 0;
		random.Index = 0;
	}
	// Straw::~Straw unchains.
}

// gamemd 0x661C10 RandomStraw::Get(void *, int)
int RandomStraw::Get(void * buffer, int length)
{
	if (buffer == nullptr || length < 1) {
		return Straw::Get(buffer, length);
	}
	unsigned char * out = static_cast<unsigned char *>(buffer);
	for (int i = 0; i < length; ++i) {
		int const which = Current;
		Current = which + 1;
		out[i] = static_cast<unsigned char>(Random[which].Next()); // the low byte
		Current &= 0x1F;
	}
	return length;
}
