// The two rectangle helpers (drawing/rectclip.h, wave 25a): hand-written
// assembly without source. Expected values come from a Python model of the
// instructions (the outcodes shifted in by `shld` from the four signs and
// `xor $5`, the `jle` after each `sub`; the confine's `neg` / `test`
// pair), over a 640 by 480 area. Covered: inside, each edge crossed, both
// corners out on one side, the far corner exactly on the edge, a width
// clipped to 0, a negative width, a huge negative x; confine inside, at 0,
// on each side, too wide.
// VERIFIES 0x7C5DB0
// VERIFIES 0x7C5E7E
#include "drawing/rectclip.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct Clipped
{
	int X, Y, W, H;  // in
	int Result;      // out
	int OX, OY, OW, OH;
};

void TestClip()
{
	Clipped const cases[] = {
		{10, 20, 100, 50, 0, 10, 20, 100, 50},
		{-30, 20, 100, 50, 1, 0, 20, 70, 50},
		{10, -5, 100, 50, 1, 10, 0, 100, 45},
		{600, 20, 100, 50, 1, 600, 20, 40, 50},
		{10, 450, 100, 50, 1, 10, 450, 100, 30},
		{-10, -10, 700, 500, 1, 0, 0, 640, 480},
		{-200, 20, 100, 50, -1, -200, 20, 100, 50},
		{700, 20, 100, 50, -1, 700, 20, 100, 50},
		{10, 20, 100, 600, 1, 10, 20, 100, 460},
		{641, 20, -100, 50, 1, 641, 20, -100, 50}, // the quirk: right of the area, a negative width
		{0, 0, 640, 480, 0, 0, 0, 640, 480},
		{0, 0, 641, 481, 1, 0, 0, 640, 480},
		{-5, 20, 3, 50, -1, -5, 20, 3, 50},
		{630, 20, 5, 50, 0, 630, 20, 5, 50},
		{640, 20, 0, 50, 0, 640, 20, 0, 50},
		{640, 20, 10, 50, -1, 640, 20, 0, 50}, // the width made 0
		{10, 480, 10, 5, -1, 10, 480, 10, 0},
		{-2147483647, 0, 10, 10, -1, -2147483647, 0, 10, 10},
	};
	for (Clipped const & c : cases) {
		int x = c.X;
		int y = c.Y;
		int w = c.W;
		int h = c.H;
		int const result = RectClip::Clip(&x, &y, &w, &h, 640, 480);
		char what[96];
		std::snprintf(what, sizeof what, "clip (%d, %d, %d, %d)", c.X, c.Y, c.W, c.H);
		Check(what, result == c.Result && x == c.OX && y == c.OY && w == c.OW && h == c.OH);
	}
}

struct Confined
{
	int X, Y, W, H;
	int Result;
	int OX, OY;
};

void TestConfine()
{
	Confined const cases[] = {
		{10, 20, 100, 50, 0, 10, 20},
		{0, 20, 100, 50, 1, 0, 20}, // the quirk: 0 counts as out
		{-30, 20, 100, 50, 1, 0, 20},
		{600, 20, 100, 50, 1, 540, 20},
		{10, 0, 100, 50, 1, 10, 0},
		{10, 450, 100, 50, 1, 10, 430},
		{-5, -5, 100, 50, 1, 0, 0},
		{540, 430, 100, 50, 0, 540, 430},
		{541, 431, 100, 50, 1, 540, 430},
		{10, 20, 700, 50, 1, -60, 20},
	};
	for (Confined const & c : cases) {
		int x = c.X;
		int y = c.Y;
		int const result = RectClip::Confine(&x, &y, c.W, c.H, 640, 480);
		char what[96];
		std::snprintf(what, sizeof what, "confine (%d, %d, %d, %d)", c.X, c.Y, c.W, c.H);
		Check(what, result == c.Result && x == c.OX && y == c.OY);
	}
}

} // namespace

int main()
{
	TestClip();
	TestConfine();
	if (failures == 0) {
		std::printf("w25w_rectclip: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
