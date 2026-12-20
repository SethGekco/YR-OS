#include "runtime/fpu.h"

#include <cfenv>
#include <cmath>
#include <cstdint>
#include <cstring>

#if OPENYR_FPU_INLINE && defined(_WIN32) && defined(__i386__)
#include <windows.h>
#endif

// The calling thread's chop flag (fpu.h, Detail::Chop_Here).
namespace FPU {
namespace Detail {
#if OPENYR_FPU_INLINE && defined(_WIN32) && defined(__i386__)
unsigned long ChopSlot = 0;

bool Chop_Here_Slow()
{
	return ChopSlot != 0 && ::TlsGetValue(ChopSlot - 1) != nullptr;
}
#elif OPENYR_FPU_INLINE
__thread bool ChopFlag = false;
#endif
} // namespace Detail
} // namespace FPU

namespace {

#if !OPENYR_FPU_INLINE
thread_local bool ChopFlag = false;
#endif

// Whether this thread runs round toward zero (Set_Chop_Mode).
bool Chop_On()
{
#if OPENYR_FPU_INLINE
	return FPU::Detail::Chop_Here();
#else
	return ChopFlag;
#endif
}

void Set_Chop_Flag(bool on)
{
#if OPENYR_FPU_INLINE && defined(_WIN32) && defined(__i386__)
	if (FPU::Detail::ChopSlot == 0) {
		DWORD const slot = ::TlsAlloc();
		if (slot == TLS_OUT_OF_INDEXES) {
			return;
		}
		FPU::Detail::ChopSlot = slot + 1;
	}
	::TlsSetValue(FPU::Detail::ChopSlot - 1, on ? reinterpret_cast<void *>(1) : nullptr);
#elif OPENYR_FPU_INLINE
	FPU::Detail::ChopFlag = on;
#else
	ChopFlag = on;
#endif
}

// The emulation's names: Slow_* behind the inline helpers (fpu.h), the
// helpers themselves otherwise.
#if OPENYR_FPU_INLINE
#define OPENYR_FPU_FULL(name) Slow_##name
#else
#define OPENYR_FPU_FULL(name) Chop_##name
#endif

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

// The x87's answer when both operands are NaN (fadd, fsub, fmul, fdiv and
// their reversed and popping forms alike): the one with the larger
// significand, the positive one when the two are the same, made quiet.
// SSE, and so the compiler's own arithmetic, answers the first operand.
// (A NaN and a number answer the NaN in both.)
double Larger_Nan(double a, double b)
{
	std::uint64_t bitsA;
	std::uint64_t bitsB;
	std::memcpy(&bitsA, &a, 8);
	std::memcpy(&bitsB, &b, 8);
	std::uint64_t const significand = 0x000FFFFFFFFFFFFFull;
	std::uint64_t chosen;
	if ((bitsA & significand) != (bitsB & significand)) {
		chosen = (bitsA & significand) > (bitsB & significand) ? bitsA : bitsB;
	} else {
		chosen = (bitsA >> 63) ? bitsB : bitsA;
	}
	chosen |= 0x0008000000000000ull; // quiet
	double result;
	std::memcpy(&result, &chosen, 8);
	return result;
}

} // namespace

namespace FPU {

double OPENYR_FPU_FULL(Multiply)(double a, double b)
{
	if (a != a && b != b) {
		return Larger_Nan(a, b);
	}
	double const product = a * b;
	if (Chop_On()) {
		return product;
	}
	// fma gives a*b - product exactly (no overflow or underflow assumed,
	// which holds for everything the game multiplies).
	return Toward_Zero(product, std::fma(a, b, -product));
}

double OPENYR_FPU_FULL(Add)(double a, double b)
{
	if (a != a && b != b) {
		return Larger_Nan(a, b);
	}
	double const sum = a + b;
	if (Chop_On()) {
		return sum;
	}
	if (std::isinf(sum)) {
		// Exact with an infinite operand; past the largest double, chopped
		// to it.
		return (std::isfinite(a) && std::isfinite(b)) ? std::nextafter(sum, 0.0) : sum;
	}
	// Knuth's TwoSum: the rounding error of the addition, exactly.
	double const bb = sum - a;
	double const error = (a - (sum - bb)) + (b - bb);
	return Toward_Zero(sum, error);
}

double OPENYR_FPU_FULL(Subtract)(double a, double b)
{
	if (a != a && b != b) {
		return Larger_Nan(a, b);
	}
	// a - b, not a + -b: the same for every number, but fsub answers a NaN
	// b with the NaN as it is, where negating it first flips its sign.
	double const difference = a - b;
	if (Chop_On()) {
		return difference;
	}
	if (std::isinf(difference)) {
		return (std::isfinite(a) && std::isfinite(b)) ? std::nextafter(difference, 0.0) : difference;
	}
	// TwoSum of a and -b, as Chop_Add.
	double const negated = -b;
	double const bb = difference - a;
	double const error = (a - (difference - bb)) + (negated - bb);
	return Toward_Zero(difference, error);
}

double OPENYR_FPU_FULL(Divide)(double a, double b)
{
	if (a != a && b != b) {
		return Larger_Nan(a, b);
	}
	double const quotient = a / b;
	if (Chop_On()) {
		return quotient;
	}
	if (std::isinf(quotient)) {
		// An infinite dividend or a zero divisor answers an exact
		// infinity; a finite quotient past the largest double is chopped
		// to it.
		return (std::isfinite(a) && std::isfinite(b) && b != 0.0) ? std::nextafter(quotient, 0.0) : quotient;
	}
	// remainder = a - quotient * b exactly; the true quotient is
	// quotient + remainder / b, so its sign relative to b says which way
	// the nearest rounding went.
	double const remainder = std::fma(-quotient, b, a);
	double const error = (remainder == 0.0) ? 0.0 : ((remainder < 0.0) != (b < 0.0) ? -1.0 : 1.0);
	return Toward_Zero(quotient, error);
}

float OPENYR_FPU_FULL(To_Float)(double value)
{
	float narrowed = static_cast<float>(value);
	if (Chop_On()) {
		return narrowed;
	}
	if (std::fabs(static_cast<double>(narrowed)) > std::fabs(value)) {
		narrowed = std::nextafterf(narrowed, 0.0f);
	}
	return narrowed;
}

#if !OPENYR_FPU_INLINE
int Ftol(double value)
{
	if (std::fabs(value) < 9223372036854775808.0) { // 2^63; false for NaN
		long long const truncated = static_cast<long long>(value);
		return static_cast<int>(static_cast<unsigned>(static_cast<unsigned long long>(truncated)));
	}
	return 0;
}
#endif

void Set_Chop_Mode()
{
	std::fesetround(FE_TOWARDZERO);
	Set_Chop_Flag(true);
}

bool Chop_Mode()
{
	return Chop_On();
}

Nearest::Nearest()
	: SavedRounding(std::fegetround()), SavedChop(Chop_On())
{
	std::fesetround(FE_TONEAREST);
	Set_Chop_Flag(false);
}

Nearest::~Nearest()
{
	std::fesetround(SavedRounding);
	Set_Chop_Flag(SavedChop);
}

} // namespace FPU
