// The public-key cipher's two block loops (wave 13b, upper range): the
// block sizes, the short inputs, a tail shorter than a block, and the
// numbers handed to the exponentiation. The exponentiation
// (XMP::ExponentMod 0x5C8500) is converted since wave 14a and runs for
// real with a small RSA key (n = 100003 * 160009 = 0x3B9C1AEBB, e = 65537,
// d = 0x39C5FAAF1); the number setter (0x5C6940) is real. Expected
// ciphertexts from a Python model (pow(m, e, n)); the rest by hand from
// the disassembly.
// VERIFIES 0x632740
// VERIFIES 0x632870
#include "runtime/pkey.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void SetWords(unsigned char * number, unsigned int low, unsigned int high)
{
	unsigned int const words[2] = {low, high};
	std::memcpy(number, words, sizeof(words));
}

// 33 bits: (33 - 1) / 8 = 4 plain bytes, 5 cipher bytes; every 4-byte
// block is below the 34-bit modulus.
PKey MakeKey(unsigned int exponentLow, unsigned int exponentHigh)
{
	PKey key{};
	key.BitPrecision = 33;
	SetWords(key.Modulus, 0xB9C1AEBBu, 0x3u);
	SetWords(key.Exponent, exponentLow, exponentHigh);
	return key;
}

// The two blocks of 1 .. 8 enciphered: 0x04030201 and 0x08070605 to the
// 65537th power modulo n.
unsigned char const Cipher[10] = {39, 19, 187, 58, 0, 237, 199, 164, 179, 2};

void TestEncrypt()
{
	PKey const key = MakeKey(65537, 0);
	Check("sizes", key.PlainBlockSize() == 4 && key.CryptBlockSize() == 5);

	unsigned char plain[11] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
	unsigned char out[16];

	// Shorter than a plain block: 0, nothing written.
	std::memset(out, 0xEE, sizeof(out));
	PKey::ExponentAnswer = 7;
	Check("encrypt: short", key.Encrypt(plain, 3, out) == 0 && out[0] == 0xEE && PKey::ExponentAnswer == 7);

	// 11 bytes: two whole blocks (8 bytes), the 3-byte tail left; each
	// block's number is the 4 bytes then zeros, its answer handed out as
	// 5 bytes.
	Check("encrypt: two blocks", key.Encrypt(plain, 11, out) == 10);
	Check("encrypt: the output", std::memcmp(out, Cipher, 10) == 0 && out[10] == 0xEE);
	Check("encrypt: the last answer kept", PKey::ExponentAnswer == 0);

	// Exactly one block.
	std::memset(out, 0xEE, sizeof(out));
	Check("encrypt: one block", key.Encrypt(plain, 4, out) == 5 && std::memcmp(out, Cipher, 5) == 0 && out[5] == 0xEE);
}

void TestDecrypt()
{
	PKey const key = MakeKey(0x9C5FAAF1u, 0x3u);
	unsigned char crypt[12] = {39, 19, 187, 58, 0, 237, 199, 164, 179, 2, 0x40, 0x41};
	unsigned char out[16];

	// Shorter than a cipher block: 0.
	std::memset(out, 0xEE, sizeof(out));
	Check("decrypt: short", key.Decrypt(crypt, 4, out) == 0 && out[0] == 0xEE);

	// 12 bytes: two 5-byte blocks, each answer's first 4 bytes out; the
	// 2-byte tail left. Each number is the 5 bytes then zeros.
	PKey::ExponentAnswer = 7;
	Check("decrypt: two blocks", key.Decrypt(crypt, 12, out) == 8);
	Check("decrypt: the output", out[0] == 1 && out[3] == 4 && out[4] == 5 && out[7] == 8 && out[8] == 0xEE
		&& PKey::ExponentAnswer == 0);

	// Exactly one block.
	std::memset(out, 0xEE, sizeof(out));
	Check("decrypt: one block", key.Decrypt(crypt, 5, out) == 4 && out[0] == 1 && out[3] == 4 && out[4] == 0xEE);

	// A block not below the modulus (0x2423222120): the exponentiation
	// answers -3 and leaves 1.
	unsigned char const big[5] = {0x20, 0x21, 0x22, 0x23, 0x24};
	Check("decrypt: a block over the modulus", key.Decrypt(big, 5, out) == 4 && out[0] == 1 && out[1] == 0
		&& out[3] == 0 && PKey::ExponentAnswer == -3);
}

} // namespace

int main()
{
	TestEncrypt();
	TestDecrypt();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
