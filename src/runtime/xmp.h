#pragma once

// (?) The big-number routines of the public-key cipher (PKey, runtime/
// pkey.h): numbers are arrays of `precision` dwords, the least significant
// first; several routines work on them as 16-bit digits (two a dword, the
// low one first). The modular multiplication keeps its state in globals:
// the modulus copied by StageModulus, a 32-bit reciprocal of its top that
// estimates each quotient digit, and the double-length product. Every name
// here is chosen by behavior (YRpp has none of them).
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
