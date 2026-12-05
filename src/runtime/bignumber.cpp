#include "runtime/bignumber.h"

#include "runtime/pkey.h"
#include "runtime/xmp.h"

bool BigNumber::Carry = false;  // 0xA8F8FC (?)
bool BigNumber::Borrow = false; // 0xA8F8FD (?)

// gamemd 0x6329C0 BigNumber::operator-(unsigned int) const (?)
BigNumber BigNumber::operator-(unsigned int value) const
{
	BigNumber result;
	SetNumber(result.Words, 0, 0x40); // 0x5C6940
	Borrow = XMP::SubtractValue(result.Words, Words, value, false, 0x40); // 0x5C6B60
	return result; // rep movsd into the hidden return buffer
}

// gamemd 0x632A20 BigNumber::Inverse(BigNumber const &) const (?)
BigNumber BigNumber::Inverse(BigNumber const & modulus) const
{
	BigNumber result;
	SetNumber(result.Words, 0, 0x40);
	XMP::InverseMod(result.Words, Words, modulus.Words, 0x40); // 0x5C7740
	return result;
}

// gamemd 0x632A70 BigNumber::RandomOdd(Straw *, BigNumber const &, BigNumber const &) (?)
void BigNumber::RandomOdd(Straw * random, BigNumber const & minimum, BigNumber const & maximum)
{
	XMP::RandomInRange(Words, random, minimum.Words, maximum.Words, 0x40); // 0x5C8E40
	Words[0] |= 1;
}

// gamemd 0x632AA0 BigNumber::operator+=(BigNumber const &) (?)
BigNumber & BigNumber::operator+=(BigNumber const & other)
{
	Carry = XMP::Add(Words, Words, other.Words, false, 0x40); // 0x5C6A30
	return *this;
}

// gamemd 0x632AC0 BigNumber::operator+(unsigned short) const (?)
BigNumber BigNumber::operator+(unsigned short value) const
{
	BigNumber result;
	SetNumber(result.Words, 0, 0x40);
	Carry = XMP::AddValue(result.Words, Words, value, false, 0x40); // 0x5C6AA0
	return result;
}

// gamemd 0x632B20 BigNumber::operator*(unsigned short) const (?)
BigNumber BigNumber::operator*(unsigned short multiplier) const
{
	BigNumber result;
	SetNumber(result.Words, 0, 0x40);
	PKey::ExponentAnswer = XMP::MultiplyDigit(result.Words, Words, multiplier, 0x40); // 0x5C6D90; 0xA8F8F8
	return result;
}

// gamemd 0x632B70 BigNumber::operator<<(int) const (?)
BigNumber BigNumber::operator<<(int bits) const
{
	BigNumber result = *this; // rep movsd into a stack number
	XMP::ShiftLeft(result.Words, bits, 0x40); // 0x5C67A0
	return result;
}

// gamemd 0x632BC0 BigNumber::operator>(BigNumber const &) const (?)
bool BigNumber::operator>(BigNumber const & other) const
{
	return XMP::Compare(Words, other.Words, 0x40) > 0; // 0x5C69E0
}
