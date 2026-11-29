// The bounded LCW decoder without the relative form (movie/lcw.h,
// LCW_Uncompress_Absolute, wave 25a): hand-written assembly without source,
// tested over small buffers. Expected values come from a Python model of
// the instructions (register by register, EAX's high half kept from the
// count left). Covered: literals, a short copy (overlapping too), an
// absolute copy, a fill, a long absolute copy, each count held to what is
// left, a size of 0, the command 0x00; with 64 KB or more
// left, a short copy and an absolute copy reaching 64 KB further (the
// buffers big enough that it stays inside them). Under Fixes: those two
// read at their own offsets, and a negative size.
// VERIFIES 0x7C8110
#include "movie/lcw.h"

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

bool Decoded(std::vector<unsigned char> source, int size, int written, std::vector<unsigned char> want)
{
	source.resize(source.size() + 8, 0);
	std::memset(Out, 0xEE, sizeof Out);
	int const got = LCW_Uncompress_Absolute(source.data(), Out, size);
	want.push_back(0xEE);
	want.push_back(0xEE);
	return got == written && std::memcmp(Out, want.data(), want.size()) == 0;
}

void TestCommands()
{
	Check("literals and a short copy", Decoded({0x83, 0x41, 0x42, 0x43, 0x20, 0x03, 0x80}, 32, 8, {0x41, 0x42, 0x43,
		0x41, 0x42, 0x43, 0x41, 0x42}));
	Check("an overlapping short copy", Decoded({0x82, 0x61, 0x62, 0x00, 0x01, 0x80}, 32, 5, {0x61, 0x62, 0x62, 0x62,
		0x62}));
	Check("an absolute copy", Decoded({0x84, 1, 2, 3, 4, 0xC1, 0x01, 0x00, 0x80}, 32, 8, {1, 2, 3, 4, 2, 3, 4, 2}));
	Check("a fill", Decoded({0xFE, 0x05, 0x00, 0x7A, 0x80}, 32, 5, {0x7A, 0x7A, 0x7A, 0x7A, 0x7A}));
	Check("a long absolute copy", Decoded({0x83, 9, 8, 7, 0xFF, 0x06, 0x00, 0x00, 0x00, 0x80}, 32, 9, {9, 8, 7, 9, 8,
		7, 9, 8, 7}));
	Check("literals held to the size", Decoded({0x85, 1, 2, 3, 4, 5, 0x80}, 3, 3, {1, 2, 3}));
	Check("a fill held", Decoded({0xFE, 0x10, 0x00, 0x33}, 4, 4, {0x33, 0x33, 0x33, 0x33}));
	Check("a short copy held", Decoded({0x82, 0x61, 0x62, 0x70, 0x01}, 5, 5, {0x61, 0x62, 0x62, 0x62, 0x62}));
	Check("an absolute copy held", Decoded({0x82, 1, 2, 0xC5, 0x00, 0x00}, 6, 6, {1, 2, 1, 2, 1, 2}));
	Check("a size of 0", Decoded({0x83, 1, 2, 3}, 0, 0, {}));
	// The command 0x00 is a short copy of 3 (from 2 back here); there is no
	// relative form to mark (a first byte of 0 would copy from before the
	// buffer).
	Check("0x00 is a short copy", Decoded({0x82, 5, 6, 0x00, 0x02, 0x80}, 32, 5, {5, 6, 5, 6, 5}));
}

void TestHighHalf()
{
	// 0x18000 left: the absolute copy's place 0x0010 reads 0x10010 on (the
	// default build), or 0x0010 (fixed).
	std::vector<unsigned char> big(0x20000, 0xEE);
	for (int i = 0; i < 16; ++i) {
		big[0x10010 + i] = static_cast<unsigned char>(0x50 + i);
		big[0x10 + i] = static_cast<unsigned char>(0x30 + i);
	}
	unsigned char const absolute[] = {0xC1, 0x10, 0x00, 0x80, 0, 0, 0, 0};
	int const written = LCW_Uncompress_Absolute(absolute, big.data(), 0x18000);
	if constexpr (Fixes::Enabled) {
		Check("high half, absolute (fixed): at the place", written == 4 && big[0] == 0x30 && big[3] == 0x33);
	} else {
		Check("high half, absolute: 64 KB on", written == 4 && big[0] == 0x50 && big[1] == 0x51 && big[2] == 0x52
			&& big[3] == 0x53 && big[4] == 0xEE);
	}

	// Fills to 0x10011 (0xAA at 0 .. 0xF), then a short copy of 3 from
	// 0x11 back with 0x1FFEF left: from 0 (the default build), or from
	// 0x10000 (fixed).
	std::vector<unsigned char> wide(0x30000, 0xEE);
	unsigned char const shortCopy[] = {0xFE, 0x10, 0x00, 0xAA, 0xFE, 0xFF, 0xFF, 0x11, 0xFE, 0x02, 0x00, 0x11, 0x00,
		0x11, 0x80, 0, 0, 0, 0, 0, 0, 0, 0};
	int const made = LCW_Uncompress_Absolute(shortCopy, wide.data(), 0x30000);
	if constexpr (Fixes::Enabled) {
		Check("high half, short (fixed): from its offset", made == 0x10014 && wide[0x10011] == 0x11
			&& wide[0x10013] == 0x11);
	} else {
		Check("high half, short: 64 KB further back", made == 0x10014 && wide[0x10011] == 0xAA
			&& wide[0x10012] == 0xAA && wide[0x10013] == 0xAA && wide[0x10014] == 0xEE);
	}
}

void TestFixes()
{
	if constexpr (Fixes::Enabled) {
		Check("fix: a negative size", Decoded({0x83, 1, 2, 3, 0x80}, -1, 0, {}));
	}
}

} // namespace

int main()
{
	TestCommands();
	TestHighHalf();
	TestFixes();
	if (failures == 0) {
		std::printf("w25w_lcwabsolute: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
