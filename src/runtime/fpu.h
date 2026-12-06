#pragma once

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

// The executable's C runtime converts text to float (atof, sscanf's %f:
// __strgtold12 then _ld12tod, 0x7D9872) and float to text (printf's %f:
// $I10_OUTPUT) on integers, rounding to nearest whatever the control word
// says; the host's routines follow the rounding mode. Each such call runs
// inside one of these: round to nearest while it lives, the thread's mode
// back after.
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

// atof (0x7C9D66) as the executable's C runtime has it: round to nearest.
inline double Atof(char const * text)
{
	Nearest const nearest;
	return std::atof(text);
}

} // namespace FPU
