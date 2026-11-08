// VERIFIES 0x6612C0
// VERIFIES 0x69A310
// VERIFIES 0x6612C0 (ColorStruct::Adjust, here AdjustColor) and VERIFIES
// 0x69A310 (PlayerColorToColorScheme). Adjust values worked out by hand and
// checked with a Python model of the pseudocode; the LUT values are the
// executable's bytes at 0x83ED14.
#include "color/colorscheme.h"
#include "color/colorstruct.h"

#include <cstdio>

namespace {

int failures = 0;

void CheckColor(char const * what, ColorStruct got, int r, int g, int b)
{
	if (got.R != r || got.G != g || got.B != b) {
		std::printf("FAIL %s: got (%d, %d, %d) want (%d, %d, %d)\n", what, got.R, got.G, got.B, r, g, b);
		++failures;
	}
}

void CheckScheme(int input, int want)
{
	int got = PlayerColorToColorScheme(input);
	if (got != want) {
		std::printf("FAIL scheme(%d): got %d want %d\n", input, got, want);
		++failures;
	}
}

} // namespace

int main()
{
	{
		ColorStruct c{0, 0, 0};
		AdjustColor(c, 128, ColorStruct{255, 255, 255});
		CheckColor("half way to white rounds down", c, 127, 127, 127);
	}
	{
		ColorStruct c{200, 100, 50};
		AdjustColor(c, 64, ColorStruct{0, 0, 0});
		CheckColor("quarter way to black, toward zero", c, 150, 75, 38);
	}
	{
		ColorStruct c{10, 20, 30};
		AdjustColor(c, 256, ColorStruct{99, 99, 99});
		CheckColor("ratio 256 is ratio 0", c, 10, 20, 30);
	}
	{
		ColorStruct c{0, 0, 0};
		AdjustColor(c, 255, ColorStruct{255, 0, 0});
		CheckColor("ratio 255 gets to 254", c, 254, 0, 0);
	}
	{
		ColorStruct c{0, 0, 0};
		AdjustColor(c, 0x1FF, ColorStruct{255, 0, 0});
		CheckColor("only the low byte of the ratio counts", c, 254, 0, 0);
	}
	{
		ColorStruct c{255, 0, 128};
		AdjustColor(c, 255, ColorStruct{0, 255, 128});
		CheckColor("mixed directions", c, 1, 254, 128);
	}
	{
		ColorStruct c{100, 100, 100};
		AdjustColor(c, 1, ColorStruct{0, 255, 100});
		CheckColor("tiny ratio", c, 100, 100, 100);
	}

	CheckScheme(0, 3);
	CheckScheme(1, 11);
	CheckScheme(2, 21);
	CheckScheme(3, 29);
	CheckScheme(4, 13);
	CheckScheme(5, 25);
	CheckScheme(6, 17);
	CheckScheme(7, 15);
	CheckScheme(8, 5);
	CheckScheme(-2, 5);
	CheckScheme(9, 9);
	CheckScheme(-1, -1);
	CheckScheme(1000, 1000);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
