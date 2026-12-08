#include "runtime/math.h"

#include "runtime/fixes.h"
#include "runtime/fpu.h"

#include <cmath>
#include <numbers>
#include <cstring>

namespace {

// floor(sqrt(n)) for a 64-bit value, computed exactly, bit by bit.
unsigned long long Integer_Sqrt(unsigned long long n)
{
	unsigned long long result = 0;
	unsigned long long bit = 1ull << 62;
	while (bit > n) {
		bit >>= 2;
	}
	while (bit != 0) {
		if (n >= result + bit) {
			n -= result + bit;
			result = (result >> 1) + bit;
		} else {
			result >>= 1;
		}
		bit >>= 2;
	}
	return result;
}

// The table at 0x8650BC: for index i the mantissa bits of sqrt(x), where x
// is 1 + i/8192 for i < 8192 and 2 * (1 + (i - 8192)/8192) above, each
// truncated to 23 bits. Checked entry for entry against the executable's
// 16,384 words (Python model, 0 mismatches); generated here instead of copied.
struct Table
{
	unsigned Entry[16384];

	Table()
	{
		for (unsigned i = 0; i < 16384; ++i) {
			unsigned long long x = (i < 8192)
				? (1ull << 23) + i * 1024ull
				: 2ull * ((1ull << 23) + (i - 8192) * 1024ull);
			Entry[i] = static_cast<unsigned>(Integer_Sqrt(x << 23) - (1ull << 23));
		}
	}
};

// The tables are built once; the table builders below write them again.
Table & Mutable_Table()
{
	static Table table;
	return table;
}

Table const & The_Table()
{
	return Mutable_Table();
}

// The trigonometric tables at 0x84F084 (sin, 0x2800 floats), 0x859094
// (asin, 4097), 0x85D0A4 (tan, 0x1000) and 0x8610B4 (atan, 0x1001). They
// were built with the x87 in the game's rounding mode (every result stored
// to a float toward zero) and, for the sin and tan tables, with the fsin /
// fptan instructions, which reduce their argument against a 66-bit pi:
// at a multiple of the double pi they return the residual (double pi minus
// the 66-bit pi, times the multiple) instead of a function of the double.
// Everything else agrees with the C library's sin/tan/asin/atan truncated to
// float. Checked entry for entry against the executable (Python model: sin,
// asin, tan, atan each 0 mismatches); generated here instead of copied.
//
// The x87's 66-bit pi is 0xC90FDAA22168C234C * 2^-66; the double pi scaled
// the same way is 0xC90FDAA22168C0000, so the x87's exceeds it by 9036 *
// 2^-66.
double const Pi66MinusPi = 9036.0 * 0x1p-66; // 1.2246063538223773e-16

// fsin / fptan of `k` times half the double pi: the residual r of the
// argument reduction is (the double's rounding error) + k * (pi - pi66) / 2.
double Half_Pi_Residual(double angle, int k)
{
	double const halves = k * 0.5;
	// angle - halves * pi exactly (fma keeps the full product).
	double const error = std::fma(-halves, std::numbers::pi, angle);
	return error - halves * Pi66MinusPi;
}

struct TrigTables
{
	float Sin[0x2800];
	float SinGap[4] = {}; // 0x859084 .. 0x859093, zero in the data
	float Asin[4097];
	float AsinGap[3] = {}; // 0x85D098 .. 0x85D0A3, zero in the data
	float Tan[0x1000];
	float Atan[0x1001];

	TrigTables()
	{
		// The tables were matched to the executable's with the host's
		// libm rounding to nearest (Chop_To_Float does the chop).
		FPU::Nearest const nearest;
		for (int i = 0; i < 0x2800; ++i) {
			double const angle = i * (2.0 * std::numbers::pi / 8192.0);
			double value = std::sin(angle);
			if (i == 4096 || i == 8192) {
				// sin(pi) and sin(2 pi) as fsin gives them: sin(m pi + r)
				// is (-1)^m r.
				double const r = Half_Pi_Residual(angle, i / 2048);
				value = (i == 4096) ? -r : r;
			}
			Sin[i] = FPU::Chop_To_Float(value);
		}
		for (int i = 0; i <= 4096; ++i) {
			Asin[i] = FPU::Chop_To_Float(std::asin(i / 2048.0 - 1.0));
		}
		for (int i = 0; i < 0x1000; ++i) {
			double const angle = i * (std::numbers::pi / 2048.0);
			double value = std::tan(angle);
			if (i == 1024 || i == 2048 || i == 3072) {
				// tan at pi/2, pi and 3 pi/2 as fptan gives them: at an
				// odd multiple of pi/2 the value is -1/r, at pi it is r.
				double const r = Half_Pi_Residual(angle, i / 1024);
				value = (i == 2048) ? r : -1.0 / r;
			}
			Tan[i] = FPU::Chop_To_Float(value);
		}
		// The atan table's argument was accumulated in a float, x += step,
		// in the same rounding mode (the step is the constant at 0x8650B8
		// that atan divides by).
		float x = 0.0f;
		for (int i = 0; i <= 0x1000; ++i) {
			Atan[i] = FPU::Chop_To_Float(std::atan(static_cast<double>(x)));
			x = FPU::Chop_To_Float(static_cast<double>(x) + static_cast<double>(AtanStep));
		}
	}

	// The step atan divides by (0x8650B8): the executable's data, until
	// Build_Atan_Table (0x4CB360) writes it anew.
	float AtanStep = 0.024413354694843292f; // 0x8650B8
};

TrigTables & Mutable_Trig()
{
	static TrigTables tables;
	return tables;
}

TrigTables const & Trig()
{
	return Mutable_Trig();
}

// Argument scaling constants the functions multiply by: 8192 / pi as a
// float (0x8223B0 and 0x8223B4, the same value) and 2048 / pi as a double
// (0x7E8970).
double const SinScale = 2607.594482421875;   // 0x4522F983 as a float
double const TanScale = 651.8986469044033;   // 0x7E8970
float const HalfPiF = 1.5707963705062866f;    // 0x7E897C; negated at 0x7E8980

// The executable's sign and zero tests are x87 compares (fcomp, fnstsw,
// test ah): C0 answers "below", C3 "equal", and a NaN sets both
// (unordered). C++'s < and == answer false for a NaN instead.
bool X87_Below(float value, float limit)
{
	return !(value >= limit); // test ah, 0x01: below or unordered
}
bool X87_Equal(float value, float limit)
{
	return !(value < limit) && !(value > limit); // test ah, 0x40: equal or unordered
}
bool X87_Below_Or_Equal(float value, float limit)
{
	return !(value > limit); // test ah, 0x41
}

// The index logic sin and cos share: the scaled angle truncated to an
// integer, halved toward zero, kept to 13 bits plus its sign, and a
// negative result wrapped into the table. The low bit of the truncated
// value (`odd`) later rounds the index up by one. The arithmetic is the
// executable's, on 32-bit two's complement values.
int Sin_Index(int scaled)
{
	unsigned index = static_cast<unsigned>(scaled / 2) & 0x80001FFFu;
	if (static_cast<int>(index) < 0) {
		unsigned const wrapped = (index - 1) | 0xFFFFE000u;
		index = wrapped + 1;
		if (static_cast<int>(index) < 0) {
			index = wrapped + 0x2001;
		}
	}
	return static_cast<int>(index);
}

} // namespace

// gamemd 0x4CAC40 Math::sqrt(double)
double Math::sqrt(double value)
{
	// fcom against 0.0f (0x7E1748) and `test ah, 0x40` (C3): equal, or
	// unordered, answers 0.0. So zero (also -0.0) and NaN give 0.
	if (value == 0.0 || std::isnan(value)) {
		return 0.0;
	}
	if (value <= 0.0) {
		// Quirk: a negative argument is made positive (fmul by -1.0,
		// 0x7E4900, on C3 or C0), so sqrt(-16) is 4.
		value = -value;
	}

	// The game works on the single-precision bit pattern from here on:
	// fstp DWORD (0x4CAC6D) under the control word 0x0E7F chops.
	float const narrowed = FPU::Chop_To_Float(value);
	unsigned bits;
	std::memcpy(&bits, &narrowed, sizeof(bits));

	unsigned mantissa = bits & 0x7FFFFF;
	unsigned const exponent = (bits >> 23) - 0x7F; // unbiased; the sign bit is clear here
	if ((exponent & 1) != 0) {
		// An odd exponent is folded into the mantissa (x = 2 * m * 2^(e-1)),
		// so the table's upper half serves it.
		mantissa |= 0x800000;
	}
	// The exponent is halved as a signed 16-bit value with an arithmetic
	// shift, which rounds odd negative exponents down; the folded mantissa
	// bit above makes up for it.
	int const halfExponent = static_cast<short>(static_cast<short>(exponent) >> 1);

	unsigned const result = The_Table().Entry[mantissa >> 10]
		+ static_cast<unsigned>((halfExponent + 0x7F) * 0x800000);
	float out;
	std::memcpy(&out, &result, sizeof(out));
	return out;
}

// gamemd 0x4CACB0 Math::sin(double)
double Math::sin(double radians)
{
	// The angle in 1/4096 turns, truncated. Ghidra shows only the
	// truncation; the multiply before it is in the disassembly.
	int const scaled = FPU::Ftol(FPU::Chop_Multiply(radians, SinScale));
	int index = Sin_Index(scaled);
	// Quirk: the half step rounds the index up for an odd scaled value, so a
	// small negative angle (scaled -1, index 0) reads entry 1: sin(-0.0005)
	// is +0.00077.
	if ((scaled & 1) != 0 && index < 0x1FFF) {
		++index;
	}
	return Trig().Sin[index];
}

// gamemd 0x4CAD00 Math::cos(double)
double Math::cos(double radians)
{
	int const scaled = FPU::Ftol(FPU::Chop_Multiply(radians, SinScale));
	// A quarter turn (0x800 entries) ahead in the sin table, which has 0x800
	// extra entries for it; the wrap of a negative index lands in the same
	// place (the executable adds 0x2801 instead of 0x2001 + 0x800).
	int index = Sin_Index(scaled) + 0x800;
	if ((scaled & 1) != 0 && index < 0x27FF) {
		++index;
	}
	return Trig().Sin[index];
}

// gamemd 0x4CB150 Math::sinf(float) (?)
float Math::sinf(float radians)
{
	// flds 0x8223B0, fmuls the argument, _ftol: the product of two floats
	// is exact.
	int const scaled = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(radians), SinScale));
	int index = Sin_Index(scaled);
	if ((scaled & 1) != 0 && index < 0x1FFF) {
		++index;
	}
	return Trig().Sin[index];
}

// gamemd 0x4CB1A0 Math::cosf(float) (?)
float Math::cosf(float radians)
{
	// The scale at 0x8223B4 (the same value); a quarter turn on, as cos.
	int const scaled = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(radians), SinScale));
	int index = Sin_Index(scaled) + 0x800;
	if ((scaled & 1) != 0 && index < 0x27FF) {
		++index;
	}
	return Trig().Sin[index];
}

// gamemd 0x4CAD50 Math::tan(double)
double Math::tan(double radians)
{
	// The angle in 1/2048 half-turns; the table covers one full turn in 4,096
	// entries. No half-step rounding here.
	int const scaled = FPU::Ftol(FPU::Chop_Multiply(radians, TanScale));
	unsigned index = static_cast<unsigned>(scaled) & 0x80000FFFu;
	if (static_cast<int>(index) < 0) {
		unsigned const wrapped = (index - 1) | 0xFFFFF000u;
		index = wrapped + 1;
		if (static_cast<int>(index) < 0) {
			index = wrapped + 0x1001;
		}
	}
	return Trig().Tan[index];
}

namespace {

// The asin table index for `value`: (value + 1) * -2048 truncated, negated
// (the executable indexes the table backwards from its start with a
// negative scale). Outside [-1, 1] the index leaves the table unchecked.
int Asin_Index(double value)
{
	int const scaled = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Add(value, 1.0), -2048.0));
	int index = -scaled;
	if constexpr (Fixes::Enabled) {
		// FIX AsinIndexBound: the executable reads the entry an argument
		// outside [-1, 1] makes, before the table (the sin table and the
		// gap at 0x859084) or after it (the gap, then the tan table), and
		// further out wherever that lands; this clamps it to the table.
		if (index < 0) {
			index = 0;
		} else if (index > 4096) {
			index = 4096;
		}
	}
	return index;
}

// The asin table's entry at `index`, read through the start of the table
// (0x859094) as the executable reads it, whatever the index; the tables
// lie in the order of the executable's data, so a near miss reads their
// neighbours.
float Asin_Entry(int index)
{
	float const * const table = Trig().Asin;
	return table[index];
}

} // namespace

// gamemd 0x4CAD80 Math::asin(double)
double Math::asin(double value)
{
	return Asin_Entry(Asin_Index(value));
}

// gamemd 0x4CADB0 Math::acos(double)
double Math::acos(double value)
{
	// pi/2 (the double at 0x7E2820) minus the table's asin, chopped.
	return FPU::Chop_Subtract(1.5707963267948966, Asin_Entry(Asin_Index(value)));
}

namespace {

// The atan table lookup both atan functions share: the ratio over the step
// constant, truncated, its magnitude looked up (a signed compare with
// 0x1001); beyond the table it is pi/2. The magnitude of 0x80000000 (a
// ratio too large for _ftol, or not a number) stays negative and passes the
// compare: the executable's address, 0x8610B4 + 0x80000000 * 4, wraps to
// the table's start in 32 bits, so it reads entry 0 (atan 0).
float Atan_Lookup(double ratio)
{
	int const scaled = FPU::Ftol(FPU::Chop_Divide(ratio, static_cast<double>(Trig().AtanStep)));
	int const magnitude = (scaled ^ (scaled >> 31)) - (scaled >> 31);
	if (magnitude < 0) {
		if constexpr (Fixes::Enabled) {
			// FIX AtanHugeRatio: the executable reads the table's entry 0
			// (0) for the one magnitude that stays negative, a huge ratio;
			// this gives pi/2, as for every other large ratio.
			return HalfPiF;
		}
		unsigned const offset = static_cast<unsigned>(magnitude) * 4u; // 32 bits: 0x80000000 * 4 wraps to 0
		return Trig().Atan[offset / 4u];
	}
	if (magnitude < 0x1001) {
		return Trig().Atan[magnitude];
	}
	return HalfPiF;
}

} // namespace

// gamemd 0x4CADE0 Math::atan(double)
double Math::atan(double value)
{
	float const result = Atan_Lookup(value);
	// The sign test is made on the argument stored to a float (fst DWORD);
	// a NaN counts as below zero (-0 back).
	if (X87_Below(FPU::Chop_To_Float(value), 0.0f)) {
		return -result;
	}
	return result;
}

// gamemd 0x4CAE30 Math::atan2(double, double)
double Math::atan2(double y, double x)
{
	// Both arguments are stored to floats first; all tests and the ratio
	// use the float copies.
	// A NaN takes the x87's paths: x NaN as x zero (+-pi/2, or 0 when y
	// is zero or NaN too), y NaN as below zero.
	float const yf = FPU::Chop_To_Float(y);
	float const xf = FPU::Chop_To_Float(x);
	if (X87_Equal(xf, 0.0f)) {
		if (X87_Equal(yf, 0.0f)) {
			return 0.0;
		}
		return X87_Below_Or_Equal(yf, 0.0f) ? -HalfPiF : HalfPiF;
	}
	double result = Atan_Lookup(FPU::Chop_Divide(yf, xf));
	if (X87_Below(xf, 0.0f)) {
		result = FPU::Chop_Subtract(std::numbers::pi, result); // the double at 0x7E44D0
	}
	if (X87_Below(yf, 0.0f)) {
		result = -result;
	}
	return result;
}

// gamemd 0x4CB3D0 Math::atan2f(float, float) (?)
double Math::atan2f(float y, float x)
{
	// The constants: 0.0f (0x7E1748), +-pi/2 as floats (0x7E897C,
	// 0x7E8980), pi as a double (0x7E44D0).
	// NaNs as in atan2 (0x4CAE30).
	if (X87_Equal(x, 0.0f)) {
		if (X87_Equal(y, 0.0f)) {
			return 0.0;
		}
		return X87_Below_Or_Equal(y, 0.0f) ? -HalfPiF : HalfPiF;
	}
	// flds y; fdivs x; fdivs AtanStep; _ftol: Atan_Lookup's ratio.
	double result = Atan_Lookup(FPU::Chop_Divide(y, x));
	if (X87_Below(x, 0.0f)) {
		result = FPU::Chop_Subtract(std::numbers::pi, result);
	}
	if (X87_Below(y, 0.0f)) {
		result = -result;
	}
	return result;
}

// gamemd 0x41C380 Math::Length(Vector3D<int> const &) (?)
int Math::Length(Vector3D<int> const & vector)
{
	// Each component is widened to a double before squaring; the products
	// and sums are exact for coordinates below 2^26, so the rounding mode
	// does not show. Order: z, then y, then x.
	double const z = static_cast<double>(vector.Z);
	double const y = static_cast<double>(vector.Y);
	double const x = static_cast<double>(vector.X);
	return FPU::Ftol(Math::sqrt(z * z + y * y + x * x));
}

// gamemd 0x41C350 Math::Length(Vector2D<double> const &) (?)
// gamemd 0x41C430 Math::Length(Vector2D<double> const &) (?)
double Math::Length(Vector2D<double> const & vector)
{
	return Math::sqrt(FPU::Chop_Add(FPU::Chop_Multiply(vector.X, vector.X), FPU::Chop_Multiply(vector.Y, vector.Y)));
}

// gamemd 0x41C3C0 Math::Length(Vector3D<double> const &) (?)
double Math::Length(Vector3D<double> const & vector)
{
	double const xy = FPU::Chop_Add(FPU::Chop_Multiply(vector.X, vector.X), FPU::Chop_Multiply(vector.Y, vector.Y));
	return Math::sqrt(FPU::Chop_Add(xy, FPU::Chop_Multiply(vector.Z, vector.Z)));
}

// gamemd 0x43A130 Math::Length(Vector3D<float> const &) (?)
double Math::Length(Vector3D<float> const & vector)
{
	// The floats are loaded onto the x87 stack and squared there.
	double const x = vector.X;
	double const y = vector.Y;
	double const z = vector.Z;
	double const xy = FPU::Chop_Add(FPU::Chop_Multiply(x, x), FPU::Chop_Multiply(y, y));
	return Math::sqrt(FPU::Chop_Add(xy, FPU::Chop_Multiply(z, z)));
}

// gamemd 0x41C460 Math::MakeNonZero(Vector2D<double> &) (?)
void Math::MakeNonZero(Vector2D<double> & vector)
{
	// Each component compared with the double 0.0 at 0x7E2800 (C3 tested:
	// equal, or not a number).
	if (!(vector.X < 0.0 || vector.X > 0.0) && !(vector.Y < 0.0 || vector.Y > 0.0)) {
		vector.X = 100.0; // the dwords 0 and 0x40590000
	}
}

// gamemd 0x41C3F0 Math::MakeNonZero(Vector3D<double> &) (?)
void Math::MakeNonZero(Vector3D<double> & vector)
{
	if (!(vector.X < 0.0 || vector.X > 0.0) && !(vector.Y < 0.0 || vector.Y > 0.0)
		&& !(vector.Z < 0.0 || vector.Z > 0.0)) {
		vector.X = 100.0;
	}
}

// gamemd 0x43A0D0 Math::Scale(Vector3D<float> &, float) (?)
void Math::Scale(Vector3D<float> & vector, float factor)
{
	vector.X = FPU::Chop_To_Float(FPU::Chop_Multiply(factor, vector.X));
	vector.Y = FPU::Chop_To_Float(FPU::Chop_Multiply(factor, vector.Y));
	vector.Z = FPU::Chop_To_Float(FPU::Chop_Multiply(factor, vector.Z));
}

// gamemd 0x43A100 Math::Add(Vector3D<float> &, Vector3D<float> const &) (?)
void Math::Add(Vector3D<float> & vector, Vector3D<float> const & other)
{
	vector.X = FPU::Chop_To_Float(FPU::Chop_Add(other.X, vector.X));
	vector.Y = FPU::Chop_To_Float(FPU::Chop_Add(other.Y, vector.Y));
	vector.Z = FPU::Chop_To_Float(FPU::Chop_Add(other.Z, vector.Z));
}

// gamemd 0x4CB060 Math::sqrtf(float) (?)
float Math::sqrtf(float value)
{
	return static_cast<float>(Math::sqrt(value)); // 0x4CAC40's steps in line
}

// gamemd 0x4CB260 Math::asinf(float) (?)
float Math::asinf(float value)
{
	return Asin_Entry(Asin_Index(value)); // 0x859094 read backwards
}

// gamemd 0x4CB290 Math::acosf(float) (?)
double Math::acosf(float value)
{
	return FPU::Chop_Subtract(1.5707963267948966, Asin_Entry(Asin_Index(value))); // 0x7E2820
}

// gamemd 0x4CB320 Math::tanf(float) (?)
float Math::tanf(float radians)
{
	return static_cast<float>(Math::tan(radians)); // 0x4CAD50's steps in line; the table's float
}

// gamemd 0x4CB480 Math::atanf(float) (?)
float Math::atanf(float value)
{
	float const result = Atan_Lookup(value); // 0x8650B8, 0x8610B4, 0x7E897C
	if (X87_Below(value, 0.0f)) { // fcomp 0.0f (0x7E1748), C0: a NaN too
		return -result;
	}
	return result;
}

// gamemd 0x4CAF20 Math::Build_Sqrt_Table() (?)
void Math::Build_Sqrt_Table()
{
	Table & table = Mutable_Table(); // 0x8650BC
	for (unsigned i = 0; i < 0x2000; ++i) {
		unsigned const lowBits = (i | 0xFE000u) << 10; // 1 + i / 8192
		float low;
		std::memcpy(&low, &lowBits, sizeof(low));
		float const lowRoot = static_cast<float>(Math::sqrt(low)); // in line
		unsigned lowRootBits;
		std::memcpy(&lowRootBits, &lowRoot, sizeof(lowRootBits));
		table.Entry[i] = lowRootBits & 0x7FFFFF;
		unsigned const highBits = (i | 0x100000u) << 10; // 2 (1 + i / 8192)
		float high;
		std::memcpy(&high, &highBits, sizeof(high));
		float const highRoot = static_cast<float>(Math::sqrt(high));
		unsigned highRootBits;
		std::memcpy(&highRootBits, &highRoot, sizeof(highRootBits));
		table.Entry[0x2000 + i] = highRootBits & 0x7FFFFF;
	}
}

// gamemd 0x4CB0E0 Math::Build_Sin_Table() (?)
void Math::Build_Sin_Table()
{
	TrigTables & tables = Mutable_Trig(); // 0x84F084
	for (int i = 0; i < 0x2801; ++i) {
		// fild, fmul by 2 pi / 8192 (0x7E8988), fmul by 8192 / pi as a
		// float (0x8223B0), _ftol.
		int const scaled = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(i, 0.0007669903939428206), SinScale));
		int index = Sin_Index(scaled);
		if ((scaled & 1) != 0 && index < 0x1FFF) {
			++index;
		}
		float const value = tables.Sin[index];
		if (i < 0x2800) {
			tables.Sin[i] = value;
		} else {
			tables.SinGap[0] = value; // the word after the table (0x859084)
		}
	}
}

// gamemd 0x4CB200 Math::Build_Asin_Table() (?)
void Math::Build_Asin_Table()
{
	TrigTables & tables = Mutable_Trig(); // 0x859094
	for (int i = 0; i < 0x1001; ++i) {
		// fild, fmul by 1/2048 (0x7E8990), fsub 1.0 (0x7E1718), then
		// asinf's fadds 1.0f and fmuls -2048.0f, _ftol; the table read
		// backwards from its start.
		double const value = FPU::Chop_Subtract(FPU::Chop_Multiply(i, 0.00048828125), 1.0);
		int const scaled = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Add(value, 1.0), -2048.0));
		tables.Asin[i] = tables.Asin[-scaled];
	}
}

// gamemd 0x4CB2C0 Math::Build_Tan_Table() (?)
void Math::Build_Tan_Table()
{
	TrigTables & tables = Mutable_Trig(); // 0x85D0A4
	for (int i = 0; i < 0x1000; ++i) {
		// fild, fmul by pi / 2048 (0x7E8998), fmul by 2048 / pi
		// (0x7E8970), _ftol; tan's index logic.
		int const scaled = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(i, 0.0015339807878856412), TanScale));
		unsigned index = static_cast<unsigned>(scaled) & 0x80000FFFu;
		if (static_cast<int>(index) < 0) {
			unsigned const wrapped = (index - 1) | 0xFFFFF000u;
			index = wrapped + 1;
			if (static_cast<int>(index) < 0) {
				index = wrapped + 0x1001;
			}
		}
		tables.Tan[i] = tables.Tan[index];
	}
}

// gamemd 0x4CB360 Math::Build_Atan_Table() (?)
void Math::Build_Atan_Table()
{
	TrigTables & tables = Mutable_Trig(); // 0x8610B4
	// The step: the float at 0x85E088 times 1/4096 (0x7E89A0), stored at
	// 0x8650B8, where both atan functions read it. Quirk kept: 0x85E088 is
	// no constant of its own but the tan table's entry 1017 (tan of
	// 1017 pi / 2048 as a float, 93.124794), so the step becomes
	// 0.022735545 instead of the executable's 0.024413355, and every atan
	// lookup after divides by it.
	tables.AtanStep = FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(tables.Tan[1017]), 0x1p-12));
	double const step = static_cast<double>(tables.AtanStep);
	// The argument stays on the x87 stack (53 bits, chopped) from 0.0
	// (0x7E1748), the step added after each entry.
	double x = 0.0;
	for (int i = 0; i < 0x1001; ++i) {
		// atan's lookup in line: the ratio over the step truncated, its
		// magnitude (a signed compare with 0x1001), pi/2 (0x7E897C)
		// beyond the table, negated for a negative argument (never).
		int const scaled = FPU::Ftol(FPU::Chop_Divide(x, step));
		int const magnitude = (scaled ^ (scaled >> 31)) - (scaled >> 31);
		float value = magnitude < 0x1001 ? tables.Atan[magnitude] : HalfPiF;
		if (x < 0.0) {
			value = -value;
		}
		tables.Atan[i] = value;
		x = FPU::Chop_Add(x, step);
	}
	// Modelling: the executable returns with the float from 0x85E088 left
	// on the x87 stack (one register more in use); nothing reads it.
}

float Math::Atan_Step()
{
	return Trig().AtanStep;
}

float Math::Sin_Table_Gap()
{
	return Trig().SinGap[0];
}
