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

// (?) A value in [min, max] from MapSeedRandomizer (FUN_00598030): a raw
// draw scaled over the range; draws that land past `max` are repeated.
int MapSeed_RandomRanged(int min, int max);
