// The key generator's number operators and the prime sieve's constructor
// (wave 26, w26b05; runtime/bignumber, runtime/primes). Expected values by
// hand from the disassembly; the sieve's residues from plain 64-bit
// remainders (every prime of the table is below 0x8000, so
// XMP::DivideDigit's 16-bit remainder quirk does not arise).
// VERIFIES 0x6329C0
// VERIFIES 0x632A20
// VERIFIES 0x632A70
// VERIFIES 0x632AA0
// VERIFIES 0x632AC0
// VERIFIES 0x632B20
// VERIFIES 0x632B70
// VERIFIES 0x632BC0
// VERIFIES 0x632BE0
#include "runtime/bignumber.h"
#include "runtime/pkey.h"
#include "runtime/primes.h"
#include "runtime/straw.h"
#include "runtime/xmp.h"

#include <cstdio>
#include <memory>
#include <new>

namespace {

int Failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++Failures;
	}
}

BigNumber Make(unsigned int low, unsigned int high = 0)
{
	BigNumber number;
	SetNumber(number.Words, low, 0x40);
	number.Words[1] = high;
	return number;
}

bool Is(BigNumber const & number, unsigned int low, unsigned int high = 0, unsigned int rest = 0)
{
	bool ok = number.Words[0] == low && number.Words[1] == high;
	for (int i = 2; i < 0x40; ++i) {
		ok = ok && number.Words[i] == rest;
	}
	return ok;
}

BigNumber Ones()
{
	BigNumber number;
	for (unsigned int & word : number.Words) {
		word = 0xFFFFFFFFu;
	}
	return number;
}

// A straw handing out 0x5A for every byte.
struct FixedStraw : Straw
{
	int Get(void * buffer, int length) override
	{
		unsigned char * out = static_cast<unsigned char *>(buffer);
		for (int i = 0; i < length; ++i) {
			out[i] = 0x5A;
		}
		return length;
	}
};

void TestOperators()
{
	BigNumber const five = Make(5);
	BigNumber::Borrow = true;
	BigNumber const four = five - 1;
	Check("minus: 5 - 1", Is(four, 4) && !BigNumber::Borrow && Is(five, 5));
	BigNumber const below = Make(0) - 1;
	Check("minus: 0 - 1 borrows", Is(below, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu) && BigNumber::Borrow);

	Check("inverse: 3 modulo 7", Is(Make(3).Inverse(Make(7)), 5));
	Check("inverse: 10 modulo 17", Is(Make(10).Inverse(Make(17)), 12));

	FixedStraw straw;
	BigNumber drawn = Ones();
	drawn.RandomOdd(&straw, Make(6), Make(6));
	Check("random: 6 to 6 made odd", Is(drawn, 7));
	drawn = Ones();
	drawn.RandomOdd(&straw, Make(9), Make(9));
	Check("random: 9 to 9", Is(drawn, 9));

	BigNumber sum = Make(0xFFFFFFFFu);
	BigNumber::Carry = true;
	BigNumber & self = (sum += Make(1));
	Check("plus equals: carry into the next dword", Is(sum, 0, 1) && !BigNumber::Carry && &self == &sum);
	BigNumber wrap = Ones();
	wrap += Make(1);
	Check("plus equals: past the top", Is(wrap, 0) && BigNumber::Carry);

	BigNumber::Carry = true;
	Check("plus: 0xFFFFFFFF + 1", Is(Make(0xFFFFFFFFu) + 1, 0, 1) && !BigNumber::Carry);
	Check("plus: all ones + 2", Is(Ones() + 2, 1) && BigNumber::Carry);
	Check("plus: 10 + 0xFFFF", Is(Make(10) + 0xFFFF, 0x10009));

	PKey::ExponentAnswer = 5;
	Check("times: 0x80000001 * 2", Is(Make(0x80000001u) * 2, 2, 1) && PKey::ExponentAnswer == 0);
	Check("times: 3 * 7", Is(Make(3) * 7, 21));

	BigNumber const one = Make(1);
	Check("shift: 1 << 4", Is(one << 4, 16) && Is(one, 1));
	Check("shift: 1 << 33", Is(one << 33, 0, 2));

	Check("above: 5 > 3", Make(5) > Make(3));
	Check("above: 3 > 5", !(Make(3) > Make(5)));
	Check("above: 5 > 5", !(Make(5) > Make(5)));
	Check("above: a higher dword", Make(0, 1) > Make(0xFFFFFFFFu));
}

void TestSieve()
{
	int const count = Primes::Count();
	unsigned short const * const primes = Primes::Table();

	// 2 * 32,719 (the last prime): even, so the first residue is 0, yet the
	// flag stays clear; the quotient left behind is 2.
	BigNumber const even = Make(65438);
	auto sieve = std::make_unique<PrimeSieve>();
	sieve->Divisible = true;
	sieve.reset(new (sieve.release()) PrimeSieve(even));
	bool residues = true;
	for (int i = 0; i < count; ++i) {
		residues = residues && sieve->Residues[i] == 65438 % primes[i];
	}
	Check("sieve: residues of 65438", residues && sieve->Residues[0] == 0 && sieve->Residues[count - 1] == 0);
	Check("sieve: the flag stays clear", !sieve->Divisible);
	bool quotient = XMP::Unused_A8F7F8[0] == 2;
	for (int i = 1; i < 0x40; ++i) {
		quotient = quotient && XMP::Unused_A8F7F8[i] == 0;
	}
	Check("sieve: the last quotient", quotient);

	// Two dwords: 0x9ABC12345678.
	unsigned long long const value = 0x9ABC12345678ull;
	auto wide = std::make_unique<PrimeSieve>(Make(0x12345678u, 0x9ABC));
	residues = true;
	for (int i = 0; i < count; ++i) {
		residues = residues && wide->Residues[i] == value % primes[i];
	}
	unsigned long long const last = value / primes[count - 1];
	Check("sieve: residues of a two-dword number", residues && !wide->Divisible);
	Check("sieve: its last quotient", XMP::Unused_A8F7F8[0] == static_cast<unsigned int>(last)
		&& XMP::Unused_A8F7F8[1] == static_cast<unsigned int>(last >> 32));

	// Advance from the constructed residues: 65438 + 1 is 65439 = 3 * 21813
	// (21813 = 3 * 7271), so the residue of 3 becomes 0.
	sieve->Advance(1);
	Check("sieve: advanced by one", sieve->Divisible && sieve->Residues[1] == 0 && sieve->Residues[0] == 1);
}

} // namespace

int main()
{
	TestOperators();
	TestSieve();
	if (Failures == 0) {
		std::printf("ok\n");
	}
	return Failures == 0 ? 0 : 1;
}
