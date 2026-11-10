#include "trajectory/ballistics.h"

#include "runtime/fpu.h"
#include "runtime/math.h"

// gamemd 0x48AB90 Ballistics::SpeedForRange(int, double) (?)
int Ballistics::SpeedForRange(int range, double gravity)
{
	// `range` in ECX, the double on the stack; 1.2 is the double at
	// 0x7E5190.
	double const product = FPU::Chop_Multiply(FPU::Chop_Multiply(static_cast<double>(range), gravity), 1.2);
	return FPU::Ftol(Math::sqrt(product));
}

// gamemd 0x48ABC0 Ballistics::CanReach(int, int, int, double) (?)
bool Ballistics::CanReach(int speed, int distance, int height, double gravity)
{
	// `speed` in ECX, `distance` in EDX, `height` and the double on the
	// stack. Converted from the disassembly; each comparison is written
	// with the sense the x87 flags give it (an unordered compare counts as
	// "below" and as "equal" there).
	double const v = static_cast<double>(speed);
	double d = static_cast<double>(distance);
	if (d == 0.0) {
		d = 0.001; // the double at 0x7E3818
	}
	double const h = static_cast<double>(height);
	double const v2 = FPU::Chop_Multiply(v, v);
	double const d2 = FPU::Chop_Multiply(d, d);
	// v^4 - 2 v^2 h g - g^2 d^2, in the executable's order.
	double const v4 = FPU::Chop_Multiply(v, FPU::Chop_Multiply(v2, v));
	double const vhg = FPU::Chop_Multiply(FPU::Chop_Multiply(v2, h), gravity);
	double const g2d2 = FPU::Chop_Multiply(FPU::Chop_Multiply(gravity, gravity), d2);
	double const discriminant = FPU::Chop_Subtract(FPU::Chop_Subtract(v4, FPU::Chop_Add(vhg, vhg)), g2d2);
	if (!(discriminant >= 0.0)) {
		return false;
	}
	double denominator = FPU::Chop_Add(FPU::Chop_Divide(FPU::Chop_Multiply(h, h), d2), 1.0);
	denominator = FPU::Chop_Add(denominator, denominator);
	if (!(denominator < 0.0 || denominator > 0.0)) {
		return false;
	}
	double const term = FPU::Chop_Subtract(v2, FPU::Chop_Multiply(h, gravity));
	double const larger = FPU::Chop_Divide(FPU::Chop_Add(Math::sqrt(discriminant), term), denominator);
	if (!(larger >= 0.0)) {
		// The other root; the square root is taken a second time.
		double const smaller = FPU::Chop_Divide(FPU::Chop_Subtract(term, Math::sqrt(discriminant)), denominator);
		if (!(smaller >= 0.0)) {
			return false;
		}
	}
	return true;
}
