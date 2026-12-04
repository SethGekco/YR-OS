#pragma once

#include "runtime/straw.h"

// (?) A random number generator without state of its own beyond a seed and
// a counter: each number is the counter (then advanced) mixed with the seed
// by four rounds of the mixing function the game's Randomizer constructor
// (0x65C6D0) inlines. 8 bytes; the 32 of RandomStraw. Named by behavior.
struct HashRandom
{
	HashRandom(unsigned seed, unsigned index);

	// The next number.
	unsigned Next();

	// (?) A number from `minval` to `maxval` (0x65C910; either order, equal
	// answers it without a step; nothing calls it): the bits up to the
	// highest set one of the magnitude (bit 31 at most) taken from fresh
	// numbers (Next, in line) until one is not past the magnitude, plus
	// the smaller end. Quirks kept: a magnitude with bit 31 set makes the
	// mask 0 (the shift count 32 taken mod 32) and never ends, as does any
	// range of 2^31 or more; a magnitude of 0x7FFFFFFF answers the smaller
	// end plus 0x80000000 without a step. Named by behavior.
	int Ranged(int minval, int maxval);

	unsigned Seed;  // +0x00 (?)
	unsigned Index; // +0x04 (?) advanced by every number
};

// A straw that hands out random bytes, one number of its 32 generators per
// byte, round robin (the source behind it is used only for a Get without a
// buffer or a positive length). The game's one, CryptRandom, makes the
// Blowfish keys of what the game enciphers. Class name from the
// executable's RTTI (vtable 0x7F0AFC: the destructor, Straw::Get_From,
// Get); the fields are named by behavior. Seeding is in
// randomstrawseed.cpp (wave 22u, upper range).
class RandomStraw : public Straw
{
public:
	// The generators are made with seed and counter 0, then all their
	// bytes cleared again.
	RandomStraw();

	// Clears the generators and the counts, then unchains.
	~RandomStraw() override;

	// `length` random bytes into `buffer`; the answer is `length`. Without
	// a buffer or a positive length, the source's answer (Straw::Get).
	int Get(void * buffer, int length) override;

	// (?) The game's random straw, 0xA8E7B0 (made by the static
	// initializer 0x4E7D10, destroyed at exit by 0x4E7D30). PKStraw's
	// enciphering draws its keys from it.
	static RandomStraw CryptRandom;

	// (?) One seed bit (bit 0 of `seed`) flipped into the generators'
	// bytes: bit SeedBits % 8 of byte SeedBits / 8 (both from the count
	// before it is advanced; the byte index taken modulo 256). When the
	// count reaches 0x800 the bytes are scrambled once: a new SHA-1 engine
	// hashes all 256 bytes 256 times, the digest of the i-th run
	// overwriting bytes i to i + 19 (fewer at the end). Named by behavior.
	void Seed_Bit(int seed);

	// (?) The eight bits of `seed`, lowest first, each as Seed_Bit
	// (inline). Named by behavior.
	void Seed_Byte(char seed);

	// (?) The sixteen bits of `seed`, lowest first, each as Seed_Bit (in
	// line; 0x661960, nothing calls it). Named by behavior.
	void Seed_Short(short seed);

	// (?) The thirty-two bits of `seed`, lowest first, each as Seed_Bit
	// (in line; 0x661A60, nothing calls it). Named by behavior.
	void Seed_Long(long seed);

	// (?) The generators' bytes scrambled as Seed_Bit does at 0x800 bits
	// (a new SHA-1 engine, 256 runs over the 256 bytes, each digest copied
	// in at the run's place), the count left alone (0x661B70, nothing
	// calls it). Named by behavior.
	void Scramble_Seed();

	// (?) The seed bits still wanted: 0x800 less SeedBits, 0 once it has
	// 0x800 or more (0x661750, nothing calls it). Named by behavior.
	int Seed_Bits_Needed() const;

	// (?) The counts and every generator byte cleared, as the constructor
	// clears them (0x661730, nothing calls it). Named by behavior.
	void Reset();

	int SeedBits = 0;          // +0x0C (?) seed bits taken (the seeding code counts to 0x800)
	int Current = 0;           // +0x10 (?) the generator the next byte comes from
	HashRandom Random[32] = {  // +0x14
		{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
		{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
		{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
		{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
	};
};
