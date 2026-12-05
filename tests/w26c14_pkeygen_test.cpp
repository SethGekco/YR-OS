// The key pair generator PKey::Generate (w26c14, runtime/pkey). Expected
// values from a small Python model of the disassembly (the random draws,
// the sieves' rule that a candidate is passed over once a residue is 0,
// XMP::IsPrime as table lookup, trial division and Fermat's test by 2 and
// 3, the inverse and the round trip by Python's pow), with a scripted
// straw: an optional prefix, then the bytes (state >> 16) & 0xFF of the
// LCG state = state x 1103515245 + 12345.
// VERIFIES 0x632050
#include "runtime/bignumber.h"
#include "runtime/crtrand.h"
#include "runtime/pkey.h"
#include "runtime/straw.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int Failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++Failures;
	}
}

// A straw handing out `Prefix` first, then the LCG's bytes; Used counts
// the bytes handed out.
struct ScriptStraw : Straw
{
	ScriptStraw(std::vector<unsigned char> prefix, unsigned seed) : Prefix(std::move(prefix)), State(seed) {}

	int Get(void * buffer, int length) override
	{
		unsigned char * const out = static_cast<unsigned char *>(buffer);
		for (int i = 0; i < length; ++i) {
			if (Next < Prefix.size()) {
				out[i] = Prefix[Next++];
			} else {
				State = State * 1103515245u + 12345u;
				out[i] = static_cast<unsigned char>((State >> 16) & 0xFF);
			}
			++Used;
		}
		return length;
	}

	std::vector<unsigned char> Prefix;
	std::size_t Next = 0;
	unsigned State;
	int Used = 0;
};

// Whether the 0x40 dwords at `bytes` are `low`, `high`, then zeros.
bool Is(unsigned char const * bytes, unsigned int low, unsigned int high = 0)
{
	unsigned int words[0x40];
	std::memcpy(words, bytes, sizeof(words));
	bool ok = words[0] == low && words[1] == high;
	for (int i = 2; i < 0x40; ++i) {
		ok = ok && words[i] == 0;
	}
	return ok;
}

struct Expected
{
	unsigned int ModulusLow;
	unsigned int ModulusHigh;
	unsigned int InverseLow;
	unsigned int InverseHigh;
	int Bits;
	int Used;
	int NextRand;
};

void Run(char const * name, std::vector<unsigned char> prefix, unsigned seed, int bits, unsigned randSeed,
	Expected const & expected)
{
	ScriptStraw straw(std::move(prefix), seed);
	CRT_srand(randSeed);
	PKey fast;
	PKey slow;
	BigNumber::Borrow = true;
	PKey::Generate(&straw, bits, fast, slow);
	char what[160];
	std::snprintf(what, sizeof(what), "%s: the fast key, 65537 over P x Q", name);
	Check(what, Is(fast.Exponent, 0x10001) && Is(fast.Modulus, expected.ModulusLow, expected.ModulusHigh));
	std::snprintf(what, sizeof(what), "%s: the slow key, the inverse over P x Q", name);
	Check(what, Is(slow.Exponent, expected.InverseLow, expected.InverseHigh)
		&& Is(slow.Modulus, expected.ModulusLow, expected.ModulusHigh));
	std::snprintf(what, sizeof(what), "%s: both precisions the modulus's bits less one", name);
	Check(what, fast.BitPrecision == expected.Bits && slow.BitPrecision == expected.Bits);
	std::snprintf(what, sizeof(what), "%s: the straw's bytes drawn", name);
	Check(what, straw.Used == expected.Used);
	std::snprintf(what, sizeof(what), "%s: one rand per plain byte", name);
	Check(what, CRT_rand() == expected.NextRand);
	std::snprintf(what, sizeof(what), "%s: the last borrow (P - 1) clear", name);
	Check(what, !BigNumber::Borrow);

	// The pair works: a block enciphered with one comes back with the other.
	unsigned char plain[0x100] = {0x12, 0x34, 0x56, 0x78};
	unsigned char crypt[0x100] = {};
	unsigned char back[0x100] = {};
	int const block = fast.PlainBlockSize();
	fast.Encrypt(plain, block, crypt);
	slow.Decrypt(crypt, slow.CryptBlockSize(), back);
	std::snprintf(what, sizeof(what), "%s: a round trip", name);
	Check(what, std::memcmp(plain, back, static_cast<std::size_t>(block)) == 0);
}

} // namespace

int main()
{
	// 20 bits: p from 2^18 to 2^19 - 1, three bytes a draw (18 bits, the
	// third byte's low two kept); the two draws, 328,925 and 335,787,
	// moved on to P = 657,863 and Q = 671,999: N = 442,083,278,137 (39
	// bits), d = 251,925,393,629; four plain bytes.
	Run("20 bits", {}, 12345, 20, 77, Expected{0xEE377D39u, 0x66, 0xA7EC70DDu, 0x3A, 38, 6, 16645});

	// The first draw at the top (FF FF FF: 2^19 - 1, a prime whose 2p + 1
	// is not): moved on by 2 it passes the maximum and is drawn again;
	// then as before.
	Run("20 bits from the top", {0xFF, 0xFF, 0xFF}, 12345, 20, 77,
		Expected{0xEE377D39u, 0x66, 0xA7EC70DDu, 0x3A, 38, 9, 16645});

	// 12 bits, every number below the table's last prime (32,719): once
	// moved on, a prime candidate's residue by itself is 0, so only a first
	// draw can pass. The first draw is 1,029 (prefix 05 00); 1,031 and
	// 2,063 are both prime yet passed over; 34 draws in all give
	// P = 2,207 and Q = 2,819 (N = 6,221,533, 23 bits; d = 4,502,669).
	Run("12 bits", {0x05, 0x00}, 999, 12, 5, Expected{0x5EEEDD, 0, 0x44B48D, 0, 22, 68, 12255});

	return Failures == 0 ? 0 : 1;
}
