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
	GaussianRandom() = default;
	// (?) No spare, the uniform source given (no caller: the generator's
	// resets and the initializer 0x58B780 store the fields in line).
	// gamemd 0x5980A0 GaussianRandom::GaussianRandom(double (*)()) (?)
	explicit constexpr GaussianRandom(double (*uniform)()) : HasSpare(false), Spare(0.0), Uniform(uniform) {}
	// Not a game function: the three fields as given.
	constexpr GaussianRandom(bool hasSpare, double spare, double (*uniform)()) : HasSpare(hasSpare), Spare(spare), Uniform(uniform) {}

	bool HasSpare;         // +0x00
	double Spare;          // +0x08
	double (*Uniform)();   // +0x10  a value in [0, 1)

	// The next deviate (FUN_005980C0).
	double Next();
};

// (?) The generator's own Randomizer, seeded by the generator (0xABE890).
extern Randomizer MapSeedRandomizer;

// (?) A value in [0, 1] from MapSeedRandomizer: a raw draw times
// 1 / (2^32 - 1). Named by behavior.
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

// (?) A deviate of MapSeedGaussian times `spread` plus `mean` (0x598160;
// no caller: the generator multiplies and adds in line, as here, in the
// game's chopping rounding).
double MapSeed_Gaussian(double mean, double spread);

// (?) A deviate of MapSeedGaussian times `spread` plus `mean`, drawn again
// until it lies within `low` .. `high` (below `low` first, then above
// `high`); when `mean` - `spread` is above `high` or `mean` + `spread`
// below `low`, the spread becomes half the range and the mean its middle
// (0x598180; no caller: the generator's passes draw in line). Named by
// behavior.
double MapSeed_Gaussian_Within(double mean, double spread, double low, double high);

// (?) A value in [min, max] from MapSeedRandomizer (FUN_00598030): a raw
// draw scaled over the range; draws that land past `max` are repeated.
int MapSeed_RandomRanged(int min, int max);
