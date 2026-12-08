// BigNumber (src/runtime/bignumber.cpp) and the prime table and sieve
// (src/runtime/primes.cpp) against the executable. A BigNumber is 64
// dwords in both; its operators return through a hidden result pointer
// and leave their carry, borrow or answer in globals (0xA8F8FC,
// 0xA8F8FD, 0xA8F8F8), compared with ours. The sieve is the flag and
// 0xDB7 residues (0x1B70 bytes) in both.
//
// Not compared: BigNumber::RandomOdd (0x632A70) draws from a Straw (an
// object with the executable's vtable).
#include "match.h"

#include <new>

#include "runtime/bignumber.h"
#include "runtime/pkey.h"
#include "runtime/primes.h"
#include "runtime/xmp.h"

using Match::Cdecl;
using Match::Global;
using Match::Thiscall;

namespace {

static_assert(sizeof(BigNumber) == 0x100);
static_assert(sizeof(PrimeSieve) == 0x1B70);

void Any_Big(Match::Context & c, BigNumber & n)
{
	c.Random.Fill(n.Words, sizeof n.Words);
	switch (c.Random.Range(0, 4)) {
	case 0: {
		int const words = c.Random.Range(0, 64);
		for (int i = words; i < 64; ++i)
			n.Words[i] = 0;
		break;
	}
	case 1:
		for (int i = 1; i < 64; ++i)
			n.Words[i] = 0;
		n.Words[0] = static_cast<unsigned>(c.Random.Range(0, 70000));
		break;
	case 2:
		for (int i = 1; i < 64; ++i)
			n.Words[i] = 0xFFFFFFFFu;
		break;
	default:
		break;
	}
}

// The three globals set alike on both sides before a call, compared after.
struct Flags
{
	Flags(Match::Context & c)
	{
		unsigned const bits = c.Random.Bits();
		Global<unsigned char>(0xA8F8FC) = static_cast<unsigned char>(bits & 1);
		Global<unsigned char>(0xA8F8FD) = static_cast<unsigned char>((bits >> 1) & 1);
		Global<int>(0xA8F8F8) = static_cast<int>(bits >> 2);
		BigNumber::Carry = (bits & 1) != 0;
		BigNumber::Borrow = ((bits >> 1) & 1) != 0;
		PKey::ExponentAnswer = static_cast<int>(bits >> 2);
	}

	static void Compare(Match::Context & c)
	{
		c.Expect("Carry", Global<unsigned char>(0xA8F8FC), static_cast<unsigned char>(BigNumber::Carry));
		c.Expect("Borrow", Global<unsigned char>(0xA8F8FD), static_cast<unsigned char>(BigNumber::Borrow));
		c.Expect("ExponentAnswer", Global<int>(0xA8F8F8), PKey::ExponentAnswer);
	}
};

template<class F>
void Unary(Match::Context & c, unsigned address, unsigned argument, F ours)
{
	BigNumber n;
	Any_Big(c, n);
	Flags const flags(c);
	BigNumber theirs, mine;
	std::memset(&theirs, 0xA5, sizeof theirs);
	std::memset(&mine, 0xA5, sizeof mine);
	if (!c.Theirs([&] { Thiscall<void *>(address, &n, &theirs, argument); }) || !c.Ours([&] { mine = ours(n); }))
		return;
	c.Expect_Bytes("result", &theirs, &mine, sizeof mine);
	Flags::Compare(c);
}

} // namespace

MATCH(0x6329C0, "BigNumber::operator-(unsigned)")
{
	unsigned const value = c.Random.Chance(50) ? static_cast<unsigned>(c.Random.Range(0, 3)) : c.Random.AnyUnsigned();
	c.Note("value 0x%08x", value);
	Unary(c, 0x6329C0, value, [&](BigNumber const & n) { return n - value; });
}

MATCH(0x632AC0, "BigNumber::operator+(unsigned short)")
{
	unsigned short const value = static_cast<unsigned short>(c.Random.AnyShort());
	c.Note("value 0x%04x", value);
	Unary(c, 0x632AC0, value, [&](BigNumber const & n) { return n + value; });
}

MATCH(0x632B20, "BigNumber::operator*(unsigned short)")
{
	unsigned short const value = static_cast<unsigned short>(c.Random.AnyShort());
	c.Note("value 0x%04x", value);
	Unary(c, 0x632B20, value, [&](BigNumber const & n) { return n * value; });
}

MATCH(0x632B70, "BigNumber::operator<<(int)")
{
	int const bits = c.Random.Range(0, 2048);
	c.Note("%d bits", bits);
	Unary(c, 0x632B70, static_cast<unsigned>(bits), [&](BigNumber const & n) { return n << bits; });
}

MATCH(0x632A20, "BigNumber::Inverse", 200)
{
	BigNumber n, modulus;
	Any_Big(c, n);
	do
		Any_Big(c, modulus);
	while (XMP::Significant(modulus.Words, 64) == 0);
	modulus.Words[63] &= 0x7FFFFFFFu;
	Flags const flags(c);
	BigNumber theirs, mine;
	std::memset(&theirs, 0xA5, sizeof theirs);
	std::memset(&mine, 0xA5, sizeof mine);
	c.Note("number low 0x%08x, modulus low 0x%08x", n.Words[0], modulus.Words[0]);
	if (!c.Theirs([&] { Thiscall<void *>(0x632A20, &n, &theirs, &modulus); }) || !c.Ours([&] { mine = n.Inverse(modulus); }))
		return;
	c.Expect_Bytes("result", &theirs, &mine, sizeof mine);
	Flags::Compare(c);
}

MATCH(0x632AA0, "BigNumber::operator+=")
{
	BigNumber n, other;
	Any_Big(c, n);
	Any_Big(c, other);
	Flags const flags(c);
	BigNumber theirs = n, mine = n;
	void * theirReturn = nullptr;
	void * myReturn = nullptr;
	if (!c.Theirs([&] { theirReturn = Thiscall<void *>(0x632AA0, &theirs, &other); }) || !c.Ours([&] { myReturn = &(mine += other); }))
		return;
	c.Expect_Bytes("number", &theirs, &mine, sizeof mine);
	c.Expect("returns this", theirReturn == &theirs, myReturn == &mine);
	Flags::Compare(c);
}

MATCH(0x632BC0, "BigNumber::operator>")
{
	BigNumber a, b;
	Any_Big(c, a);
	if (c.Random.Chance(30)) {
		b = a;
		if (c.Random.Chance(50))
			b.Words[c.Random.Range(0, 63)] ^= 1u << c.Random.Range(0, 31);
	} else {
		Any_Big(c, b);
	}
	bool theirs = false, ours = false;
	if (!c.Theirs([&] { theirs = Thiscall<bool>(0x632BC0, &a, &b); }) || !c.Ours([&] { ours = a > b; }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x5C61D0, "Primes::Table", 1)
{
	unsigned short const * theirs = nullptr;
	unsigned short const * ours = nullptr;
	int theirCount = 0;
	if (!c.Theirs([&] { theirs = Cdecl<unsigned short const *>(0x5C61D0); theirCount = Cdecl<int>(0x5C61E0); })
		|| !c.Ours([&] { ours = Primes::Table(); }))
		return;
	c.Expect_Bytes("table", theirs, ours, sizeof(unsigned short) * theirCount);
}

MATCH(0x5C61E0, "Primes::Count", 1)
{
	int theirs = 0, ours = 0;
	if (!c.Theirs([&] { theirs = Cdecl<int>(0x5C61E0); }) || !c.Ours([&] { ours = Primes::Count(); }))
		return;
	c.Expect("count", theirs, ours);
}

// The constructor divides the candidate by every prime of the table,
// leaving each quotient in the number at 0xA8F7F8 (XMP::Unused_A8F7F8).
MATCH(0x632BE0, "PrimeSieve::PrimeSieve(BigNumber)", 30)
{
	BigNumber n;
	Any_Big(c, n);
	alignas(4) static unsigned char theirs[sizeof(PrimeSieve)];
	alignas(PrimeSieve) static unsigned char mine[sizeof(PrimeSieve)];
	c.Random.Fill(theirs, sizeof theirs);
	std::memcpy(mine, theirs, sizeof mine);
	c.Note("candidate low 0x%08x", n.Words[0]);
	if (!c.Theirs([&] { Thiscall<void *>(0x632BE0, theirs, &n); }) || !c.Ours([&] { new (mine) PrimeSieve(n); }))
		return;
	c.Expect_Bytes("sieve", theirs, mine, sizeof mine);
	c.Expect_Bytes("quotient", &Global<unsigned>(0xA8F7F8), XMP::Unused_A8F7F8, sizeof XMP::Unused_A8F7F8);
}

// Residues as the constructor leaves them (each below its prime), steps of
// the callers (2) and others.
MATCH(0x632C40, "PrimeSieve::Advance", 300)
{
	alignas(4) static unsigned char theirs[sizeof(PrimeSieve)];
	static PrimeSieve mine;
	unsigned short const * const primes = Primes::Table();
	mine.Divisible = c.Random.Chance(50);
	for (int i = 0; i < Primes::Count(); ++i)
		mine.Residues[i] = static_cast<unsigned short>(c.Random.Range(0, primes[i] - 1));
	std::memcpy(theirs, &mine, sizeof theirs);
	unsigned short const step = static_cast<unsigned short>(c.Random.Chance(70) ? 2 : c.Random.Range(0, 0x8000));
	c.Note("step %u", step);
	if (!c.Theirs([&] { Thiscall<void>(0x632C40, theirs, static_cast<unsigned>(step)); }) || !c.Ours([&] { mine.Advance(step); }))
		return;
	c.Expect_Bytes("sieve", theirs, &mine, sizeof mine);
}
