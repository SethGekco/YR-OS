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

class Straw;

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

	// (?) A key pair made (0x632050, a __fastcall: `random` in ECX, `bits`
	// in EDX, the keys on the stack; nothing calls it). Two safe primes P
	// and Q are drawn: each an odd number from `random` between
	// 1 << (bits - 2) and (1 << (bits - 1)) - 1 (BigNumber::RandomOdd, both
	// shifts by the low 16 bits of the difference), then moved on by 2
	// (with 2p + 1 by 4) until p and 2p + 1 both pass the sieves
	// (PrimeSieve, made from each, moved on with them) and XMP::IsPrime;
	// one that passes the maximum draws again; the prime is 2p + 1.
	// Quirk: a sieve moved on flags a number any prime of its table
	// divides, the number itself included, so a candidate (or 2p + 1) up
	// to 32,719 passes only as the first of its draw. Then
	// `fast` gets the exponent 65537 (0x10001), `slow` its inverse modulo
	// (P - 1)(Q - 1) (BigNumber::Inverse), both the modulus P x Q and the
	// bits of the modulus less one (the products by XMP::SignedMultiply,
	// their answers to ExponentAnswer; the two decrements' borrows to
	// BigNumber::Borrow). A block of PlainBlockSize bytes of CRT_rand
	// (each its low byte) enciphered with `fast` and deciphered with
	// `slow` in place must come back the same, else everything again.
	// Quirk: a modulus of 9 bits or fewer (a plain block of 0 bytes) never
	// ends Encrypt. Named by behavior.
	static void Generate(Straw * random, int bits, PKey & fast, PKey & slow);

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
