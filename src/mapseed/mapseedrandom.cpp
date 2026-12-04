#include "mapseed/mapseedrandom.h"

#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"

#include <cmath>

// gamemd 0x58B770 MapSeedRandomizer initializer (?)
Randomizer MapSeedRandomizer(0u);

// fildll of the raw draw (a zero high dword), fmull 0x7ED898.
// gamemd 0x598000 MapSeed_Uniform() (?)
double MapSeed_Uniform()
{
	double const draw = static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())); // 0xABE890; 0x65C780
	return FPU::Chop_Multiply(draw, 2.3283064370807974e-10); // 0x7ED898
}

// The stores of the initializer at 0x58B780 (its values also in
// src/game/initialvalues.h): no spare, the uniform source 0x598000.
GaussianRandom MapSeedGaussian{false, 0.0, &MapSeed_Uniform}; // 0xABDFB8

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

// gamemd 0x598160 MapSeed_Gaussian(double, double) (?)
double MapSeed_Gaussian(double mean, double spread)
{
	return FPU::Chop_Add(FPU::Chop_Multiply(MapSeedGaussian.Next(), spread), mean); // 0xABDFB8, 0x5980C0
}

// gamemd 0x598180 MapSeed_Gaussian_Within(double, double, double, double) (?)
double MapSeed_Gaussian_Within(double mean, double spread, double low, double high)
{
	if (high < FPU::Chop_Subtract(mean, spread) || FPU::Chop_Add(mean, spread) < low) {
		spread = FPU::Chop_Multiply(FPU::Chop_Subtract(high, low), 0.5);
		mean = FPU::Chop_Add(spread, low);
	}
	double value;
	do {
		do {
			value = FPU::Chop_Add(FPU::Chop_Multiply(MapSeedGaussian.Next(), spread), mean); // 0xABDFB8, 0x5980C0
		} while (value < low);
	} while (high < value);
	return value;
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

int MapSeed_DrawScaled(double scale, double base, unsigned max)
{
	int value;
	do {
		double const draw = static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())); // 0x65C780
		double product = FPU::Chop_Multiply(draw, scale);
		if (base != 0.0) {
			product = FPU::Chop_Add(product, base);
		}
		value = FPU::Ftol(product); // 0x7C5F00
	} while (static_cast<unsigned>(value) > max);
	return value;
}

int MapSeed_DrawIndex(int count)
{
	int value;
	do {
		double const draw = static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())); // 0x65C780
		double const product = FPU::Chop_Multiply(FPU::Chop_Multiply(draw, static_cast<double>(static_cast<unsigned>(count))),
			2.3283064370807974e-10); // 0x7ED898
		value = FPU::Ftol(product); // 0x7C5F00
	} while (static_cast<unsigned>(value) > static_cast<unsigned>(count - 1));
	return value;
}
