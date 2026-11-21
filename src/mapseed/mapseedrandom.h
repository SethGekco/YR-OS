#pragma once

class Randomizer;

// Random numbers of the random map generator (the MapSeedClass area of the
// executable, 0x597760-0x5981B0). Both are Ghidra FUN_ functions named by
// behavior (?).

// (?) Normal deviates by the polar Box-Muller method: each round of two
// uniform draws yields two deviates, the second one kept for the next call.
// The object holds the flag, the spare and a pointer to the uniform source.
struct GaussianRandom
{
	bool HasSpare;         // +0x00
	double Spare;          // +0x08
	double (*Uniform)();   // +0x10  a value in [0, 1)

	// The next deviate (FUN_005980C0).
	double Next();
};

// (?) The generator's own Randomizer, seeded by the generator (0xABE890).
extern Randomizer MapSeedRandomizer;

// (?) A value in [0, 1] from MapSeedRandomizer: a raw draw times
// 1 / (2^32 - 1) (0x598000, a label without pseudocode; written from the
// disassembly).
double MapSeed_Uniform();

// Not a game function: the generator's in-line draws whose scale is a
// premultiplied k / (2^32 - 1) (k not a power of two, so not the same
// product as MapSeed_RandomRanged's): Ftol(draw * scale + base) (no add
// when base is 0), drawn again while above `max` (unsigned).
int MapSeed_DrawScaled(double scale, double base, unsigned max);

// Not a game function: the generator's in-line draw of an index below
// `count`: Ftol(draw * count * 2^-32) (0x7ED898, the products in that
// order), drawn again while above count - 1 (unsigned).
int MapSeed_DrawIndex(int count);

// (?) The generator's normal deviates (0xABDFB8), drawing on
// MapSeed_Uniform.
extern GaussianRandom MapSeedGaussian;

// (?) A value in [min, max] from MapSeedRandomizer (FUN_00598030): a raw
// draw scaled over the range; draws that land past `max` are repeated.
int MapSeed_RandomRanged(int min, int max);
