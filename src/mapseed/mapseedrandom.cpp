#include "mapseed/mapseedrandom.h"

#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"

#include <cmath>

Randomizer MapSeedRandomizer(0u);

// gamemd 0x5980C0 GaussianRandom::Next() (?)
double GaussianRandom::Next()
{
	if (HasSpare) {
		HasSpare = false;
		return Spare;
	}
	double v1;
	double v2;
	double s;
	do {
		// 2u - 1: the doubling is exact, the subtraction chops.
		double u = Uniform();
		v1 = FPU::Chop_Subtract(u + u, 1.0);
		u = Uniform();
		v2 = FPU::Chop_Subtract(u + u, 1.0);
		s = FPU::Chop_Add(FPU::Chop_Multiply(v2, v2), FPU::Chop_Multiply(v1, v1));
		// Retry unless s < 1 (a NaN retries), and when s is exactly 0.
	} while (!(s < 1.0) || s == 0.0);
	// fyl2x: ln(s) through log2 and ln 2; the C library's log stands in
	// (the square root below has float precision, which swallows a last-bit
	// difference). Then sqrt(-2 ln(s) / s) through the game's table root.
	double const logarithm = std::log(s);
	double const factor = Math::sqrt(FPU::Chop_Divide(FPU::Chop_Subtract(-logarithm, logarithm), s));
	HasSpare = true;
	Spare = FPU::Chop_Multiply(factor, v2);
	return FPU::Chop_Multiply(factor, v1);
}

// gamemd 0x598030 MapSeed_RandomRanged(int, int) (?)
int MapSeed_RandomRanged(int min, int max)
{
	// Both ends are loaded as unsigned 64-bit integers (the high dword is
	// zero), so a negative minimum counts as a large positive one.
	double const range = static_cast<double>(static_cast<unsigned>(max - min + 1));
	double const base = static_cast<double>(static_cast<unsigned>(min));
	// 1 / (2^32 - 1), the double at 0x7ED898.
	static double const Scale = 2.3283064370807974e-10;
	int value;
	do {
		double const draw = static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random()));
		value = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Multiply(draw, range), Scale), base));
		// An unsigned compare: a negative result also counts as past max.
	} while (static_cast<unsigned>(value) > static_cast<unsigned>(max));
	return value;
}
