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

// gamemd 0x48A9D0 Ballistics::FindAngle(bool, int, int, int, double, double *) (?)
bool Ballistics::FindAngle(bool high, int speed, int distance, int height, double gravity, double * angle)
{
	if (height > 0) {
		*angle = 0x1.921d9f4d37c12p-1; // stored as two dwords
		return true;
	}
	// Quirk kept: a distance equal to 0.0 is set to 0 (it already is).
	double const d = static_cast<double>(distance);
	double const h = static_cast<double>(height);
	double const v = static_cast<double>(speed);
	// The executable's x87 order, each step chopped to 53 bits.
	double const v2 = FPU::Chop_Multiply(v, v);
	double const term = FPU::Chop_Subtract(v2, FPU::Chop_Multiply(h, gravity));
	double const d2 = FPU::Chop_Multiply(d, d);
	double const v4 = FPU::Chop_Multiply(FPU::Chop_Multiply(v2, v), v);
	double const vhg = FPU::Chop_Multiply(FPU::Chop_Multiply(v2, h), gravity);
	double const g2d2 = FPU::Chop_Multiply(FPU::Chop_Multiply(gravity, gravity), d2);
	double const discriminant = FPU::Chop_Subtract(FPU::Chop_Subtract(v4, FPU::Chop_Add(vhg, vhg)), g2d2);
	double denominator = FPU::Chop_Add(FPU::Chop_Divide(FPU::Chop_Multiply(h, h), d2), 1.0);
	denominator = FPU::Chop_Add(denominator, denominator);
	if (!(discriminant >= 0.0)) {
		return false;
	}
	if (!(denominator < 0.0 || denominator > 0.0)) {
		return false;
	}
	double const root = Math::sqrt(discriminant);
	double const numerator = high ? FPU::Chop_Subtract(term, root) : FPU::Chop_Add(root, term);
	double const cosine2 = FPU::Chop_Divide(numerator, denominator);
	if (!(cosine2 >= 0.0)) {
		return false;
	}
	*angle = Math::acos(FPU::Chop_Divide(Math::sqrt(cosine2), v));
	return true;
}

// gamemd 0x48A8D0 Ballistics::FindDirection(bool, int, int, int, double, DirStruct *) (?)
bool Ballistics::FindDirection(bool high, int speed, int distance, int height, double gravity, DirStruct * direction)
{
	// The angle is written over the gravity argument's slot; gravity was
	// read into registers first.
	double angle = 0.0;
	if (!FindAngle(high, speed, distance, height, gravity, &angle)) {
		return false;
	}
	if (!high) {
		// The success of this second call is not checked; when it fails
		// the original compares stale stack (here 0.0).
		double farther = 0.0;
		FindAngle(false, speed, distance + 1, height, gravity, &farther);
		if (!(farther >= angle)) { // fcomp: C0 on smaller or unordered
			angle = -angle;
		}
	}
	// pi / 2 (0x7E2820) and -65536 / (2 pi) (0x7E2818).
	double const quarterTurn = 0x1.921fb54442d18p+0;
	double const unitsPerRadian = -0x1.45f07af68ecefp+13;
	int const raw = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, quarterTurn), unitsPerRadian));
	direction->Raw = static_cast<unsigned short>(raw);
	direction->Padding = static_cast<unsigned short>(static_cast<unsigned>(height) >> 16);
	return true;
}

// gamemd 0x48AB20 Ballistics::FindDirection(int, int, int, double, DirStruct *) (?)
bool Ballistics::FindDirection(int speed, int distance, int height, double gravity, DirStruct * direction)
{
	// The angle is written over the gravity argument's slot.
	double angle = 0.0;
	if (!FindAngle(false, speed, distance, height, gravity, &angle)) { // 0x48A9D0
		return false;
	}
	// fcom against 0.0 (0x7E2800): C0 for below or unordered.
	if (!(angle >= 0.0)) {
		angle = FPU::Chop_Add(angle, 0x1.921fb54442d18p+2); // 2 pi, 0x7E3CC0
	}
	// pi / 2 (0x7E2820) and -65536 / (2 pi) (0x7E2818).
	double const quarterTurn = 0x1.921fb54442d18p+0;
	double const unitsPerRadian = -0x1.45f07af68ecefp+13;
	int const raw = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, quarterTurn), unitsPerRadian)); // 0x7C5F00
	// The word goes over the low half of `height`'s stack slot and the
	// whole slot is stored.
	direction->Raw = static_cast<unsigned short>(raw);
	direction->Padding = static_cast<unsigned short>(static_cast<unsigned>(height) >> 16);
	return true;
}
