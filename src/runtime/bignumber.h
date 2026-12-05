#pragma once

class Straw;

// (?) A number of the public-key cipher's key generation (wave 26,
// w26b05): 0x40 dwords, the least significant first, worked on by the
// XMP routines (runtime/xmp.h) at a precision of 0x40. The operators are
// __thiscalls next to the key generator (PKey::Generate, 0x632050, in
// src/runtime/pkey.cpp), which is their only caller; the ones that make a
// new number fill a cleared 0x100-byte stack number and copy it to the
// hidden return buffer. The XMP routines' carry, borrow and answer are
// kept in three globals. Every name here is chosen by behavior.
struct BigNumber
{
	// (?) The number less `value` (0x6329C0): XMP::SubtractValue, its
	// borrow kept in Borrow.
	BigNumber operator-(unsigned int value) const;

	// (?) The inverse of the number modulo `modulus` (0x632A20):
	// XMP::InverseMod.
	BigNumber Inverse(BigNumber const & modulus) const;

	// (?) The number drawn from `random` between `minimum` and `maximum`
	// (0x632A70: XMP::RandomInRange into the number itself), then made odd
	// (the lowest bit set, which may take it one past `maximum`).
	void RandomOdd(Straw * random, BigNumber const & minimum, BigNumber const & maximum);

	// (?) `other` added to the number (0x632AA0): XMP::Add, its carry kept
	// in Carry. Answers the number.
	BigNumber & operator+=(BigNumber const & other);

	// (?) The number plus `value` (0x632AC0): XMP::AddValue, its carry kept
	// in Carry.
	BigNumber operator+(unsigned short value) const;

	// (?) The number times `multiplier` (0x632B20): XMP::MultiplyDigit, its
	// answer (always 0) kept in PKey::ExponentAnswer (0xA8F8F8, the one
	// global the cipher's exponentiation answers into too). The multiplier
	// is taken as signed 16 bits there (see XMP::MultiplyDigit).
	BigNumber operator*(unsigned short multiplier) const;

	// (?) The number shifted left by `bits` (0x632B70): a stack copy of
	// the number, XMP::ShiftLeft, the copy answered.
	BigNumber operator<<(int bits) const;

	// (?) Whether the number is above `other`, both unsigned (0x632BC0:
	// XMP::Compare).
	bool operator>(BigNumber const & other) const;

	unsigned int Words[0x40]; // +0x000

	// (?) The last carry of operator+= and operator+ (0xA8F8FC) and the
	// last borrow of operator- (0xA8F8FD); written only, read nowhere.
	static bool Carry;  // 0xA8F8FC (?)
	static bool Borrow; // 0xA8F8FD (?)
};
static_assert(sizeof(BigNumber) == 0x100);
