// BounceClass::InitializeRandom (wave 18, lower range).
//
// Expected values by hand: with the scenario's random numbers switched
// off every draw is 0, so the speed is 3 x minSpeed, the heading 0 and the
// elevation a quarter turn over 4 (45 degrees): the velocity is
// (speed / sqrt 2, 0, speed / sqrt 2). With them on, the three draws are
// taken from a copy of the generator and the throw worked out in doubles
// (the trigonometry through the game's Math::sin and Math::cos, which are
// its own approximations).
// VERIFIES 0x439690
#include "bounce/bounceclass.h"
#include "rules/rulesclass.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"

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

bool Near(float value, double expected)
{
	return std::fabs(static_cast<double>(value) - expected) < 1e-4;
}

void TestOff(ScenarioClass & scenario)
{
	scenario.Random.Disabled = true;
	BounceClass bounce;
	CoordStruct const coords{100, 200, 300};
	bounce.InitializeRandom(coords, 0.5, 99.0, 2.0, 10.0);
	double const side = 6.0 / std::sqrt(2.0); // 4.2426...
	Check("off: the velocity", Near(bounce.Velocity.X, side) && bounce.Velocity.Y == 0.0f && Near(bounce.Velocity.Z, side));
	Check("off: the parameters", bounce.Elasticity == 0.5 && bounce.Gravity == 3.0 && bounce.MaxVelocity == 0.0);
	Check("off: the position", bounce.Coords.X == 100.0f && bounce.Coords.Y == 200.0f && bounce.Coords.Z == 300.0f);
	scenario.Random.Disabled = false;
}

void TestOn(ScenarioClass & scenario)
{
	scenario.Random = Randomizer(12345u);
	Randomizer copy = scenario.Random;
	double const first = copy.RandomRanged(0, 0x7FFFFFFE) / 2147483648.0;
	double const second = copy.RandomRanged(0, 0x7FFFFFFE) / 2147483648.0;
	double const third = copy.RandomRanged(0, 0x7FFFFFFE) / 2147483648.0;
	double const speed = ((8.0 - 4.0) * first + 4.0) * 3.0;
	double const heading = second * 2.0 * 3.141592653589793;
	double const elevation = (third + 1.0) * 3.141592653589793 / 4.0;
	BounceClass bounce;
	bounce.InitializeRandom(CoordStruct{0, 0, 0}, 0.25, 0.0, 4.0, 8.0);
	Check("on: X", Near(bounce.Velocity.X, Math::cos(elevation) * Math::cos(heading) * speed));
	Check("on: Y", Near(bounce.Velocity.Y, Math::cos(elevation) * Math::sin(heading) * speed));
	Check("on: Z", Near(bounce.Velocity.Z, Math::sin(elevation) * speed));
	// The elevation is 45 to 90 degrees: Z at least the horizontal speed.
	double const horizontal = std::hypot(bounce.Velocity.X, bounce.Velocity.Y);
	Check("on: upward", bounce.Velocity.Z >= horizontal - 1e-4 && speed >= 12.0 && speed <= 24.0);
}

} // namespace

int main()
{
	static ScenarioClass scenario;
	static RulesClass rules;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	RulesClass * const savedRules = RulesClass::Instance;
	ScenarioClass::Instance = &scenario;
	RulesClass::Instance = &rules;
	TestOff(scenario);
	TestOn(scenario);
	ScenarioClass::Instance = savedScenario;
	RulesClass::Instance = savedRules;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_bouncerandom: all passed\n");
	return 0;
}
