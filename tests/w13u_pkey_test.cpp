// The public-key cipher's two block loops (wave 13b, upper range): the
// block sizes, the short inputs, a tail shorter than a block, and what the
// exponentiation (0x5C8500, pending) is handed. The number setter
// (0x5C6940, pending) and the exponentiation are handlers: the setter
// does what its 21 bytes do, the exponentiation answers each byte of the
// base plus 0x10 (a stand-in, so the copies around it are seen).
// Expected values by hand from the disassembly.
// VERIFIES 0x632740
// VERIFIES 0x632870
#include "runtime/pending.h"
#include "runtime/pkey.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct Recorder
{
	int Sets = 0;
	int Powers = 0;
	std::vector<std::vector<unsigned char>> Bases; // the first 16 bytes of each base
	unsigned int const * Exponent = nullptr;
	unsigned int const * Modulus = nullptr;
	int Precision = 0;
};

Recorder record;

void Install()
{
	Pending::Install(0x5C6940, [](unsigned int * number, unsigned int value, int precision) {
		++record.Sets;
		std::memset(number, 0, static_cast<std::size_t>(precision) * 4);
		number[0] = value;
	});
	Pending::Install(0x5C8500, [](unsigned int * answer, unsigned int const * base, unsigned int const * exponent,
		unsigned int const * modulus, int precision) {
		++record.Powers;
		unsigned char const * bytes = reinterpret_cast<unsigned char const *>(base);
		record.Bases.emplace_back(bytes, bytes + 16);
		record.Exponent = exponent;
		record.Modulus = modulus;
		record.Precision = precision;
		unsigned char * out = reinterpret_cast<unsigned char *>(answer);
		for (int i = 0; i < 0x100; ++i) {
			out[i] = static_cast<unsigned char>(bytes[i] + 0x10);
		}
		return 0x1234 + record.Powers;
	});
}

void Reset()
{
	record = Recorder{};
}

void TestEncrypt()
{
	PKey key{};
	key.BitPrecision = 33; // (33 - 1) / 8 = 4 plain bytes, 5 cipher bytes
	Check("sizes", key.PlainBlockSize() == 4 && key.CryptBlockSize() == 5);

	unsigned char plain[11] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
	unsigned char out[16];

	// Shorter than a plain block: 0, nothing called.
	Reset();
	std::memset(out, 0xEE, sizeof(out));
	Check("encrypt: short", key.Encrypt(plain, 3, out) == 0 && record.Sets == 0 && record.Powers == 0 && out[0] == 0xEE);

	// 11 bytes: two whole blocks (8 bytes), the 3-byte tail left; each
	// block's number is the 4 bytes then zeros, its answer handed out as
	// 5 bytes (the fifth is the zero byte's answer, 0x10).
	Reset();
	PKey::ExponentAnswer = 0;
	Check("encrypt: two blocks", key.Encrypt(plain, 11, out) == 10 && record.Powers == 2 && record.Sets == 4);
	Check("encrypt: the numbers", record.Bases[0][0] == 1 && record.Bases[0][3] == 4 && record.Bases[0][4] == 0
		&& record.Bases[1][0] == 5 && record.Bases[1][3] == 8 && record.Bases[1][4] == 0);
	Check("encrypt: the key's halves", record.Modulus == reinterpret_cast<unsigned int const *>(key.Modulus)
		&& record.Exponent == reinterpret_cast<unsigned int const *>(key.Exponent) && record.Precision == 0x40);
	Check("encrypt: the output", out[0] == 0x11 && out[3] == 0x14 && out[4] == 0x10 && out[5] == 0x15
		&& out[8] == 0x18 && out[9] == 0x10 && out[10] == 0xEE);
	Check("encrypt: the last answer kept", PKey::ExponentAnswer == 0x1236);

	// Exactly one block.
	Reset();
	Check("encrypt: one block", key.Encrypt(plain, 4, out) == 5 && record.Powers == 1);
}

void TestDecrypt()
{
	PKey key{};
	key.BitPrecision = 33;
	unsigned char crypt[12] = {0x20, 0x21, 0x22, 0x23, 0x24, 0x30, 0x31, 0x32, 0x33, 0x34, 0x40, 0x41};
	unsigned char out[16];

	// Shorter than a cipher block: 0, the setter still called once first.
	Reset();
	std::memset(out, 0xEE, sizeof(out));
	Check("decrypt: short", key.Decrypt(crypt, 4, out) == 0 && record.Sets == 1 && record.Powers == 0 && out[0] == 0xEE);

	// 12 bytes: two 5-byte blocks, each answer's first 4 bytes out; the
	// 2-byte tail left. Each number is the 5 bytes then zeros.
	Reset();
	Check("decrypt: two blocks", key.Decrypt(crypt, 12, out) == 8 && record.Powers == 2 && record.Sets == 5);
	Check("decrypt: the numbers", record.Bases[0][0] == 0x20 && record.Bases[0][4] == 0x24 && record.Bases[0][5] == 0
		&& record.Bases[1][0] == 0x30 && record.Bases[1][4] == 0x34 && record.Bases[1][5] == 0);
	Check("decrypt: the output", out[0] == 0x30 && out[3] == 0x33 && out[4] == 0x40 && out[7] == 0x43 && out[8] == 0xEE);
	Check("decrypt: the key's halves", record.Modulus == reinterpret_cast<unsigned int const *>(key.Modulus)
		&& record.Exponent == reinterpret_cast<unsigned int const *>(key.Exponent));

	// Exactly one block.
	Reset();
	Check("decrypt: one block", key.Decrypt(crypt, 5, out) == 4 && record.Powers == 1 && record.Sets == 3);
}

} // namespace

int main()
{
	Install();
	TestEncrypt();
	TestDecrypt();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
