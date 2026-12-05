#include "runtime/pkey.h"

#include "runtime/bignumber.h"
#include "runtime/crtrand.h"
#include "runtime/primes.h"
#include "runtime/xmp.h"

#include <cstring>

int PKey::ExponentAnswer = 0; // 0xA8F8F8 (?)

// gamemd 0x5C6940 SetNumber(unsigned int *, unsigned int, int) (?)
void SetNumber(unsigned int * number, unsigned int value, int precision)
{
	for (int i = 0; i < precision; ++i) { // rep stosd
		number[i] = 0;
	}
	number[0] = value;
}

PKey::PKey()
{
	SetNumber(reinterpret_cast<unsigned int *>(Modulus), 0, 0x40);
	SetNumber(reinterpret_cast<unsigned int *>(Exponent), 0, 0x40);
	BitPrecision = 0;
}

// gamemd 0x631F60 PKey::PKey(void const *, void const *) (?)
PKey::PKey(void const * exponent, void const * modulus)
{
	unsigned int * const number = reinterpret_cast<unsigned int *>(Modulus);
	unsigned int * const power = reinterpret_cast<unsigned int *>(Exponent); // +0x100
	SetNumber(number, 0, 0x40); // 0x5C6940
	SetNumber(power, 0, 0x40);
	XMP::DecodeInteger(number, static_cast<unsigned char const *>(modulus), 0x40); // 0x5C6370
	XMP::DecodeInteger(power, static_cast<unsigned char const *>(exponent), 0x40);
	BitPrecision = XMP::SignificantBits(number, 0x40) - 1; // 0x5C6960; +0x200
}

// gamemd 0x631FC0 PKey::EncodeModulus(void *) const (?)
int PKey::EncodeModulus(void * buffer) const
{
	if (buffer == nullptr) {
		return 0;
	}
	return XMP::EncodeInteger(static_cast<unsigned char *>(buffer), reinterpret_cast<unsigned int const *>(Modulus), 0x40); // 0x5C62B0
}

// gamemd 0x631FE0 PKey::EncodeExponent(void *) const (?)
int PKey::EncodeExponent(void * buffer) const
{
	if (buffer == nullptr) {
		return 0;
	}
	return XMP::EncodeInteger(static_cast<unsigned char *>(buffer), reinterpret_cast<unsigned int const *>(Exponent), 0x40); // +0x100
}

// gamemd 0x632030 PKey::DecodeExponent(void const *) (?)
void PKey::DecodeExponent(void const * der)
{
	XMP::DecodeInteger(reinterpret_cast<unsigned int *>(Exponent), static_cast<unsigned char const *>(der), 0x40);
}

// gamemd 0x632000 PKey::DecodeModulus(void const *) (?)
void PKey::DecodeModulus(void const * der)
{
	XMP::DecodeInteger(reinterpret_cast<unsigned int *>(Modulus), static_cast<unsigned char const *>(der), 0x40);
	BitPrecision = XMP::SignificantBits(reinterpret_cast<unsigned int const *>(Modulus), 0x40) - 1;
}

// gamemd 0x632740 PKey::Encrypt(void const *, int, void *) const (?)
int PKey::Encrypt(void const * source, int length, void * dest) const
{
	unsigned char const * from = static_cast<unsigned char const *>(source);
	unsigned char * to = static_cast<unsigned char *>(dest);
	int written = 0;
	if (length < PlainBlockSize()) {
		return 0;
	}
	// The two numbers are stack buffers of 0x40 dwords.
	unsigned int plain[0x40];
	unsigned int crypt[0x40];
	int block;
	do {
		SetNumber(plain, 0, 0x40);
		std::memmove(plain, from, PlainBlockSize()); // 0x7CA090
		SetNumber(crypt, 0, 0x40);
		ExponentAnswer = XMP::ExponentMod(crypt, plain, reinterpret_cast<unsigned int const *>(Exponent),
			reinterpret_cast<unsigned int const *>(Modulus), 0x40);
		std::memcpy(plain, crypt, sizeof(plain)); // rep movsd
		std::memmove(to, plain, CryptBlockSize()); // 0x7CA090
		block = PlainBlockSize();
		length -= block;
		from += block;
		written += block + 1;
		to += block + 1;
	} while (block <= length);
	return written;
}

// gamemd 0x632870 PKey::Decrypt(void const *, int, void *) const (?)
int PKey::Decrypt(void const * source, int length, void * dest) const
{
	unsigned char const * from = static_cast<unsigned char const *>(source);
	unsigned char * to = static_cast<unsigned char *>(dest);
	int written = 0;
	// Three stack buffers of 0x40 dwords; the cipher block is cleared
	// first, before the length is looked at, as in the executable.
	unsigned int crypt[0x40];
	unsigned int plain[0x40];
	unsigned int zero[0x40];
	SetNumber(crypt, 0, 0x40);
	if (length < CryptBlockSize()) {
		return 0;
	}
	int block;
	do {
		// The cipher block is cleared by copying a cleared number over it.
		SetNumber(zero, 0, 0x40);
		std::memcpy(crypt, zero, sizeof(crypt)); // rep movsd
		std::memmove(crypt, from, CryptBlockSize()); // 0x7CA090
		SetNumber(plain, 0, 0x40);
		ExponentAnswer = XMP::ExponentMod(plain, crypt, reinterpret_cast<unsigned int const *>(Exponent),
			reinterpret_cast<unsigned int const *>(Modulus), 0x40);
		std::memcpy(crypt, plain, sizeof(crypt)); // rep movsd
		std::memmove(to, crypt, PlainBlockSize()); // 0x7CA090
		block = PlainBlockSize();
		to += block;
		length += -1 - block;
		from += block + 1;
		written += block;
	} while (block + 1 <= length);
	return written;
}

namespace {

BigNumber Safe_Prime(Straw * random, int bits);

} // namespace

// Ledger name FUN_00632050; converted in w26c14 from the disassembly (the
// pseudocode loses the stack frame of 0x96CC bytes, _chkstk 0x7CA650).
// gamemd 0x632050 PKey::Generate(Straw *, int, PKey &, PKey &) (?)
void PKey::Generate(Straw * random, int bits, PKey & fast, PKey & slow)
{
	for (;;) {
		BigNumber const p = Safe_Prime(random, bits); // the frame's +0xC1C
		BigNumber const q = Safe_Prime(random, bits); // +0xA1C
		BigNumber exponent;                           // +0xD1C
		SetNumber(exponent.Words, 0x10001, 0x40);     // 0x5C6940
		BigNumber product;
		SetNumber(product.Words, 0, 0x40);
		ExponentAnswer = XMP::SignedMultiply(product.Words, p.Words, q.Words, 0x40); // 0x5C6FE0; 0xA8F8F8
		BigNumber const modulus = product; // +0x41C
		// BigNumber::operator-(1) in line, Q's first.
		BigNumber qLess;
		SetNumber(qLess.Words, 0, 0x40);
		BigNumber::Borrow = XMP::SubtractValue(qLess.Words, q.Words, 1, false, 0x40); // 0x5C6B60; 0xA8F8FD
		BigNumber pLess;
		SetNumber(pLess.Words, 0, 0x40);
		BigNumber::Borrow = XMP::SubtractValue(pLess.Words, p.Words, 1, false, 0x40);
		BigNumber totient;
		SetNumber(totient.Words, 0, 0x40);
		ExponentAnswer = XMP::SignedMultiply(totient.Words, pLess.Words, qLess.Words, 0x40);
		BigNumber const inverse = exponent.Inverse(totient); // 0x632A20
		std::memcpy(fast.Exponent, exponent.Words, sizeof(fast.Exponent)); // +0x100, rep movsd
		std::memcpy(fast.Modulus, modulus.Words, sizeof(fast.Modulus));
		fast.BitPrecision = XMP::SignificantBits(modulus.Words, 0x40) - 1; // 0x5C6960; +0x200
		std::memcpy(slow.Exponent, inverse.Words, sizeof(slow.Exponent));
		std::memcpy(slow.Modulus, modulus.Words, sizeof(slow.Modulus));
		slow.BitPrecision = fast.BitPrecision;
		// The test block: before (+0xF1C) and after (+0x71C), 0x100 bytes
		// each, enough for the widest key's blocks (255 and 256 bytes).
		unsigned char before[0x100];
		unsigned char after[0x100];
		for (int i = 0; i < fast.PlainBlockSize(); ++i) {
			before[i] = static_cast<unsigned char>(CRT_rand()); // 0x7CB4AA
		}
		fast.Encrypt(before, fast.PlainBlockSize(), after); // 0x632740
		slow.Decrypt(after, slow.CryptBlockSize(), after);  // 0x632870, in place
		if (std::memcmp(before, after, static_cast<std::size_t>(fast.PlainBlockSize())) == 0) { // repe cmpsb
			return;
		}
	}
}

namespace {

// (?) One prime of Generate, in line there twice (the first time with
// operator> in line as XMP::Compare): 2p + 1 for a p between
// 1 << (bits - 2) and (1 << (bits - 1)) - 1 with p and 2p + 1 prime.
// Named by behavior.
BigNumber Safe_Prime(Straw * random, int bits)
{
	// The shifts take the low 16 bits of bits - 2 and bits - 1 (and
	// 0xFFFF).
	BigNumber one;
	SetNumber(one.Words, 1, 0x40);
	BigNumber const minimum = one << static_cast<unsigned short>(bits - 2); // 0x632B70
	BigNumber top;
	SetNumber(top.Words, 1, 0x40);
	BigNumber const maximum = (top << static_cast<unsigned short>(bits - 1)) - 1; // 0x6329C0
	BigNumber candidate;
	SetNumber(candidate.Words, 0, 0x40);
	BigNumber safe;
	SetNumber(safe.Words, 0, 0x40);
	do {
		candidate.RandomOdd(random, minimum, maximum); // 0x632A70
		safe = candidate * 2 + 1;                      // 0x632B20, 0x632AC0
		// The two sieves (0x1B70 bytes each) made again for every draw.
		PrimeSieve candidateSieve(candidate); // 0x632BE0
		PrimeSieve safeSieve(safe);
		while (candidateSieve.Divisible || safeSieve.Divisible || !XMP::IsPrime(candidate.Words, 0x40) // 0x5C9020
			|| !XMP::IsPrime(safe.Words, 0x40)) {
			BigNumber two;
			SetNumber(two.Words, 2, 0x40);
			candidate += two; // 0x632AA0
			BigNumber four;
			SetNumber(four.Words, 4, 0x40);
			safe += four;
			if (candidate > maximum) { // 0x632BC0
				break;
			}
			candidateSieve.Advance(2); // 0x632C40
			safeSieve.Advance(4);
		}
	} while (candidate > maximum);
	return safe;
}

} // namespace
