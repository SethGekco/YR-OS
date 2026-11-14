#pragma once

// Not game functions: the x87 arithmetic the bullet code repeats inline,
// shared by the files of src/bullet.

#include "core/basicstructures.h"
#include "runtime/fpu.h"
#include "runtime/math.h"

namespace BulletMath {

// The squares of the three numbers summed as the executable does it:
// first * first + second * second, then + third * third, chopped.
inline double SumOfSquares(double first, double second, double third)
{
	return FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(first, first), FPU::Chop_Multiply(second, second)),
		FPU::Chop_Multiply(third, third));
}

// A velocity of all zeros becomes (100, 0, 0), and the whole is scaled by
// `numerator` over its length. The comparisons are the x87's "equal" test
// (C3), which an unordered operand also passes.
inline void Rescale(Vector3D<double> & velocity, double numerator)
{
	auto const isZero = [](double value) { return !(value < 0.0) && !(value > 0.0); };
	if (isZero(velocity.X) && isZero(velocity.Y) && isZero(velocity.Z)) {
		velocity.X = 100.0; // the dwords 0, 0x40590000
	}
	double const length = Math::sqrt(SumOfSquares(velocity.Z, velocity.Y, velocity.X));
	double const factor = FPU::Chop_Divide(numerator, length);
	velocity.X = FPU::Chop_Multiply(factor, velocity.X);
	velocity.Y = FPU::Chop_Multiply(factor, velocity.Y);
	velocity.Z = FPU::Chop_Multiply(factor, velocity.Z);
}

// `vector` added to `sum` component by component (each sum chopped);
// answers `sum` (the executable's `this`, in EAX).
// gamemd 0x46B960 Vector3D<double>::operator+=(Vector3D<double> const &) (?)
inline Vector3D<double> & Add(Vector3D<double> & sum, Vector3D<double> const & vector)
{
	sum.X = FPU::Chop_Add(vector.X, sum.X);
	sum.Y = FPU::Chop_Add(vector.Y, sum.Y);
	sum.Z = FPU::Chop_Add(vector.Z, sum.Z);
	return sum;
}

// The truncated length of an integer difference, the operands summed in
// the given order (as SumOfSquares).
inline int Distance(int first, int second, int third)
{
	return FPU::Ftol(Math::sqrt(SumOfSquares(static_cast<double>(first), static_cast<double>(second),
		static_cast<double>(third))));
}

} // namespace BulletMath
