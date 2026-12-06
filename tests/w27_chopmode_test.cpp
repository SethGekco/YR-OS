// The executable's rounding (runtime/fpu.h): FPU::Set_Chop_Mode puts the
// thread in round toward zero, after which the plain operations give what
// the Chop_ helpers recover in round to nearest; FPU::Nearest gives the
// C runtime's conversions round to nearest for its lifetime; FPU::Atof
// reads text to nearest in either mode. Expected values worked by hand:
// 0.1 * 3 is 0.30000000000000004 to nearest and 0.3 (the double just
// below) chopped; 1 / 3 chops to 0x3FD5555555555555 either way.
#include "runtime/fpu.h"

#include <cfenv>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <thread>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::uint64_t Bits(double value)
{
	std::uint64_t bits = 0;
	std::memcpy(&bits, &value, sizeof bits);
	return bits;
}

// Runs opaque to the optimizer so the operations happen at run time.
double volatile Tenth = 0.1;
double volatile Three = 3.0;
double volatile One = 1.0;
double volatile Big = 1e16;
float volatile Unused = 0.0f;

struct Results
{
	double Product;
	double Sum;
	double Difference;
	double Quotient;
	float Narrowed;
};

Results Helpers()
{
	Results r{};
	r.Product = FPU::Chop_Multiply(Tenth, Three);
	r.Sum = FPU::Chop_Add(Big, One + One + One);
	r.Difference = FPU::Chop_Subtract(-Big, One + One + One);
	r.Quotient = FPU::Chop_Divide(One, Three);
	r.Narrowed = FPU::Chop_To_Float(Tenth);
	return r;
}

bool Same(Results const & a, Results const & b)
{
	return Bits(a.Product) == Bits(b.Product) && Bits(a.Sum) == Bits(b.Sum)
		&& Bits(a.Difference) == Bits(b.Difference) && Bits(a.Quotient) == Bits(b.Quotient)
		&& a.Narrowed == b.Narrowed;
}

void TestModes()
{
	Check("start: round to nearest", !FPU::Chop_Mode() && std::fegetround() == FE_TONEAREST);
	Check("nearest: 0.1 * 3 above 0.3", Tenth * Three == 0.30000000000000004);
	Results const nearest = Helpers();
	Check("nearest helpers: 0.1 * 3 chopped", nearest.Product == 0.3);
	Check("nearest helpers: 1e16 + 3 chopped", nearest.Sum == 1e16 + 2.0);
	Check("nearest helpers: -1e16 - 3 chopped", nearest.Difference == -1e16 - 2.0);
	Check("nearest helpers: 1 / 3", Bits(nearest.Quotient) == 0x3FD5555555555555ull);
	Check("nearest helpers: 0.1f below 0.1", static_cast<double>(nearest.Narrowed) < 0.1);

	std::thread([&] {
		FPU::Set_Chop_Mode();
		Check("chop: the mode set", FPU::Chop_Mode() && std::fegetround() == FE_TOWARDZERO);
		Check("chop: 0.1 * 3 plain", Tenth * Three == 0.3);
		Check("chop: 1e16 + 3 plain", Big + (One + One + One) == 1e16 + 2.0);
		Check("chop: the helpers agree", Same(Helpers(), nearest));
		{
			FPU::Nearest const guard;
			Check("guard: round to nearest", !FPU::Chop_Mode() && std::fegetround() == FE_TONEAREST);
			Check("guard: the helpers still agree", Same(Helpers(), nearest));
			char text[32];
			std::snprintf(text, sizeof text, "%f", 0.3);
			Check("guard: 0.3 printed", std::strcmp(text, "0.300000") == 0);
		}
		Check("guard gone: chop again", FPU::Chop_Mode() && std::fegetround() == FE_TOWARDZERO);
		Check("chop: atof to nearest", FPU::Atof("0.1") == 0.1 && FPU::Atof("0.3") == 0.3);
		Check("chop: atof leaves the mode", FPU::Chop_Mode() && std::fegetround() == FE_TOWARDZERO);
	}).join();
	Check("other thread: still round to nearest", !FPU::Chop_Mode() && std::fegetround() == FE_TONEAREST);
}

} // namespace

int main()
{
	(void)Unused;
	TestModes();
	if (failures == 0) {
		std::printf("w27_chopmode_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
