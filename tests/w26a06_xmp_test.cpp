// The rest of the big-number library (wave 26, w26a06): XMP's routines from
// 0x5C61F0 to 0x5C8E40 in address order. Expected values by hand from the
// disassembly; the products, quotients, inverses, quotient estimates and
// the two primality tests (with their quirks) from a small Python model of
// the disassembly (/tmp/w26a06_py/model.py, not kept).
// VERIFIES 0x5C61F0
// VERIFIES 0x5C63F0
// VERIFIES 0x5C6500
// VERIFIES 0x5C6550
// VERIFIES 0x5C6590
// VERIFIES 0x5C65B0
// VERIFIES 0x5C65D0
// VERIFIES 0x5C65F0
// VERIFIES 0x5C6620
// VERIFIES 0x5C68E0
// VERIFIES 0x5C6920
// VERIFIES 0x5C69A0
// VERIFIES 0x5C69E0
// VERIFIES 0x5C6A30
// VERIFIES 0x5C6AA0
// VERIFIES 0x5C6B00
// VERIFIES 0x5C6B60
// VERIFIES 0x5C6BC0
// VERIFIES 0x5C6D90
// VERIFIES 0x5C6DD0
// VERIFIES 0x5C6FE0
// VERIFIES 0x5C71E0
// VERIFIES 0x5C7310
// VERIFIES 0x5C7520
// VERIFIES 0x5C7690
// VERIFIES 0x5C7740
// VERIFIES 0x5C7BA0
// VERIFIES 0x5C7E00
// VERIFIES 0x5C83C0
// VERIFIES 0x5C8470
// VERIFIES 0x5C8870
// VERIFIES 0x5C8890
// VERIFIES 0x5C88B0
// VERIFIES 0x5C8930
// VERIFIES 0x5C8980
// VERIFIES 0x5C8AB0
// VERIFIES 0x5C8DD0
// VERIFIES 0x5C8E40
#include "runtime/straw.h"
#include "runtime/xmp.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

using Two = unsigned int[2];

bool Same(unsigned int const * number, unsigned int low, unsigned int high)
{
	return number[0] == low && number[1] == high;
}

// A straw handing out (i * 37 + 11) & 0xFF, or the bytes given, and
// recording the lengths asked for.
struct FakeStraw : Straw
{
	int Get(void * buffer, int length) override
	{
		Asked.push_back(length);
		unsigned char * out = static_cast<unsigned char *>(buffer);
		for (int i = 0; i < length; ++i) {
			out[i] = Given.empty() ? static_cast<unsigned char>((At * 37 + 11) & 0xFF) : Given[At % Given.size()];
			++At;
		}
		return length;
	}
	std::vector<unsigned char> Given;
	std::size_t At = 0;
	std::vector<int> Asked;
};

void TestSmall()
{
	unsigned int five[2] = {5, 0};
	unsigned int high[2] = {5, 1};
	Check("EqualsValue: 5", XMP::EqualsValue(five, 5, 2));
	Check("EqualsValue: a dword above", !XMP::EqualsValue(high, 5, 2));
	Check("EqualsValue: another value", !XMP::EqualsValue(five, 4, 2));

	unsigned int number[2] = {0x01020304u, 0x05060708u};
	unsigned char out[12];
	std::memset(out, 0xAA, sizeof(out));
	unsigned char const wide[10] = {0, 0, 5, 6, 7, 8, 1, 2, 3, 4};
	Check("EncodeBytes: answers the size", XMP::EncodeBytes(out, 10, number, 2) == 10);
	Check("EncodeBytes: zero fill, most significant first", std::memcmp(out, wide, 10) == 0 && out[10] == 0xAA);
	unsigned int negative[2] = {0x01020304u, 0xFFFFFFFEu};
	unsigned char const signedOut[9] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFE, 1, 2, 3, 4};
	XMP::EncodeBytes(out, 9, negative, 2);
	Check("EncodeBytes: sign fill", std::memcmp(out, signedOut, 9) == 0);

	unsigned int decoded[2] = {0x11111111u, 0x11111111u};
	unsigned char const text[3] = {0x80, 0x01, 0x02};
	XMP::DecodeSigned(decoded, text, 2, 1);
	Check("DecodeSigned: sign-extended", decoded[0] == 0xFFFF8001u && decoded[1] == 0x11111111u);
	XMP::DecodeSigned(decoded, text + 1, 2, 2);
	Check("DecodeSigned: positive", Same(decoded, 0x0102u, 0));
	XMP::DecodeSigned(decoded, text, 0, 2);
	Check("DecodeSigned: no length, the first byte's sign", Same(decoded, 0xFFFFFFFFu, 0xFFFFFFFFu));
	XMP::DecodeUnsigned(decoded, text, 2, 1);
	Check("DecodeUnsigned", decoded[0] == 0x00008001u);

	unsigned int three[3] = {1, 0, 0};
	Check("Significant: 1", XMP::Significant(three, 3) == 1);
	three[0] = 0;
	Check("Significant: zero", XMP::Significant(three, 3) == 0);
	three[2] = 7;
	Check("Significant: the top", XMP::Significant(three, 3) == 3);

	unsigned int carry[3] = {0xFFFFFFFFu, 0xFFFFFFFFu, 5};
	XMP::Increment(carry, 3);
	Check("Increment: the carry runs up", carry[0] == 0 && carry[1] == 0 && carry[2] == 6);
	XMP::Decrement(carry, 3);
	Check("Decrement: the borrow runs up", carry[0] == 0xFFFFFFFFu && carry[1] == 0xFFFFFFFFu && carry[2] == 5);
	XMP::Increment(carry, 2);
	Check("Increment: the carry lost past the precision", carry[0] == 0 && carry[1] == 0 && carry[2] == 5);

	unsigned int one[2] = {1, 0};
	XMP::Negate(one, 2);
	Check("Negate: -1", Same(one, 0xFFFFFFFFu, 0xFFFFFFFFu));
	unsigned int minusFive[2] = {0xFFFFFFFBu, 0xFFFFFFFFu};
	XMP::Absolute(minusFive, 2);
	Check("Absolute: -5", Same(minusFive, 5, 0));
	XMP::Absolute(minusFive, 2);
	Check("Absolute: 5 kept", Same(minusFive, 5, 0));

	unsigned int rotate[2] = {0x80000001u, 0x80000000u};
	Check("RotateLeft: the top bit out", XMP::RotateLeft(rotate, true, 2));
	Check("RotateLeft: the carry in", Same(rotate, 3, 1));
	Check("RotateLeft: precision 0 answers the carry", XMP::RotateLeft(rotate, true, 0) && Same(rotate, 3, 1));

	unsigned int flip[1] = {0x0F0F0F0Fu};
	XMP::Complement(flip, 1);
	Check("Complement", flip[0] == 0xF0F0F0F0u);
	XMP::Complement(flip, 0);
	Check("Complement: precision 0", flip[0] == 0xF0F0F0F0u);

	unsigned int bytes[2] = {0x00030201u, 0x01010101u};
	Check("NonZeroBytes: up to a zero byte", XMP::NonZeroBytes(bytes, 2) == 3);
	bytes[0] = 0x01010101u;
	Check("NonZeroBytes: all", XMP::NonZeroBytes(bytes, 2) == 8);

	unsigned int a[2] = {1, 2};
	unsigned int b[2] = {5, 1};
	unsigned int c[2] = {0, 2};
	Check("Compare: above", XMP::Compare(a, b, 2) == 1);
	Check("Compare: equal", XMP::Compare(a, a, 2) == 0);
	Check("Compare: below", XMP::Compare(c, a, 2) == -1);
}

void TestArithmetic()
{
	unsigned int all[2] = {0xFFFFFFFFu, 0xFFFFFFFFu};
	unsigned int one[2] = {1, 0};
	Two sum;
	Check("Add: the carry out", XMP::Add(sum, all, one, false, 2) && Same(sum, 0, 0));
	unsigned int x[2] = {1, 2};
	unsigned int y[2] = {3, 4};
	Check("Add: the carry in", !XMP::Add(sum, x, y, true, 2) && Same(sum, 5, 6));
	Check("Add: precision 0 answers the carry", XMP::Add(sum, x, y, true, 0));
	unsigned int low[2] = {0xFFFFFFFFu, 7};
	Check("AddValue", !XMP::AddValue(sum, low, 1, false, 2) && Same(sum, 0, 8));

	unsigned int big[2] = {0, 1};
	Two difference;
	Check("Subtract: the borrow up", !XMP::Subtract(difference, big, one, false, 2)
		&& Same(difference, 0xFFFFFFFFu, 0));
	unsigned int zero[2] = {0, 0};
	Check("Subtract: below zero", XMP::Subtract(difference, zero, one, false, 2)
		&& Same(difference, 0xFFFFFFFFu, 0xFFFFFFFFu));
	unsigned int fiveTwo[2] = {5, 0};
	unsigned int two[2] = {2, 0};
	Check("Subtract: the borrow in", !XMP::Subtract(difference, fiveTwo, two, true, 2) && Same(difference, 2, 0));
	unsigned int digit[2] = {0x10000u, 0};
	Check("SubtractValue: the low 16 bits", !XMP::SubtractValue(difference, digit, 0x12345u, false, 2)
		&& Same(difference, 0xDCBBu, 0));

	unsigned int m1[2] = {0x12345678u, 0};
	unsigned int m2[2] = {0x9ABCDEF0u, 0};
	Two product;
	Check("Multiply: answers 0", XMP::Multiply(product, m1, m2, 2) == 0);
	Check("Multiply: the product", Same(product, 0x242D2080u, 0x0B00EA4Eu));
	unsigned int m3[2] = {0x89ABCDEFu, 0x01234567u};
	unsigned int m4[2] = {0xFEDCBA98u, 0};
	XMP::Multiply(product, m3, m4, 2);
	Check("Multiply: the carries past the precision lost", Same(product, 0xAD05EBE8u, 0xACF13578u));
	XMP::Multiply(product, m3, zero, 2);
	Check("Multiply: by zero", Same(product, 0, 0));

	unsigned int md[2] = {0x0001FFFFu, 0};
	XMP::MultiplyDigit(product, md, 3, 2);
	Check("MultiplyDigit", Same(product, 0x0005FFFDu, 0));
	XMP::MultiplyDigit(product, one, 0x8000, 2);
	Check("MultiplyDigit: 0x8000 taken as -32,768", Same(product, 0xFFFF8000u, 0));
	unsigned int md2[2] = {0x00030002u, 0};
	XMP::MultiplyDigit(product, md2, 0x9000, 2);
	Check("MultiplyDigit: 0x9000 taken as signed", Same(product, 0xAFFF2000u, 0x0000FFFFu));

	unsigned int minusFive[2] = {0xFFFFFFFBu, 0xFFFFFFFFu};
	unsigned int five[2] = {5, 0};
	XMP::SignedMultiplyDigit(product, minusFive, 3, 2);
	Check("SignedMultiplyDigit: -5 * 3", Same(product, 0xFFFFFFF1u, 0xFFFFFFFFu));
	XMP::SignedMultiplyDigit(product, minusFive, -3, 2);
	Check("SignedMultiplyDigit: -5 * -3", Same(product, 15, 0));
	XMP::SignedMultiplyDigit(product, five, -3, 2);
	Check("SignedMultiplyDigit: 5 * -3", Same(product, 0xFFFFFFF1u, 0xFFFFFFFFu));
	XMP::SignedMultiplyDigit(product, one, -32768, 2);
	Check("SignedMultiplyDigit: -32,768 negated stays", Same(product, 0x00008000u, 0xFFFFFFFFu));

	unsigned int seven[2] = {7, 0};
	unsigned int minusSeven[2] = {0xFFFFFFF9u, 0xFFFFFFFFu};
	unsigned int six[2] = {6, 0};
	unsigned int minusSix[2] = {0xFFFFFFFAu, 0xFFFFFFFFu};
	Check("SignedMultiply: answers 0", XMP::SignedMultiply(product, minusSeven, six, 2) == 0);
	Check("SignedMultiply: -7 * 6", Same(product, 0xFFFFFFD6u, 0xFFFFFFFFu));
	XMP::SignedMultiply(product, minusSeven, minusSix, 2);
	Check("SignedMultiply: -7 * -6", Same(product, 42, 0));
	XMP::SignedMultiply(product, seven, minusSix, 2);
	Check("SignedMultiply: 7 * -6", Same(product, 0xFFFFFFD6u, 0xFFFFFFFFu));
	XMP::SignedMultiply(product, seven, six, 2);
	Check("SignedMultiply: 7 * 6", Same(product, 42, 0));
}

void TestDivision()
{
	unsigned int dividend[2] = {1000003, 0};
	Two quotient = {0x55u, 0x55u};
	Check("DivideDigit: a divisor of 0", XMP::DivideDigit(quotient, dividend, 0, 2) == 0 && Same(quotient, 0x55u, 0x55u));
	Check("DivideDigit: the remainder", XMP::DivideDigit(quotient, dividend, 10, 2) == 3);
	Check("DivideDigit: the quotient", Same(quotient, 100000, 0));
	unsigned int wide[2] = {0x23456789u, 1};
	Check("DivideDigit: 0x9000, the remainder's top bit lost", XMP::DivideDigit(quotient, wide, 0x9000, 2) == 0x5789);
	Check("DivideDigit: 0x9000, the quotient", Same(quotient, 0x00020409u, 0));

	unsigned int number[2] = {0x89ABCDEFu, 0x01234567u};
	unsigned int divisor[2] = {0x10000u, 0};
	Two remainder;
	Check("Divide: answers 0", XMP::Divide(remainder, quotient, number, divisor, 2) == 0);
	Check("Divide: by 0x10000", Same(quotient, 0x456789ABu, 0x0123u) && Same(remainder, 0xCDEFu, 0));
	unsigned int zero[2] = {0, 0};
	remainder[0] = 9;
	Check("Divide: by zero", XMP::Divide(remainder, quotient, number, zero, 2) == -1 && remainder[0] == 9);

	unsigned int seven[2] = {7, 0};
	unsigned int minusSeven[2] = {0xFFFFFFF9u, 0xFFFFFFFFu};
	unsigned int two[2] = {2, 0};
	unsigned int minusTwo[2] = {0xFFFFFFFEu, 0xFFFFFFFFu};
	unsigned int minusSix[2] = {0xFFFFFFFAu, 0xFFFFFFFFu};
	XMP::SignedDivide(remainder, quotient, minusSeven, two, 2);
	Check("SignedDivide: -7 / 2 rounds down", Same(quotient, 0xFFFFFFFCu, 0xFFFFFFFFu) && Same(remainder, 1, 0));
	XMP::SignedDivide(remainder, quotient, seven, minusTwo, 2);
	Check("SignedDivide: 7 / -2", Same(quotient, 0xFFFFFFFCu, 0xFFFFFFFFu) && Same(remainder, 1, 0));
	XMP::SignedDivide(remainder, quotient, minusSix, two, 2);
	Check("SignedDivide: -6 / 2, no remainder", Same(quotient, 0xFFFFFFFDu, 0xFFFFFFFFu) && Same(remainder, 0, 0));
	XMP::SignedDivide(remainder, quotient, seven, two, 2);
	Check("SignedDivide: 7 / 2", Same(quotient, 3, 0) && Same(remainder, 1, 0));

	unsigned int three[2] = {3, 0};
	unsigned int modulus7[2] = {7, 0};
	Two inverse;
	XMP::InverseMod(inverse, three, modulus7, 2);
	Check("InverseMod: 3 mod 7", Same(inverse, 5, 0));
	unsigned int e[2] = {17, 0};
	unsigned int phi[2] = {3120, 0};
	XMP::InverseMod(inverse, e, phi, 2);
	Check("InverseMod: 17 mod 3120", Same(inverse, 2753, 0));
	unsigned int f4[2] = {0x10001u, 0};
	unsigned int m[2] = {0xC4B3A2F1u, 0};
	XMP::InverseMod(inverse, f4, m, 2);
	Check("InverseMod: 65537 mod 0xC4B3A2F1", Same(inverse, 0xA9DDC7D5u, 0));
}

void TestText()
{
	Two number = {9, 9};
	XMP::DecodeText("12345", number, 2);
	Check("DecodeText: decimal", Same(number, 12345, 0));
	XMP::DecodeText("-10", number, 2);
	Check("DecodeText: negative", Same(number, 0xFFFFFFF6u, 0xFFFFFFFFu));
	XMP::DecodeText("ffh", number, 2);
	Check("DecodeText: hexadecimal", Same(number, 255, 0));
	XMP::DecodeText("101B", number, 2);
	Check("DecodeText: binary", Same(number, 5, 0));
	XMP::DecodeText("17O", number, 2);
	Check("DecodeText: octal", Same(number, 15, 0));
	XMP::DecodeText("1,000", number, 2);
	Check("DecodeText: commas skipped", Same(number, 1000, 0));
	XMP::DecodeText("12Z4", number, 2);
	Check("DecodeText: stops at a non-digit", Same(number, 12, 0));
	XMP::DecodeText("129B", number, 2);
	Check("DecodeText: stops at a digit not below the base", Same(number, 1, 0));
	XMP::DecodeText("FFFFFFFFFFFFFFFFFH", number, 2);
	Check("DecodeText: carries past the precision lost", Same(number, 0xFFFFFFFFu, 0xFFFFFFFFu));
	number[0] = 3;
	XMP::DecodeText(nullptr, number, 2);
	Check("DecodeText: no text", Same(number, 0, 0));
	number[0] = 3;
	XMP::DecodeText("", number, 2);
	Check("DecodeText: empty", Same(number, 0, 0));

	unsigned int all[1] = {0xFFFFFFFFu};
	Two twice = {7, 7};
	XMP::MultiplyDouble(twice, all, all, 1);
	Check("MultiplyDouble: the double-length product", Same(twice, 1, 0xFFFFFFFEu));
}

void TestStaged()
{
	for (int i = 0; i < 3; ++i) {
		XMP::Modulus[i] = 7;
		XMP::Product[i] = 7;
	}
	XMP::ModulusBits = XMP::ModulusDigits = XMP::ReciprocalShift = 5;
	XMP::ReciprocalLow = XMP::ReciprocalHigh = 5;
	for (int i = 0; i < 4; ++i) {
		XMP::ReciprocalValue[i] = 5;
		XMP::ModulusTop[i] = 5;
	}
	XMP::UnstageModulus(2);
	Check("UnstageModulus: the modulus and product up to the precision", XMP::Modulus[0] == 0 && XMP::Modulus[1] == 0
		&& XMP::Modulus[2] == 7 && XMP::Product[1] == 0 && XMP::Product[2] == 7);
	bool cleared = XMP::ModulusBits == 0 && XMP::ModulusDigits == 0 && XMP::ReciprocalShift == 0
		&& XMP::ReciprocalLow == 0 && XMP::ReciprocalHigh == 0;
	for (int i = 0; i < 4; ++i) {
		cleared = cleared && XMP::ReciprocalValue[i] == 0 && XMP::ModulusTop[i] == 0;
	}
	Check("UnstageModulus: the rest", cleared);
	XMP::Modulus[2] = 0;
	XMP::Product[2] = 0;

	unsigned short digits[3] = {0x5678, 0x1234, 0xFF00};
	XMP::ReciprocalLow = 0x4321;
	XMP::ReciprocalHigh = 0x8765;
	XMP::ReciprocalShift = 15;
	Check("QuotientEstimate", XMP::QuotientEstimate(&digits[2]) == 0x21D);
	unsigned short small[3] = {0xFFFF, 0xFFFF, 0xFFFE};
	XMP::ReciprocalLow = 1;
	XMP::ReciprocalHigh = 0;
	XMP::ReciprocalShift = 0;
	Check("QuotientEstimate: 0", XMP::QuotientEstimate(&small[2]) == 0);
	unsigned short large[3] = {0, 0, 0};
	XMP::ReciprocalLow = 0xFFFF;
	XMP::ReciprocalHigh = 0xFFFF;
	XMP::ReciprocalShift = 3;
	Check("QuotientEstimate: bounded by 0xFFFF", XMP::QuotientEstimate(&large[2]) == 0xFFFF);
	XMP::UnstageModulus(1);
}

void TestPrimes()
{
	unsigned char text[6] = {'a', 'b', 'c', 'd', 'e', 'f'};
	XMP::ReverseBytes(text, 5);
	Check("ReverseBytes: odd", std::memcmp(text, "edcbaf", 6) == 0);
	XMP::ReverseBytes(text, 4);
	Check("ReverseBytes: even", std::memcmp(text, "bcdeaf", 6) == 0);
	XMP::ReverseBytes(text, 0);
	Check("ReverseBytes: none", std::memcmp(text, "bcdeaf", 6) == 0);

	unsigned short three = 3;
	unsigned short four = 4;
	Check("CompareDigits", XMP::CompareDigits(&three, &four) == -1 && XMP::CompareDigits(&four, &three) == 1
		&& XMP::CompareDigits(&four, &four) == 0);

	Two n = {2, 0};
	Check("IsSmallPrime: 2", XMP::IsSmallPrime(n, 2));
	n[0] = 32719;
	Check("IsSmallPrime: the last", XMP::IsSmallPrime(n, 2));
	n[0] = 32720;
	Check("IsSmallPrime: past the last", !XMP::IsSmallPrime(n, 2));
	n[0] = 9;
	Check("IsSmallPrime: 9", !XMP::IsSmallPrime(n, 2));
	n[0] = 0;
	Check("IsSmallPrime: 0", !XMP::IsSmallPrime(n, 2));
	n[0] = 7;
	n[1] = 1;
	Check("IsSmallPrime: a dword above", !XMP::IsSmallPrime(n, 2));

	Two big = {1000003, 0};
	Check("NoSmallDivisor: 1000003", XMP::NoSmallDivisor(big, 2));
	big[0] = 1073807359u;
	Check("NoSmallDivisor: 1073807359", XMP::NoSmallDivisor(big, 2));
	big[0] = 2;
	Check("NoSmallDivisor: a small prime divides itself", !XMP::NoSmallDivisor(big, 2));
	big[0] = 98157;
	Check("NoSmallDivisor: 3 * 32719", !XMP::NoSmallDivisor(big, 2));

	Two f = {1000003, 0};
	Check("FermatTest: 1000003", XMP::FermatTest(f, 5, 2));
	f[0] = 341;
	Check("FermatTest: 341 passes base 2", XMP::FermatTest(f, 1, 2));
	Check("FermatTest: 341 fails base 3", !XMP::FermatTest(f, 2, 2));
	f[0] = 561;
	Check("FermatTest: 561", !XMP::FermatTest(f, 3, 2));
	f[0] = 3;
	Check("FermatTest: 3, the base 3 not below it passes", XMP::FermatTest(f, 2, 2));

	struct Case
	{
		unsigned int Number;
		int Rounds;
		bool Prime;
		std::size_t Bytes;
	};
	Case const cases[] = {
		{1000003, 4, true, 12},
		{341, 3, false, 2},
		{1000004, 3, true, 9}, // even: every round passes
		{65537, 5, false, 3},  // a prime the single squaring fails
		{1105, 4, false, 2},
	};
	for (Case const & c : cases) {
		FakeStraw straw;
		Two number = {c.Number, 0};
		bool const prime = XMP::MillerRabin(&straw, number, c.Rounds, 2);
		char what[64];
		std::snprintf(what, sizeof(what), "MillerRabin: %u", c.Number);
		Check(what, prime == c.Prime && straw.At == c.Bytes);
	}
	FakeStraw none;
	Two composite = {341, 0};
	Check("MillerRabin: no rounds", XMP::MillerRabin(&none, composite, 0, 2) && none.Asked.empty());
}

void TestRandom()
{
	FakeStraw straw;
	straw.Given = {0x34, 0xAB, 0xCD};
	unsigned int result[3] = {0x11111111u, 0x11111111u, 0xAAAAAAAAu};
	XMP::RandomBits(result, &straw, 12, 2);
	Check("RandomBits: 12 bits, two bytes", straw.Asked == std::vector<int>{2} && Same(result, 0x0B34u, 0)
		&& result[2] == 0xAAAAAAAAu);
	straw.At = 0;
	XMP::RandomBits(result, &straw, 16, 2);
	Check("RandomBits: 16 bits, a third byte taken and cleared", straw.Asked.back() == 3 && Same(result, 0xAB34u, 0));
	straw.At = 0;
	XMP::RandomBits(result, &straw, 100, 2);
	Check("RandomBits: bounded by the precision, the byte past it cleared", straw.Asked.back() == 9
		&& Same(result, 0x34CDAB34u, 0xAB34CDABu) && result[2] == 0xAAAAAA00u);

	FakeStraw range;
	range.Given = {0xFF, 0x07};
	unsigned int minimum[2] = {10, 0};
	unsigned int maximum[2] = {20, 0};
	Two drawn;
	XMP::RandomInRange(drawn, &range, minimum, maximum, 2);
	Check("RandomInRange: 15 above the range, then 7", Same(drawn, 17, 0) && range.Asked == std::vector<int>{1, 1});
	range.Given = {0x0A};
	range.At = 0;
	XMP::RandomInRange(drawn, &range, minimum, maximum, 2);
	Check("RandomInRange: the maximum included", Same(drawn, 20, 0));
}

} // namespace

int main()
{
	TestSmall();
	TestArithmetic();
	TestDivision();
	TestText();
	TestStaged();
	TestPrimes();
	TestRandom();
	if (failures == 0) {
		std::printf("w26a06 xmp: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
