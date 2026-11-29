// The delta sound decoder (audio/deltasound.h, wave 25a): hand-written
// assembly without source, tested over small buffers. Expected values come
// from a Python model of the instructions (register by register: the code
// split by `shl` / `shr`, the byte adds and their carry with the step's
// sign, the samples gathered in EDX by `ror`), with the step tables read
// from the executable's bytes. Covered: each kind of code (2-bit and 4-bit
// runs, the 5-bit delta, raw bytes, a fill), holding at 0 and at 0xFF, the
// delta wrapping, the count of bytes read, a code written whole past the
// size, and the null and empty cases. Under Fixes: the code that does not
// fit.
// VERIFIES 0x7C5BC0
#include "audio/deltasound.h"

#include "runtime/fixes.h"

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

unsigned char Out[64];

// The codes decoded into Out (filled with 0xEE first) for `size` bytes:
// whether the count read is `read` and Out starts with `want` then two
// bytes untouched.
bool Decoded(std::vector<unsigned char> codes, int size, int read, std::vector<unsigned char> want)
{
	codes.resize(codes.size() + 8, 0);
	std::memset(Out, 0xEE, sizeof Out);
	int const got = DeltaSound::Decompress(codes.data(), Out, size);
	want.push_back(0xEE);
	want.push_back(0xEE);
	return got == read && std::memcmp(Out, want.data(), want.size()) == 0;
}

void TestKinds()
{
	Check("tables", DeltaSound::TwoBitSteps[0] == -2 && DeltaSound::TwoBitSteps[3] == 1
		&& DeltaSound::FourBitSteps[0] == -9 && DeltaSound::FourBitSteps[8] == 0 && DeltaSound::FourBitSteps[15] == 8);
	// 2 with bit 5: +3, -1, -16, +15 from 0x80.
	Check("5-bit deltas", Decoded({0xA3, 0xBF, 0xB0, 0xAF}, 4, 4, {0x83, 0x82, 0x72, 0x81}));
	// The delta wraps: a raw 5, then 5 - 16 is 0xF5 and 0xF5 + 15 is 4.
	Check("5-bit delta wraps", Decoded({0x80, 0x05, 0xB0, 0xAF}, 3, 4, {0x05, 0xF5, 0x04}));
	// 2 without bit 5: three raw bytes, then +1 from the last of them.
	Check("raw bytes", Decoded({0x82, 0x11, 0x22, 0x33, 0xA1}, 4, 5, {0x11, 0x22, 0x33, 0x34}));
	Check("raw bytes, even count", Decoded({0x81, 0x44, 0x55}, 2, 3, {0x44, 0x55}));
	// 1: two bytes of 4-bit codes (F, 8, 7, 0), then a fill of two.
	Check("4-bit codes and a fill", Decoded({0x41, 0x8F, 0x07, 0xC1}, 6, 4, {0x88, 0x88, 0x87, 0x7E, 0x7E, 0x7E}));
	// 0: one byte of 2-bit codes (0, 1, 2, 3), then two (3, 2, 1, 0 and
	// four 3s).
	Check("2-bit codes", Decoded({0x00, 0xE4, 0x01, 0x1B, 0xFF}, 12, 5, {0x7E, 0x7D, 0x7D, 0x7E, 0x7F, 0x7F, 0x7E,
		0x7C, 0x7D, 0x7E, 0x7F, 0x80}));
	// 3: four copies of 0x80, +2, one copy.
	Check("fills", Decoded({0xC3, 0xA2, 0xC0}, 6, 3, {0x80, 0x80, 0x80, 0x80, 0x82, 0x82}));
	// Held at 0: from 2, -9 twice, then -2 eight times.
	Check("held at 0", Decoded({0x85, 0, 0, 0, 0, 0, 0x02, 0x40, 0x00, 0x01, 0x00, 0x00}, 16, 12, {0x00, 0x00,
		0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}));
	// Held at 0xFF: from 0xFC, +8 twice, then +1 four times.
	Check("held at 0xFF", Decoded({0x80, 0xFC, 0x40, 0xFF, 0x00, 0xFF}, 7, 6, {0xFC, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
		0xFF}));
}

void TestEdges()
{
	if constexpr (!Fixes::Enabled) {
		// A code's samples written whole past the size: four bytes of 2-bit
		// codes (sixteen samples) for a size of 1.
		Check("written whole past the size", Decoded({0x03, 0x00, 0x00, 0x00, 0x00}, 1, 5, {0x7E, 0x7C, 0x7A, 0x78,
			0x76, 0x74, 0x72, 0x70, 0x6E, 0x6C, 0x6A, 0x68, 0x66, 0x64, 0x62, 0x60}));
	}
	Check("a size of 0", Decoded({0x80, 0x11}, 0, 0, {}));
	Check("a negative size", Decoded({0x80, 0x11}, -1, 0, {}));
	unsigned char const codes[2] = {0x80, 0x11};
	Check("no source", DeltaSound::Decompress(nullptr, Out, 4) == 0);
	Check("no dest", DeltaSound::Decompress(codes, nullptr, 4) == 0);
}

void TestFixes()
{
	if constexpr (Fixes::Enabled) {
		Check("fix: the code that does not fit left", Decoded({0xA3, 0x03, 0x00, 0x00, 0x00, 0x00}, 5, 1, {0x83}));
	}
}

} // namespace

int main()
{
	TestKinds();
	TestEdges();
	TestFixes();
	if (failures == 0) {
		std::printf("w25w_deltasound: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
