#pragma once

// (?) A key of the public-key cipher the archives' Blowfish keys are sent
// under (0x204 bytes): two numbers of 0x40 dwords and the precision in
// bits. The block helpers are inlined everywhere in the executable. Named
// by behavior; the two numbers' names follow the arguments the cipher's
// exponentiation (XMP::ExponentMod 0x5C8500, runtime/xmp.h) is given (?). MixFileClass::ArchiveKey
// (0x886980) is the game's one key.
// (?) A number of `precision` dwords set to `value`: every dword zeroed,
// then the first one the value. A __fastcall in the executable (the
// number in ECX, the value in EDX). Named by behavior.
void SetNumber(unsigned int * number, unsigned int value, int precision);

class PKey
{
public:
	// Both numbers set to 0 (SetNumber) and BitPrecision 0. Inlined: the
	// ArchiveKey initializer 0x40D9C0 and INIClass::GetPKey 0x52A670.
	PKey();

	// (?) A key made from two DER INTEGERs (0x631F60, a __thiscall, the
	// arguments on the stack): both numbers zeroed (SetNumber), the
	// modulus decoded from `modulus` and the exponent from `exponent`
	// (XMP::DecodeInteger over 0x40 dwords each), then BitPrecision the
	// modulus's bit length less one. Westwood's PKey(exponent, modulus).
	PKey(void const * exponent, void const * modulus);

	// (?) The exponent from a DER INTEGER (0x632030; XMP::DecodeInteger
	// over 0x40 dwords). Named by behavior.
	void DecodeExponent(void const * der);

	// (?) The modulus from a DER INTEGER (0x632000), then BitPrecision: its
	// bit length less one. Named by behavior.
	void DecodeModulus(void const * der);

	// (?) The modulus (0x631FC0) or the exponent (0x631FE0) as a DER
	// INTEGER into `buffer` (XMP::EncodeInteger over 0x40 dwords); no
	// buffer writes nothing and answers 0. Answers the bytes written.
	// INIClass::PutPKey's encoders. Westwood's Encode_Modulus and
	// Encode_Exponent.
	int EncodeModulus(void * buffer) const;
	int EncodeExponent(void * buffer) const;

	// Enciphers `length` bytes from `source` into `dest`, a plain block
	// at a time; the answer is the number of bytes written.
	int Encrypt(void const * source, int length, void * dest) const;

	// Deciphers `length` bytes from `source` into `dest`, a cipher block
	// at a time; the answer is the number of bytes written (0 when
	// `length` is shorter than one block).
	int Decrypt(void const * source, int length, void * dest) const;

	// Bytes of plain text per block: (bits - 1) / 8, rounded toward zero.
	int PlainBlockSize() const { return (BitPrecision - 1) / 8; }

	// Bytes of cipher text per block: one more.
	int CryptBlockSize() const { return PlainBlockSize() + 1; }

	unsigned char Modulus[0x100];  // +0x000 (?)
	unsigned char Exponent[0x100]; // +0x100 (?)
	int BitPrecision;              // +0x200 (?)

	// 0xA8F8F8 (?): the exponentiation's (0x5C8500) answer of the last
	// block either way; written by Encrypt, Decrypt and
	// BigNumber::operator* (0x632B20, runtime/bignumber.h), read nowhere.
	static int ExponentAnswer;
};
static_assert(sizeof(PKey) == 0x204);
