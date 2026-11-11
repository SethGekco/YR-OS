// VERIFIES 0x4BBC90 (Drawing::GetColorMode) and
// VERIFIES 0x4BBB00 (Drawing::BuildShadedPalette).
// Expected values worked out by hand: with the 5-6-5 shifts (red right 3,
// left 11; green right 2, left 5; blue right 3, left 0) and three levels
// the scales are 0, 0x10000 and 0x20000 (0x20000 * i / 2); with four
// levels 0, 0xAAAA, 0x15555 and 0x20000.
#include "drawing/drawing.h"

#include <cstdio>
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

} // namespace

int main()
{
	int const savedMode = Drawing::ColorMode;
	Check("GetColorMode: the executable's start value", Drawing::GetColorMode() == -1);
	Drawing::ColorMode = 2;
	Check("GetColorMode: what was stored", Drawing::GetColorMode() == 2);
	Drawing::ColorMode = savedMode;

	int const saved[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;

	static ColorStruct palette[256];
	for (int i = 0; i < 256; ++i) {
		palette[i] = ColorStruct{static_cast<unsigned char>(i), static_cast<unsigned char>(255 - i), 8};
	}
	palette[1] = ColorStruct{100, 200, 40};
	palette[2] = ColorStruct{127, 128, 255};

	// Three levels: black, the colours, twice the colours.
	std::vector<unsigned short> table(3 * 256 + 1, 0xBEEF);
	Drawing::BuildShadedPalette(table.data(), 3, palette);
	bool black = true;
	for (int i = 0; i < 256; ++i) {
		black = black && table[i] == 0;
	}
	Check("three levels: the first row is black", black);
	// (100, 200, 40): red 12 << 11, green 50 << 5, blue 5.
	Check("three levels: the middle row is the colour", table[256 + 1] == ((12 << 11) | (50 << 5) | 5));
	// Entry 0 is (0, 255, 8): green 63 << 5, blue 1.
	Check("three levels: entry 0", table[256 + 0] == ((63 << 5) | 1));
	// Twice (100, 200, 40) is (200, 400 -> 255, 80): 25 << 11, 63 << 5, 10.
	Check("three levels: the last row doubles and cuts at 255", table[512 + 1] == ((25 << 11) | (63 << 5) | 10));
	// Twice (127, 128, 255): 254 stays, 256 -> 255, 510 -> 255: 31, 63, 31.
	Check("three levels: 254 stays, 255 and above is 255", table[512 + 2] == ((31 << 11) | (63 << 5) | 31));
	Check("three levels: nothing past the table", table[768] == 0xBEEF);

	// Four levels: the scales are 0x20000 * i / 3, truncated.
	std::vector<unsigned short> four(4 * 256, 0xBEEF);
	Drawing::BuildShadedPalette(four.data(), 4, palette);
	// (100, 200, 40) * 0xAAAA >> 16 = (66, 133, 26): 8, 33, 3.
	Check("four levels: the second row", four[256 + 1] == ((8 << 11) | (33 << 5) | 3));
	// * 0x15555 >> 16 = (133, 266 -> 255, 53): 16, 63, 6.
	Check("four levels: the third row", four[512 + 1] == ((16 << 11) | (63 << 5) | 6));
	Check("four levels: the last row", four[768 + 1] == ((25 << 11) | (63 << 5) | 10));

	// One level: the colours themselves. None, or fewer: nothing.
	std::vector<unsigned short> one(257, 0xBEEF);
	Drawing::BuildShadedPalette(one.data(), 1, palette);
	Check("one level: the colours as they are", one[1] == ((12 << 11) | (50 << 5) | 5) && one[256] == 0xBEEF);
	std::vector<unsigned short> none(4, 0xBEEF);
	Drawing::BuildShadedPalette(none.data(), 0, palette);
	Drawing::BuildShadedPalette(none.data(), -3, palette);
	Check("no levels: nothing written", none[0] == 0xBEEF);

	// The shift counts are masked to five bits: 35 is 3.
	Drawing::RedShiftRight = 35;
	std::vector<unsigned short> masked(256);
	Drawing::BuildShadedPalette(masked.data(), 1, palette);
	Check("shift counts are masked to five bits", masked[1] == ((12 << 11) | (50 << 5) | 5));

	Drawing::RedShiftLeft = saved[0];
	Drawing::RedShiftRight = saved[1];
	Drawing::GreenShiftLeft = saved[2];
	Drawing::GreenShiftRight = saved[3];
	Drawing::BlueShiftLeft = saved[4];
	Drawing::BlueShiftRight = saved[5];

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
