// VERIFIES 0x4397E0 (BounceClass::Initialize)
// The start of a tumbling object. The stored values are checked exactly;
// the two quaternions go through the game's own square root, sine and
// cosine (approximations pinned elsewhere), so they are checked against
// hand-computed values within a thousandth, and the random axis against
// the three draws a copy of the generator gives.
#include "bounce/bounceclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"

#include <cmath>
#include <cstdio>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Near(double got, double expected)
{
	return std::fabs(got - expected) < 0.001;
}

} // namespace

int main()
{
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;

	BounceClass bounce;
	bounce.CurrentAngle = Quaternion{9.0f, 9.0f, 9.0f, 9.0f};
	bounce.AngularVelocity = Quaternion{9.0f, 9.0f, 9.0f, 9.0f};
	CoordStruct const where{1000, -2000, 300};
	Vector3D<float> const velocity{1.5f, -2.25f, 8.0f};

	// The three draws, from a copy of the generator.
	Randomizer copy = scenario.Random;
	int const first = copy.RandomRanged(-0xFFFF, 0xFFFF);
	int const second = copy.RandomRanged(-0xFFFF, 0xFFFF);
	int const third = copy.RandomRanged(-0xFFFF, 0xFFFF);
	int const fourth = copy.RandomRanged(0, 1000000);

	// Half a turn (pi) a frame: the quaternion is the axis itself, W 0.
	bounce.Initialize(where, 0.75, 1.5, 40.0, velocity, 3.14159265358979);
	Check("parameters", bounce.Elasticity == 0.75 && bounce.Gravity == 1.5 && bounce.MaxVelocity == 40.0);
	Check("position as floats", bounce.Coords.X == 1000.0f && bounce.Coords.Y == -2000.0f && bounce.Coords.Z == 300.0f);
	Check("velocity", bounce.Velocity.X == 1.5f && bounce.Velocity.Y == -2.25f && bounce.Velocity.Z == 8.0f);
	Check("the angle is the identity's", Near(bounce.CurrentAngle.X, 0.0) && Near(bounce.CurrentAngle.Y, 0.0)
		&& Near(bounce.CurrentAngle.Z, 0.0) && Near(bounce.CurrentAngle.W, 1.0));
	Check("three draws were taken", scenario.Random.RandomRanged(0, 1000000) == fourth);
	// The axis: (third, second, first), normalized.
	double const length = std::sqrt(static_cast<double>(first) * first + static_cast<double>(second) * second
		+ static_cast<double>(third) * third);
	Check("the draws make an axis", length > 0.0);
	Check("spin: X is the third draw", Near(bounce.AngularVelocity.X, third / length));
	Check("spin: Y is the second draw", Near(bounce.AngularVelocity.Y, second / length));
	Check("spin: Z is the first draw", Near(bounce.AngularVelocity.Z, first / length));
	Check("spin: half a turn has no scalar part", Near(bounce.AngularVelocity.W, 0.0));

	// No spin: the unit quaternion, whatever the axis.
	bounce.Initialize(where, 0.0, 0.0, 0.0, velocity, 0.0);
	Check("no spin", Near(bounce.AngularVelocity.X, 0.0) && Near(bounce.AngularVelocity.Y, 0.0)
		&& Near(bounce.AngularVelocity.Z, 0.0) && Near(bounce.AngularVelocity.W, 1.0));
	Check("parameters replaced", bounce.Elasticity == 0.0 && bounce.Gravity == 0.0 && bounce.MaxVelocity == 0.0);

	// A third of a turn (2 pi / 3): the axis times sin 60 degrees
	// (0.8660), W cos 60 degrees (0.5).
	Randomizer again = scenario.Random;
	int const a = again.RandomRanged(-0xFFFF, 0xFFFF);
	int const b = again.RandomRanged(-0xFFFF, 0xFFFF);
	int const c = again.RandomRanged(-0xFFFF, 0xFFFF);
	double const norm = std::sqrt(static_cast<double>(a) * a + static_cast<double>(b) * b + static_cast<double>(c) * c);
	bounce.Initialize(where, 0.0, 0.0, 0.0, velocity, 2.0943951023931953);
	Check("a third of a turn: X", Near(bounce.AngularVelocity.X, 0.8660254 * c / norm));
	Check("a third of a turn: Y", Near(bounce.AngularVelocity.Y, 0.8660254 * b / norm));
	Check("a third of a turn: Z", Near(bounce.AngularVelocity.Z, 0.8660254 * a / norm));
	Check("a third of a turn: W", Near(bounce.AngularVelocity.W, 0.5));
	Check("the angle again", Near(bounce.CurrentAngle.W, 1.0) && Near(bounce.CurrentAngle.X, 0.0));

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
