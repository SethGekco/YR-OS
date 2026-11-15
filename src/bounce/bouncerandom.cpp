// BounceClass::InitializeRandom (wave 18, lower range).

#include "bounce/bounceclass.h"

#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"

// gamemd 0x439690 BounceClass::InitializeRandom(CoordStruct const &, double, double, double, double) (?)
void BounceClass::InitializeRandom(CoordStruct const & coords, double elasticity, double unused, double minSpeed,
	double maxSpeed)
{
	(void)unused; // +0x14 of the arguments, not read
	Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230 +0x218
	double const fraction = 4.656612877414201e-10; // 0x7E3570, 1 / 2^31
	// The x87 under the game's control word: each step chopped to double.
	int const first = random.RandomRanged(0, 0x7FFFFFFE); // 0x65C7E0
	double const speed = FPU::Chop_Multiply(
		FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Multiply(first, fraction), FPU::Chop_Subtract(maxSpeed, minSpeed)), minSpeed),
		3.0); // 0x7E3D90
	int const second = random.RandomRanged(0, 0x7FFFFFFE);
	double const heading = FPU::Chop_Multiply(FPU::Chop_Multiply(second, fraction), 6.283185307179586); // 0x7E3CC0
	int const third = random.RandomRanged(0, 0x7FFFFFFE);
	double const elevation = FPU::Chop_Multiply(FPU::Chop_Add(FPU::Chop_Multiply(third, fraction), 1.0), 0.7853981633974483); // 0x7E1718, 0x7E3D88
	// cos(elevation) is asked for again before the second product.
	Vector3D<float> velocity;
	velocity.X = FPU::Chop_To_Float(FPU::Chop_Multiply(FPU::Chop_Multiply(Math::cos(heading), Math::cos(elevation)), speed)); // 0x4CAD00
	velocity.Y = FPU::Chop_To_Float(FPU::Chop_Multiply(FPU::Chop_Multiply(Math::sin(heading), Math::cos(elevation)), speed)); // 0x4CACB0
	velocity.Z = FPU::Chop_To_Float(FPU::Chop_Multiply(Math::sin(elevation), speed));
	Initialize(coords, elasticity, 3.0, 0.0, velocity, 0.0); // 0x4397E0
}
