#pragma once

#include "runtime/crtfloat.h"

#include <cstdlib>

// The x87 arithmetic the game runs on. WinMain sets the control word to
// 0x0E7F (_controlfp(0x300, 0x300) after _setdefaultprecision): results are
// rounded to 53 bits toward zero, so every +, -, *, / on doubles chops.
// A C++ compiler rounds to nearest, which differs in the last bit about
// half the time; the converted code calls these where a function's result
// depends on it (table indices, frame counts, comparisons against exact
// values). They compute the chopped result exactly from the nearest one
// (the rounding error is recovered with fma / TwoSum).
//
// None of these is a game function; Ftol replaces the compiler helper
// _ftol (0x7C5F00, ledger/library.tsv).
namespace FPU {

// a * b, a + b, a - b, a / b rounded toward zero to double.
// A GCC build has them inline (OPENYR_FPU_INLINE): in chop mode each is the
// plain operation, otherwise the emulation answers (Slow_*). Out of line,
// a 32-bit call returning a double through the x87 register costs about
// 9 ns, inline the operation about 0.5: a large game's path searches make
// millions of them a tick. Other compilers (VC6) call them as before.
#if defined(__GNUC__) && (defined(__i386__) || defined(__x86_64__))
#define OPENYR_FPU_INLINE 1
#else
#define OPENYR_FPU_INLINE 0
#endif

#if OPENYR_FPU_INLINE

// Whether the calling thread is in chop mode (Set_Chop_Mode), read cheaply:
// on 32-bit Windows from the thread's own TLS slot in its thread block (the
// TEB's TlsSlots at +0xE10; mingw's thread_local goes through
// __emutls_get_address and pthread_getspecific, slower than the operation
// itself), elsewhere from a native thread-local flag. Only the block's
// address (fs:0x18, the same for the whole life of the thread) is read by
// asm; the slot is an ordinary load, so the compiler keeps it after any
// call that may have set it (TlsSetValue).
namespace Detail {
#if defined(_WIN32) && defined(__i386__)
// The slot TlsAlloc gave (Set_Chop_Mode), plus one; 0 before.
extern unsigned long ChopSlot;
bool Chop_Here_Slow(); // TlsGetValue, for a slot past the TEB's 64
inline bool Chop_Here()
{
	unsigned long const slot = ChopSlot - 1;
	if (slot < 64) {
		void * const * block;
		__asm__("movl %%fs:0x18, %0" : "=r"(block));
		return block[0xE10 / 4 + slot] != nullptr;
	}
	return ChopSlot != 0 && Chop_Here_Slow();
}
#else
extern __thread bool ChopFlag;
inline bool Chop_Here()
{
	return ChopFlag;
}
#endif
} // namespace Detail

// The emulation (any mode; what the inline ones fall back on).
double Slow_Multiply(double a, double b);
double Slow_Add(double a, double b);
double Slow_Subtract(double a, double b);
double Slow_Divide(double a, double b);
float Slow_To_Float(double value);

inline double Chop_Multiply(double a, double b)
{
	if (Detail::Chop_Here() && !(a != a && b != b)) {
		return a * b;
	}
	return Slow_Multiply(a, b);
}

inline double Chop_Add(double a, double b)
{
	if (Detail::Chop_Here() && !(a != a && b != b)) {
		return a + b;
	}
	return Slow_Add(a, b);
}

inline double Chop_Subtract(double a, double b)
{
	if (Detail::Chop_Here() && !(a != a && b != b)) {
		return a - b;
	}
	return Slow_Subtract(a, b);
}

inline double Chop_Divide(double a, double b)
{
	if (Detail::Chop_Here() && !(a != a && b != b)) {
		return a / b;
	}
	return Slow_Divide(a, b);
}

// A double stored to a float (fst DWORD) under the same rounding.
inline float Chop_To_Float(double value)
{
	if (Detail::Chop_Here()) {
		return static_cast<float>(value);
	}
	return Slow_To_Float(value);
}

// _ftol: the value truncated to a 64-bit integer (fistp QWORD, which
// truncates under this rounding mode), of which the caller keeps the low
// 32 bits. A value outside the 64-bit range, or NaN, gives the x87's
// "indefinite" 0x8000000000000000, whose low dword is 0.
inline int Ftol(double value)
{
	if ((value < 0.0 ? -value : value) < 9223372036854775808.0) { // 2^63; false for NaN
		long long const truncated = static_cast<long long>(value);
		return static_cast<int>(static_cast<unsigned>(static_cast<unsigned long long>(truncated)));
	}
	return 0;
}

#else

double Chop_Multiply(double a, double b);
double Chop_Add(double a, double b);
double Chop_Subtract(double a, double b);
double Chop_Divide(double a, double b);

// A double stored to a float (fst DWORD) under the same rounding.
float Chop_To_Float(double value);

// _ftol: the value truncated to a 64-bit integer (fistp QWORD, which
// truncates under this rounding mode), of which the caller keeps the low
// 32 bits. A value outside the 64-bit range, or NaN, gives the x87's
// "indefinite" 0x8000000000000000, whose low dword is 0.
int Ftol(double value);

#endif

// The executable's main thread computes chopped from _cinit's first _ftol
// on (0x403DB0 loads control word 0x0E7F and nothing restores it; the
// sound thread does no float work). Set_Chop_Mode puts the calling thread
// in that rounding (FE_TOWARDZERO: the x87 and SSE control words; doubles
// are 53-bit on SSE already); there the helpers above are the plain
// operations, which then chop by themselves. The game executable sets it
// first thing (app/main.cpp); the tests keep round to nearest.
void Set_Chop_Mode();
// Whether the calling thread is in that mode.
bool Chop_Mode();

// The executable's C runtime converts float to text (printf's %f:
// $I10_OUTPUT) on integers, rounding to nearest whatever the control word
// says; the host's routines follow the rounding mode. Each such call runs
// inside one of these: round to nearest while it lives, the thread's mode
// back after. (Text to float, atof and sscanf's %f, is converted:
// runtime/crtfloat.h.)
class Nearest
{
public:
	Nearest();
	~Nearest();
	Nearest(Nearest const &) = delete;
	Nearest & operator=(Nearest const &) = delete;

private:
	int SavedRounding;
	bool SavedChop;
};

// atof (0x7C9D66) as the executable's C runtime has it (crtfloat.h).
inline double Atof(char const * text)
{
	return CRT_atof(text);
}

} // namespace FPU
