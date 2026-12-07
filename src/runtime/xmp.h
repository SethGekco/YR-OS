#pragma once

// (?) The big-number routines of the public-key cipher (PKey, runtime/
// pkey.h): numbers are arrays of `precision` dwords, the least significant
// first; several routines work on them as 16-bit digits (two a dword, the
// low one first). The modular multiplication keeps its state in globals:
// the modulus copied by StageModulus, a 32-bit reciprocal of its top that
// estimates each quotient digit, and the double-length product. Every name
// here is chosen by behavior (YRpp has none of them).
class Straw;

namespace XMP {

// (?) `number` shifted right by `bits` (0x5C6660, a __fastcall: the number
// in ECX, the bits in EDX). 32 moves each dword down one place. Fewer bits
// (a negative count included) shift each dword by the count modulo 32,
// the bits shifted out of the dword above coming in at the top (by 32
// less the count, modulo 32). More bits move whole dwords down by
// bits / 32 and shift by the rest; a rest of 0 shifts the dword above by
// 32, which the processor takes as 0: the two dwords are ORed. The vacated
// top dwords are cleared.
void ShiftRight(unsigned int * number, int bits, int precision);

// (?) `number` shifted left by `bits` (0x5C67A0, a __fastcall like
// ShiftRight), the mirror image: whole dwords move up, the vacated bottom
// dwords are cleared.
void ShiftLeft(unsigned int * number, int bits, int precision);

// (?) Twice the reciprocal of `divisor` (0x5C7990, a __fastcall: the
// result in ECX, the divisor in EDX): with n the divisor's bit length, a
// remainder starting at 2^(n-1) is doubled n times and the divisor taken
// off whenever it fits, each time setting the next result bit from bit n
// down to bit 1. -1 for a zero divisor (the result untouched), else 0.
int Reciprocal(unsigned int * result, unsigned int const * divisor, int precision);

// (?) Adds `source` times the 16-bit `digit` into `number` from its
// 16-bit digit `at` (0x5C7DB0, a __fastcall: the executable passes the
// digit's address in ECX and the source in EDX): `count` digits with the
// carry, the last carry added into the digit after them (16 bits, its own
// carry lost).
void MultiplyAdd(unsigned int * number, int at, unsigned int const * source, unsigned int digit, int count);

// (?) Prepares the modular multiplication for `modulus` of `precision`
// dwords (0x5C7EC0, a __fastcall: the modulus in ECX, the precision in
// EDX): the modulus is copied to Modulus, its bit and 16-bit digit counts
// kept, and the reciprocal of its top 32 bits worked out (ReciprocalLow,
// ReciprocalHigh and ReciprocalShift). Always 0.
int StageModulus(unsigned int const * modulus, int precision);

// (?) result = first * second modulo the staged modulus (0x5C80A0, a
// __fastcall: the result in ECX, the first number in EDX; the second and
// the precision on the stack). The product is reduced a 16-bit quotient
// digit at a time, each estimated from the product's top three digits and
// the reciprocal and corrected once. Always 0.
int ModMultiply(unsigned int * result, unsigned int const * first, unsigned int const * second, int precision);

// (?) answer = base to the power `exponent`, modulo `modulus` (0x5C8500,
// a __fastcall: the answer in ECX, the base in EDX; the exponent, the
// modulus and the precision on the stack). 0 when worked out; with an
// exponent of 0 the answer is 1 (and -1 when the base is 0 too); -2 for a
// modulus of 0, -3 for a base and -4 for an exponent not below the
// modulus (the answer 1 each time). The staged state is cleared after.
int ExponentMod(unsigned int * answer, unsigned int const * base, unsigned int const * exponent,
	unsigned int const * modulus, int precision);

// (?) The bit length of `number` (0x5C6960, a __fastcall: the number in
// ECX, the precision in EDX): 0 for zero.
int SignificantBits(unsigned int const * number, int precision);

// (?) The number's bytes, most significant first, without the sign bytes
// that are not needed (0x5C6490, a __fastcall: the destination in ECX, the
// number in EDX, the precision on the stack); answers how many. The sign
// comes from the top dword, but the bytes looked at are the first
// `precision` ones (see the body).
int ToSignedBytes(unsigned char * dest, unsigned int const * number, int precision);

// (?) `number` as a DER INTEGER (0x5C62B0, a __fastcall: the number in
// ECX, the destination in EDX, the precision on the stack): 2, the length
// (short form up to 127, else 0x80 with the count of length bytes), then
// ToSignedBytes. Answers the bytes written.
int EncodeInteger(unsigned char * dest, unsigned int const * number, int precision);

// (?) Reads a DER INTEGER into `number` of `precision` dwords (0x5C6370, a
// __fastcall: the number in ECX, the text in EDX, the precision on the
// stack), sign-extended. Nothing happens unless the tag is 2, the length
// takes at most two bytes and fits the number.
void DecodeInteger(unsigned int * number, unsigned char const * der, int precision);

// (?) A DER length (0x5C6230, a __fastcall: the length in ECX, the
// destination in EDX): below 0x80 the one byte; else 0x80 with the count
// of the length's significant bytes, then those bytes, most significant
// first (the count worked out twice, as in EncodeInteger). Answers the
// bytes written. No caller in the executable.
int EncodeLength(unsigned char * dest, unsigned int length);

// (?) `count` dwords copied from `source` to `dest` (0x5C69C0, a
// __fastcall: the destination in ECX, the source in EDX, the count on the
// stack; rep movsd, so the count is unsigned). No caller in the executable.
void Move(unsigned int * dest, unsigned int const * source, int count);

// ---- The rest of the library (wave 26, w26a06), in address order. Most
// have no caller in the executable (they are linked in whole) or only the
// key generation code above 0x632000; the routines above carry several of
// them in line. Each is a __fastcall: the first two arguments in ECX and
// EDX, the rest on the stack. A precision below 1 makes most of them read
// or write outside the numbers in the executable; the notes say where the
// conversion differs then.

// (?) Whether `number` is `value`: its first dword is the value and no
// dword above it is set (0x5C61F0; the number in ECX, the value in EDX).
bool EqualsValue(unsigned int const * number, unsigned int value, int precision);

// (?) `number` as `size` bytes, most significant first (0x5C63F0; the
// destination in ECX, the size in EDX): the sign bytes the size has past
// the number's 4 * precision come first, then the number's bytes. Answers
// the size. Quirk: the fill count is size - 4 * precision, unsigned, so a
// size below the number's bytes fills on far past the destination (the
// executable faults there).
int EncodeBytes(unsigned char * dest, int size, unsigned int const * number, int precision);

// (?) `length` bytes, most significant first, into `number` (0x5C6500;
// the number in ECX, the text in EDX): the top bytes the text does not
// reach take the sign of its first byte (read even for a length of 0),
// then the text goes in from the top down. A length above 4 * precision
// writes below the number, as in the executable.
void DecodeSigned(unsigned int * number, unsigned char const * text, int length, int precision);

// (?) DecodeSigned with the top bytes zero (0x5C6550).
void DecodeUnsigned(unsigned int * number, unsigned char const * text, int length, int precision);

// (?) The number of dwords up to the highest one that is not zero, 0 for
// zero (0x5C6590; the number in ECX, the precision in EDX). The routines
// above call it where the executable has it in line. With a precision
// below 1 the executable reads the dwords below the number until one is
// not zero, answering the count reached (FIX XMPSignificantBelow answers
// the precision).
int Significant(unsigned int const * number, int precision);

// (?) One added, the carry running up (0x5C65B0; the number in ECX, the
// precision in EDX). The first dword is always added to; with a precision
// below 1 the carry runs on until a dword does not wrap, as in the
// executable.
void Increment(unsigned int * number, int precision);

// (?) One taken off, the borrow running up (0x5C65D0), like Increment.
void Decrement(unsigned int * number, int precision);

// (?) The two's complement: every dword flipped (Complement), then
// Increment (0x5C65F0).
void Negate(unsigned int * number, int precision);

// (?) Negate when the top dword's sign bit is set (0x5C6620).
void Absolute(unsigned int * number, int precision);

// (?) The number shifted left one bit, `carry` coming in at the bottom
// (0x5C68E0; the number in ECX, the carry in DL): answers the bit shifted
// out at the top (the carry itself for a precision of 0).
bool RotateLeft(unsigned int * number, bool carry, int precision);

// (?) Every dword flipped (0x5C6920; the number in ECX, the precision in
// EDX); nothing for a precision below 1.
void Complement(unsigned int * number, int precision);

// (?) How many of the number's bytes, from the lowest, come before the
// first zero byte, at most 4 * precision (0x5C69A0; the number in ECX,
// the precision in EDX; the bound is unsigned).
int NonZeroBytes(unsigned int const * number, int precision);

// (?) -1, 0 or 1 as `first` is below, equal to or above `second`, both
// unsigned and compared from the top dword (0x5C69E0; the numbers in ECX
// and EDX).
int Compare(unsigned int const * first, unsigned int const * second, int precision);

// (?) result = first + second + carry, a dword at a time (0x5C6A30; the
// result in ECX, the first in EDX); answers the carry out (the carry in
// for a precision of 0). The result may be either number.
bool Add(unsigned int * result, unsigned int const * first, unsigned int const * second, bool carry, int precision);

// (?) result = number + value + carry (0x5C6AA0): Add with a number whose
// first dword is the value and the rest zero.
bool AddValue(unsigned int * result, unsigned int const * number, unsigned int value, bool carry, int precision);

// (?) result = first - second - borrow, a 16-bit digit at a time
// (0x5C6B00; the result in ECX, the first in EDX); answers the borrow out.
bool Subtract(unsigned int * result, unsigned int const * first, unsigned int const * second, bool borrow,
	int precision);

// (?) result = number - value - borrow (0x5C6B60): Subtract with a number
// whose first digit is the value's low 16 bits.
bool SubtractValue(unsigned int * result, unsigned int const * number, unsigned int value, bool borrow,
	int precision);

// (?) result = first * second, unsigned, by shift and add (0x5C6BC0; the
// result in ECX, the first in EDX): the result cleared, nothing more when
// either is zero, else for each bit of `second` from its top the result
// doubled (ShiftLeft) and `first` added when the bit is set, carries past
// the precision lost. Always 0. The result must not be `first` or
// `second`.
int Multiply(unsigned int * result, unsigned int const * first, unsigned int const * second, int precision);

// (?) result = number * multiplier, a 16-bit digit at a time (0x5C6D90;
// the result in ECX, the number in EDX). Quirk: the multiplier is taken
// as signed 16 bits (movsx), so one of 0x8000 or more multiplies each
// digit by it less 0x10000 (the product's low 32 bits). Always 0.
int MultiplyDigit(unsigned int * result, unsigned int const * number, unsigned short multiplier, int precision);

// (?) MultiplyDigit for a signed number and a signed multiplier
// (0x5C6DD0): both made positive, the product negated when one of them
// was negative. Quirk: -32,768 stays -32,768 when negated (16 bits). The
// number is copied to a 0x100-byte stack buffer when negative (a larger
// precision runs past it; here it grows). Always 0.
int SignedMultiplyDigit(unsigned int * result, unsigned int const * number, short multiplier, int precision);

// (?) Multiply for signed numbers (0x5C6FE0): the negative ones copied
// (0x100-byte stack buffers) and negated, the product negated when one of
// them was negative. Always 0.
int SignedMultiply(unsigned int * result, unsigned int const * first, unsigned int const * second, int precision);

// (?) quotient = dividend / divisor by shift and subtract, answering the
// remainder (0x5C71E0; the quotient in ECX, the dividend in EDX). A
// divisor of 0 answers 0 and leaves the quotient alone. Quirk: the
// remainder is kept in 16 bits, so with a divisor above 0x8000 its top
// bit is lost when it is doubled.
unsigned short DivideDigit(unsigned int * quotient, unsigned int const * dividend, unsigned short divisor,
	int precision);

// (?) quotient and remainder of dividend / divisor, unsigned, by shift
// and subtract (0x5C7310; the remainder in ECX, the quotient in EDX): -1
// for a divisor of 0 (both left alone), else 0.
int Divide(unsigned int * remainder, unsigned int * quotient, unsigned int const * dividend,
	unsigned int const * divisor, int precision);

// (?) Divide for signed numbers, rounding the quotient down (0x5C7520,
// its tail cut off as 0x5C7690): both made positive (0x100-byte stack
// copies), divided; when one was negative the quotient is negated and,
// unless the remainder is 0, made one less and the remainder becomes the
// divisor's size less the remainder. Divide's answer is not read: a
// divisor of 0 negates whatever the two numbers held.
void SignedDivide(unsigned int * remainder, unsigned int * quotient, unsigned int const * dividend,
	unsigned int const * divisor, int precision);

// (?) The inverse of `number` modulo `modulus` by the extended Euclidean
// algorithm (0x5C7740; the result in ECX, the number in EDX): three
// remainders and three coefficients turn round, the quotient from Divide,
// its product with the coefficient (Multiply) made in `result`, which
// serves as the scratch number. When a remainder reaches 0 the last
// coefficient, the modulus added when negative, is the result.
void InverseMod(unsigned int * result, unsigned int const * number, unsigned int const * modulus, int precision);

// (?) A number from its text (0x5C7BA0; the text in ECX, the number in
// EDX): the number cleared; a last character B, H or O (any case) makes
// the base 2, 16 or 8, else 10; a leading '-' negates the result. Commas
// are skipped; the reading stops at the first character that is not a
// hexadecimal digit or is not below the base. Each digit multiplies the
// number by the base and is added (carries past the precision lost). No
// text leaves the number cleared.
void DecodeText(char const * text, unsigned int * number, int precision);

// (?) The double-length product of two numbers (0x5C7E00; the result, of
// 2 * precision dwords, in ECX, the first number in EDX): the result
// cleared, then MultiplyAdd of `first` for each 16-bit digit of `second`
// in turn (in line).
void MultiplyDouble(unsigned int * result, unsigned int const * first, unsigned int const * second, int precision);

// (?) The staged modulus' state cleared (0x5C83C0; the precision in ECX):
// Modulus and Product for `precision` dwords, the counts, the reciprocal
// and the top. ExponentMod's end.
void UnstageModulus(int precision);

// (?) ModMultiply's estimate of a quotient digit (0x5C8470; the digit in
// ECX): `top` points at the highest of three complemented 16-bit digits
// of the product (top[0], top[-1], top[-2]), worked with the staged
// reciprocal and shift; 0xFFFF at most.
unsigned int QuotientEstimate(unsigned short const * top);

// (?) `length` bytes reversed in place (0x5C8870; the bytes in ECX, the
// length in EDX).
void ReverseBytes(unsigned char * bytes, int length);

// (?) -1, 0 or 1 as the 16-bit value at `first` is below, equal to or
// above the one at `second` (0x5C8890; a comparator of the shape bsearch
// takes, IsSmallPrime has its search in line).
int CompareDigits(unsigned short const * first, unsigned short const * second);

// (?) Whether `number` is one of the primes of the table (Primes::Table,
// 0x82E174) (0x5C88B0; the number in ECX, the precision in EDX): a binary
// search over its low 16 bits once the number is no bigger than the last
// one, 32,719.
bool IsSmallPrime(unsigned int const * number, int precision);

// (?) Whether no prime of the table divides `number` (0x5C88B0's
// neighbour 0x5C8930): DivideDigit by each into a 0x100-byte stack
// quotient. A small prime itself is divided by itself (false).
bool NoSmallDivisor(unsigned int const * number, int precision);

// (?) Fermat's test with the first `rounds` primes of the table as bases
// (0x5C8980; the number in ECX, the rounds in EDX): false as soon as base
// to the power number - 1 modulo the number (ExponentMod) is not 1.
// ExponentMod's answer is not read: a base not below the number answers 1
// and passes. Quirk: more than 3,511 rounds read past the table.
bool FermatTest(unsigned int const * number, unsigned int rounds, int precision);

// (?) Whether `number` is prime (0x5C9020; the number in ECX, the
// precision in EDX; four callers in 0x632050): an even number is not (2
// included, a quirk kept); a prime of the table is (IsSmallPrime in
// line); a number a prime of the table divides is not (NoSmallDivisor in
// line); else Fermat's test with the table's first two primes, 2 and 3,
// as bases (FermatTest in line). Named by behavior.
bool IsPrime(unsigned int const * number, int precision);

// (?) The Miller-Rabin test, `rounds` times with bases drawn from `random`
// (0x5C8AB0; the straw in ECX, the number in EDX): number - 1 is split
// into 2^shift times an odd part; each round draws a base in [2, number -
// 2] (RandomBits until it is not above number - 3, then 2 added) and takes
// it to the odd power (ExponentMod). 1 or number - 1 passes the round.
// Quirk: the squarings that follow square that same power into another
// buffer each time, so only its square is ever compared with number - 1
// (passes) and the power itself with 1 (fails); after shift - 1 of them
// the number fails. A shift of 0 (an even number) passes every round.
// Rounds below 1: true.
bool MillerRabin(Straw * random, unsigned int const * number, int rounds, int precision);

// (?) A random number of `bits` bits (0x5C8DD0; the result in ECX, the
// straw in EDX): the bits bounded by 32 * precision, the result cleared,
// bits / 8 + 1 bytes taken from the straw (its slot 2), and the bits of
// the last byte from bits % 8 up cleared. Quirk: one byte more than the
// whole bytes is always taken, so with bits = 32 * precision the byte
// after the number is written (then cleared): the result needs that byte.
void RandomBits(unsigned int * result, Straw * random, int bits, int precision);

// (?) A random number from `minimum` to `maximum`, both included
// (0x5C8E40; the result in ECX, the straw in EDX): RandomBits (in line)
// of the range's bit length until the draw is not above maximum -
// minimum, then the minimum added. The range is a 0x100-byte stack copy
// (here it grows with the precision).
void RandomInRange(unsigned int * result, Straw * random, unsigned int const * minimum, unsigned int const * maximum,
	int precision);

// (?) A number of 0x40 dwords no code reads; its static initializer
// (0x538C10) sets it to 0 (SetNumber, 0x5C6940).
extern unsigned int Unused_A8F7F8[0x40]; // 0xA8F7F8 (?)

// The modular multiplication's state.
extern int ModulusDigits;               // 0xABF59C (?) the modulus' 16-bit digits, (bits + 15) / 16
extern unsigned short ReciprocalLow;    // 0xABF5A0 (?) ReciprocalValue's low 16 bits
extern unsigned int ReciprocalValue[4]; // 0xABF5A4 (?) only the first two are worked out
extern unsigned int Modulus[64];        // 0xABF5B4 (?) the staged modulus
extern unsigned short ReciprocalHigh;   // 0xABF6B4 (?) ReciprocalValue's next 16 bits
extern int ModulusBits;                 // 0xABF6B8 (?) the modulus' bit length
extern unsigned int Product[130];       // 0xABF6BC (?) the double-length product
extern int ReciprocalShift;             // 0xABF8C4 (?) the quotient estimate's shift
extern unsigned int ModulusTop[4];      // 0xABF8C8 (?) the modulus' top 32 bits; only the first two used

} // namespace XMP
