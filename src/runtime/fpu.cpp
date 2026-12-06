#include "runtime/fpu.h"

#include <cfenv>
#include <cmath>

namespace {

// Whether this thread runs round toward zero (Set_Chop_Mode).
thread_local bool ChopOn = false;

// Moves a nearest-rounded result one ulp toward zero when the exact
// result lies between it and zero: `error` is the exact amount by which
// the true value exceeds `rounded`.
double Toward_Zero(double rounded, double error)
{
	if ((rounded > 0.0 && error < 0.0) || (rounded < 0.0 && error > 0.0)) {
		return std::nextafter(rounded, 0.0);
	}
	return rounded;
}

} // namespace

namespace FPU {

double Chop_Multiply(double a, double b)
{
	double const product = a * b;
	if (ChopOn) {
		return product;
	}
	// fma gives a*b - product exactly (no overflow or underflow assumed,
	// which holds for everything the game multiplies).
	return Toward_Zero(product, std::fma(a, b, -product));
}

double Chop_Add(double a, double b)
{
	double const sum = a + b;
	if (ChopOn) {
		return sum;
	}
	// Knuth's TwoSum: the rounding error of the addition, exactly.
	double const bb = sum - a;
	double const error = (a - (sum - bb)) + (b - bb);
	return Toward_Zero(sum, error);
}

double Chop_Subtract(double a, double b)
{
	return Chop_Add(a, -b);
}

double Chop_Divide(double a, double b)
{
	double const quotient = a / b;
	if (ChopOn) {
		return quotient;
	}
	// remainder = a - quotient * b exactly; the true quotient is
	// quotient + remainder / b, so its sign relative to b says which way
	// the nearest rounding went.
	double const remainder = std::fma(-quotient, b, a);
	double const error = (remainder == 0.0) ? 0.0 : ((remainder < 0.0) != (b < 0.0) ? -1.0 : 1.0);
	return Toward_Zero(quotient, error);
}

float Chop_To_Float(double value)
{
	float narrowed = static_cast<float>(value);
	if (ChopOn) {
		return narrowed;
	}
	if (std::fabs(static_cast<double>(narrowed)) > std::fabs(value)) {
		narrowed = std::nextafterf(narrowed, 0.0f);
	}
	return narrowed;
}

int Ftol(double value)
{
	if (std::fabs(value) < 9223372036854775808.0) { // 2^63; false for NaN
		long long const truncated = static_cast<long long>(value);
		return static_cast<int>(static_cast<unsigned>(static_cast<unsigned long long>(truncated)));
	}
	return 0;
}

void Set_Chop_Mode()
{
	std::fesetround(FE_TOWARDZERO);
	ChopOn = true;
}

bool Chop_Mode()
{
	return ChopOn;
}

Nearest::Nearest()
	: SavedRounding(std::fegetround()), SavedChop(ChopOn)
{
	std::fesetround(FE_TONEAREST);
	ChopOn = false;
}

Nearest::~Nearest()
{
	std::fesetround(SavedRounding);
	ChopOn = SavedChop;
}

} // namespace FPU
