#include "tactical/screendirection.h"

#include "runtime/fpu.h"
#include "runtime/math.h"

// gamemd 0x75F230 ScreenDirection8(Point2D const *, Point2D const *) (?)
int ScreenDirection8(Point2D const * from, Point2D const * to)
{
	int const dx = to->X - from->X;
	int const dy = from->Y - to->Y;
	double const angle = 0.39269908169872414; // 0x3FD921FB54442D18, pi / 8
	double const t = FPU::Chop_Divide(Math::sin(angle), Math::cos(angle)); // 0x4CACB0 / 0x4CAD00; fdivr
	if (dx == 0) {
		return dy > 0 ? 0 : 4;
	}
	double const slope = FPU::Chop_Divide(static_cast<double>(dy), static_cast<double>(dx)); // fild / fidiv
	if (slope < FPU::Chop_Divide(1.0, t)) { // 1.0 at 0x7E1718
		if (slope >= t) {
			return dx > 0 ? 1 : 5;
		}
		if (slope >= -t) {
			return dx > 0 ? 2 : 6;
		}
		if (slope >= FPU::Chop_Divide(-1.0, t)) { // -1.0 at 0x7E4900
			return dx > 0 ? 3 : 7;
		}
	}
	return dy > 0 ? 0 : 4;
}
