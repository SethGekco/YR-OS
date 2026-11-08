// VERIFIES 0x5980C0 (GaussianRandom::Next) and VERIFIES 0x598030
// (MapSeed_RandomRanged). The deviates are checked against a small Python
// model of the pseudocode (polar Box-Muller with the given uniforms) to
// the float precision of the game's table square root; the ranged draws
// against the same formula over the Randomizer's own sequence.
#include "mapseed/mapseedrandom.h"

#include "runtime/randomizer.h"

#include <cmath>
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

// The uniform source: a scripted sequence.
double const Script[] = {
	0.999, 0.999,  // s = 2 * 0.998^2 >= 1: rejected
	0.5, 0.5,      // s = 0: rejected
	0.75, 0.5,     // v1 = 0.5, v2 = 0: s = 0.25
	0.6, 0.9,      // v1 = 0.2, v2 = 0.8: s = 0.68
};
int Position = 0;

double Uniform()
{
	return Script[Position++];
}

// The game's square root goes through a 16,384-entry table, so the
// deviates carry about four significant digits.
bool Near(double a, double b)
{
	bool const near = std::fabs(a - b) <= 2e-4 * (std::fabs(b) + 1.0);
	if (!near) {
		std::printf("  got %.9g want %.9g\n", a, b);
	}
	return near;
}

} // namespace

int main()
{
	GaussianRandom gaussian{false, 0.0, &Uniform};

	// Model: s = 0.25, f = sqrt(-2 ln 0.25 / 0.25) = 3.330218..., first
	// deviate f * 0.5 = 1.665109..., spare f * 0 = 0.
	double const first = gaussian.Next();
	Check("rejections then the first deviate", Position == 6 && Near(first, 1.6651092223153954));
	Check("spare kept", gaussian.HasSpare && gaussian.Spare == 0.0);
	Check("spare returned", gaussian.Next() == 0.0 && !gaussian.HasSpare && Position == 6);

	// Model: s = 0.68, f = sqrt(-2 ln 0.68 / 0.68) = 1.065064...; deviates
	// 0.213012... and 0.852051... (the spare).
	double const third = gaussian.Next();
	Check("next pair", Position == 8 && Near(third, 0.21300717491698684));
	Check("next spare", gaussian.HasSpare && Near(gaussian.Spare, 0.8520286996679474));

	// Ranged draws: the same formula over a copy of the generator.
	MapSeedRandomizer = Randomizer(12345u);
	Randomizer model(12345u);
	bool agree = true;
	bool inRange = true;
	for (int i = 0; i < 200 && agree; ++i) {
		int const value = MapSeed_RandomRanged(3, 17);
		int expected;
		for (;;) {
			unsigned const draw = static_cast<unsigned>(model.Random());
			double const scaled = static_cast<double>(draw) * 15.0 * 2.3283064370807974e-10 + 3.0;
			expected = static_cast<int>(scaled);
			if (static_cast<unsigned>(expected) <= 17u) {
				break;
			}
		}
		agree = agree && value == expected;
		inRange = inRange && value >= 3 && value <= 17;
	}
	Check("ranged draws follow the formula", agree);
	Check("ranged draws stay in range", inRange);
	Check("single value range", MapSeed_RandomRanged(7, 7) == 7);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
