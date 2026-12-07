// VERIFIES 0x4CACB0 (Math::sin), VERIFIES 0x4CAD00 (Math::cos),
// VERIFIES 0x4CAD50 (Math::tan), VERIFIES 0x4CAD80 (Math::asin),
// VERIFIES 0x4CADB0 (Math::acos), VERIFIES 0x4CADE0 (Math::atan),
// VERIFIES 0x4CAE30 (Math::atan2) and VERIFIES 0x41C380 (Math::Length).
// Expected values come from a Python model of the pseudocode and
// disassembly (scaling constants, x87 chop rounding, _ftol) run over the
// tables read from the executable; the table spot values are the
// executable's own entries. Results are exact: every value is a table entry
// or one chopped operation away from it.
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"

#include <cmath>
#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, double argument, double got, double want)
{
	if (!(got == want)) {
		std::printf("FAIL %s(%.17g): got %.17g want %.17g\n", what, argument, got, want);
		++failures;
	}
}

void CheckInt(char const * what, long long got, long long want)
{
	if (got != want) {
		std::printf("FAIL %s: got %lld want %lld\n", what, got, want);
		++failures;
	}
}

struct Case
{
	double Argument;
	double Expected;
};

} // namespace

int main()
{
	// Table spot values, read from re/gamemd-spawn.exe: entry 1 of the sin
	// table, its fsin residuals at pi and 2 pi, the tan poles, the atan
	// table's first and last entries.
	Check("sin table[1]", 1.0, Math::sin(2.0 * M_PI / 8192.0 + 1e-6), 0.0007669902988709509);
	Check("sin table[4096]", M_PI, Math::sin(M_PI), 1.2246063538223773e-16);
	// 2 pi scales to 16383.9993, truncated 16383 (odd): index 8191, and the
	// half-step rounding stops at 0x1FFF, so entry 8191 (-sin of one step)
	// is read, not the fsin residual at entry 8192.
	Check("sin at 2 pi", 2 * M_PI, Math::sin(2.0 * M_PI), -0.0007669902988709509);
	Check("tan table[1024]", M_PI / 2, Math::tan(M_PI / 2.0), 1.6331778499280896e+16);
	Check("tan table[2048]", M_PI, Math::tan(M_PI), -1.2246063538223773e-16);
	Check("tan table[3072]", 1.5 * M_PI, Math::tan(1.5 * M_PI), 5443925808513024.0);
	Check("atan table[1]", 0.0245, Math::atan(0.0245), 0.024408504366874695);
	Check("atan table[4096]", 100.0, Math::atan(100.0), 1.5607948303222656);

	Case const sines[] = {
		{0.0, 0.0},
		{0.5, 0.47949373722076416},
		{1.0, 0.8415549397468567},
		{1.5707963267948966, 1.0},
		{3.141592653589793, 1.2246063538223773e-16},
		{-0.5, -0.478147029876709},
		{-0.0005, 0.0007669902988709509}, // quirk: positive for a small negative angle
		{2.0, 0.9091679453849792},
		{6.0, -0.2792562246322632},
		{7.0, 0.6572287678718567},
		{100.0, -0.5061866044998169},
		{-100.0, 0.5075089335441589},
		{1000000.0, -0.387638121843338},
	};
	for (Case const & c : sines) {
		Check("sin", c.Argument, Math::sin(c.Argument), c.Expected);
	}

	Case const cosines[] = {
		{0.0, 1.0},
		{0.5, 0.8775452375411987},
		{1.0, 0.5401714444160461},
		{1.5707963267948966, 1.2246063538223773e-16},
		{3.141592653589793, -1.0},
		{-0.5, 0.8782797455787659},
		{-0.0005, 0.9999997019767761},
		{2.0, -0.4164295494556427},
		{6.0, 0.9602165818214417},
		{-3.0, -0.9899500012397766},
		{100.0, 0.8624238967895508},
	};
	for (Case const & c : cosines) {
		Check("cos", c.Argument, Math::cos(c.Argument), c.Expected);
	}

	Case const tangents[] = {
		{0.0, 0.0},
		{0.5, 0.5444130897521973},
		{1.0, 1.552695631980896},
		{1.5, 13.846142768859863},
		{-0.5, -0.5444130897521973},
		{3.0, -0.14363595843315125},
		{-3.0, 0.14363595843315125},
		{10.0, 0.6462135314941406},
	};
	for (Case const & c : tangents) {
		Check("tan", c.Argument, Math::tan(c.Argument), c.Expected);
	}

	Case const arcsines[] = {
		{-1.0, -1.570796251296997},
		{-0.5, -0.5235987305641174},
		{0.0, 0.0},
		{0.25, 0.252680242061615},
		{0.5, 0.5235987305641174},
		{0.75, 0.8480620384216309},
		{1.0, 1.570796251296997},
		{0.1, 0.09977483004331589},
	};
	for (Case const & c : arcsines) {
		Check("asin", c.Argument, Math::asin(c.Argument), c.Expected);
	}

	// Past 1 the index leaves the table: 1.001 makes entry 4098, the gap
	// after the table (zero) in the executable; FIX AsinIndexBound
	// clamps it to the last entry.
	Check("asin past 1", 1.001, Math::asin(1.001), Fixes::Enabled ? 1.570796251296997 : 0.0);
	Check("acos past 1", 1.001, Math::acos(1.001), Fixes::Enabled ? 7.549789948768648e-08 : 1.5707963267948966);

	Case const arccosines[] = {
		{-1.0, 3.1415925780918936},
		{-0.5, 2.094395057359014},
		{0.0, 1.5707963267948966},
		{0.5, 1.0471975962307791},
		{1.0, 7.549789948768648e-08},
		{0.1, 1.4710214967515807},
	};
	for (Case const & c : arccosines) {
		Check("acos", c.Argument, Math::acos(c.Argument), c.Expected);
	}

	Case const arctangents[] = {
		{0.0, 0.0},
		{0.5, 0.45421719551086426},
		{1.0, 0.7735263109207153},
		{-1.0, -0.7735263109207153},
		{10.0, 1.470978856086731},
		{99.0, 1.5606937408447266},
		{100.0, 1.5607948303222656},
		{1000.0, 1.5707963705062866}, // past the table: pi/2 as a float
		{-250.0, -1.5707963705062866},
		{0.01, 0.0},                   // below one step
	};
	for (Case const & c : arctangents) {
		Check("atan", c.Argument, Math::atan(c.Argument), c.Expected);
	}
	// 2^31 steps: _ftol gives 0x80000000, whose magnitude stays negative;
	// the executable's address wraps to entry 0 (0); FIX AtanHugeRatio
	// gives pi/2.
	{
		double const huge = 2147483648.0 * static_cast<double>(0.024413354694843292f);
		Check("atan 2^31 steps", huge, Math::atan(huge), Fixes::Enabled ? 1.5707963705062866 : 0.0);
	}

	struct Atan2Case
	{
		double Y;
		double X;
		double Expected;
	};
	Atan2Case const arctangents2[] = {
		{0.0, 0.0, 0.0},
		{1.0, 0.0, 1.5707963705062866},
		{-1.0, 0.0, -1.5707963705062866},
		{0.0, 1.0, 0.0},
		{0.0, -1.0, 3.141592653589793},
		{1.0, 1.0, 0.7735263109207153},
		{1.0, -1.0, 2.368066342669078},
		{-1.0, -1.0, -2.368066342669078},
		{-1.0, 1.0, -0.7735263109207153},
		{3.0, 4.0, 0.6321418881416321},
		{-7.0, 2.0, -1.2918239831924438},
		{2.0, -7.0, 2.8792357464605054},
		{100.0, 0.5, 1.5707963705062866},
	};
	for (Atan2Case const & c : arctangents2) {
		Check("atan2", c.Y * 1000 + c.X, Math::atan2(c.Y, c.X), c.Expected);
	}

	// Length: sqrt through the game's table, truncated. Worked by hand:
	// sqrt(3^2 + 4^2 + 12^2) = 13 exactly; sqrt(1 + 1 + 1) = 1.732 -> 1;
	// (256, 256, 0) -> 362.03 -> 362.
	CheckInt("length 3,4,12", Math::Length(Vector3D<int>{3, 4, 12}), 13);
	CheckInt("length 1,1,1", Math::Length(Vector3D<int>{1, 1, 1}), 1);
	CheckInt("length 256,256,0", Math::Length(Vector3D<int>{256, 256, 0}), 362);
	CheckInt("length 0", Math::Length(Vector3D<int>{0, 0, 0}), 0);
	CheckInt("length negative", Math::Length(Vector3D<int>{-3, -4, 0}), 5);

	// The x87 helpers (not game functions; they decide the results above).
	// 0.1 * 3 is 0.30000000000000004 rounded to nearest and
	// 0.30000000000000000 (0x3FD3333333333333) chopped.
	Check("chop multiply", 0.1, FPU::Chop_Multiply(0.1, 3.0), 0.3);
	Check("chop divide", 1.0, FPU::Chop_Divide(1.0, 3.0), 0.3333333333333333);
	Check("chop divide 2/3", 2.0, FPU::Chop_Divide(2.0, 3.0), 0.6666666666666666);
	// 0.1 + 0.2 is 0.30000000000000004 rounded to nearest; the exact sum lies
	// below it, so chopping gives the double just under, which is 0.3.
	Check("chop add", 0.1, FPU::Chop_Add(0.1, 0.2), 0.3);
	Check("chop subtract", 1.0, FPU::Chop_Subtract(1.0, 1e-17), 0.9999999999999999);
	Check("chop to float", 0.1, FPU::Chop_To_Float(0.1), 0.099999994039535522);
	Check("chop to float negative", -0.1, FPU::Chop_To_Float(-0.1), -0.099999994039535522);
	CheckInt("ftol 2.9", FPU::Ftol(2.9), 2);
	CheckInt("ftol -2.9", FPU::Ftol(-2.9), -2);
	CheckInt("ftol 2^31", FPU::Ftol(2147483648.0), -2147483647 - 1);
	CheckInt("ftol 2^32 + 5", FPU::Ftol(4294967301.0), 5);
	CheckInt("ftol huge", FPU::Ftol(1e30), 0);
	CheckInt("ftol nan", FPU::Ftol(std::nan("")), 0);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
