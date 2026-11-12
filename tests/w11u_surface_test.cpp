// VERIFIES 0x7BA610 (XSurface::DrawLineEx(RectangleStruct *, Point2D *, Point2D *, COLORREF))
//
// Expected values by hand, read off the disassembly: which pixels each line
// sets (drawn below as rows of '#' and '.'), worked through the Bresenham
// loops step by step (the error starts at 2 * minor - major, a step is taken
// when it is above 0, and the loop runs major times, so the far end is never
// drawn), the low byte or low word of the colour, and the lock count after
// a lock that gave no pointer.
#include "graphics/surface.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned char block1[8 * 6];
unsigned char block2[8 * 6 * 2];

// The surface's pixels as rows of '#' (set) and '.' (zero), joined by '/'.
std::string Picture(BSurface & surface, int width, int height, int bytesPerPixel)
{
	unsigned char const * const base = bytesPerPixel == 1 ? block1 : block2;
	std::string out;
	for (int y = 0; y < height; ++y) {
		if (y != 0) {
			out += '/';
		}
		for (int x = 0; x < width; ++x) {
			bool set = false;
			for (int b = 0; b < bytesPerPixel; ++b) {
				set = set || base[(y * width + x) * bytesPerPixel + b] != 0;
			}
			out += set ? '#' : '.';
		}
	}
	(void)surface;
	return out;
}

bool Line(BSurface & surface, RectangleStruct const & clip, int x1, int y1, int x2, int y2, unsigned color)
{
	std::memset(block1, 0, sizeof block1);
	std::memset(block2, 0, sizeof block2);
	Point2D const from{x1, y1};
	Point2D const to{x2, y2};
	return surface.DrawLineEx(&clip, &from, &to, color);
}

void Test()
{
	BSurface bytes(8, 6, 1, block1);
	RectangleStruct const whole{0, 0, 8, 6};

	// A row, either way round: every pixel, both ends, the colour's low
	// byte.
	Check("row: true", Line(bytes, whole, 1, 2, 5, 2, 0x1234ABu));
	Check("row: 1..5 of row 2", Picture(bytes, 8, 6, 1) == "......../......../.#####../......../......../........");
	Check("row: the low byte", block1[2 * 8 + 1] == 0xAB && block1[2 * 8 + 5] == 0xAB);
	Check("row: unlocked again", !bytes.IsLocked());
	Line(bytes, whole, 5, 2, 1, 2, 0x11u);
	Check("row backwards: the same pixels", Picture(bytes, 8, 6, 1) == "......../......../.#####../......../......../........");

	// A column drawn upward from the lower end (it is the left end too).
	Line(bytes, whole, 3, 4, 3, 1, 0x22u);
	Check("column: rows 1..4", Picture(bytes, 8, 6, 1) == "......../...#..../...#..../...#..../...#..../........");

	// Along the row, (0,0) to (4,2): error 0, 4, 0, 4: steps after the
	// second and fourth pixels; (4,2) itself is not drawn.
	Line(bytes, whole, 0, 0, 4, 2, 0x33u);
	Check("x-major down: four pixels, not the end", Picture(bytes, 8, 6, 1) == "##....../..##..../......../......../......../........");
	// Upward: (0,3) to (4,1).
	Line(bytes, whole, 0, 3, 4, 1, 0x33u);
	Check("x-major up", Picture(bytes, 8, 6, 1) == "......../......../..##..../##....../......../........");
	// From the right end: swapped to start at the left.
	Line(bytes, whole, 4, 2, 0, 0, 0x33u);
	Check("x-major given right to left", Picture(bytes, 8, 6, 1) == "##....../..##..../......../......../......../........");

	// Along the column, (1,0) to (2,3): error -1, 1, -3: one step across
	// after the second pixel; (2,3) not drawn.
	Line(bytes, whole, 1, 0, 2, 3, 0x44u);
	Check("y-major: three pixels, not the end", Picture(bytes, 8, 6, 1) == ".#....../.#....../..#...../......../......../........");

	// A diagonal (dx == |dy|) takes the column loop: the error is 3 at
	// every test, so every pixel steps across; the end is left out.
	Line(bytes, whole, 0, 0, 3, 3, 0x55u);
	Check("diagonal: three pixels", Picture(bytes, 8, 6, 1) == "#......./.#....../..#...../......../......../........");

	// The points are relative to the clip's corner and clipped to it
	// (right edge exclusive): (0,0)-(5,0) in {2,1,4,3} is (2,1)-(5,1).
	RectangleStruct const clip{2, 1, 4, 3};
	Check("clipped row: true", Line(bytes, clip, 0, 0, 5, 0, 0x66u));
	Check("clipped row: 2..5 of row 1", Picture(bytes, 8, 6, 1) == "......../..####../......../......../......../........");

	// Wholly outside: false, nothing drawn, no lock taken.
	Check("outside: false", !Line(bytes, whole, 10, 10, 12, 10, 0x77u));
	Check("outside: nothing", Picture(bytes, 8, 6, 1) == "......../......../......../......../......../........");
	Check("outside: not locked", !bytes.IsLocked());

	// Two bytes a pixel: the colour's low word; the row loop and the
	// column offsets move two bytes a pixel.
	BSurface words(8, 6, 2, block2);
	Line(words, whole, 1, 0, 2, 0, 0xABCD1234u);
	Check("words row: the low word", block2[2] == 0x34 && block2[3] == 0x12 && block2[4] == 0x34 && block2[5] == 0x12
		&& block2[0] == 0 && block2[6] == 0);
	Line(words, whole, 1, 0, 2, 3, 0x0101u);
	Check("words y-major", Picture(words, 8, 6, 2) == ".#....../.#....../..#...../......../......../........");
	Line(words, whole, 6, 5, 6, 3, 0x0101u);
	Check("words column", Picture(words, 8, 6, 2) == "......../......../......../......#./......#./......#.");

	// An XSurface has no pixels: the lock gives null, the answer is false
	// and the lock is not given back.
	XSurface none(8, 6);
	Point2D const a{0, 0};
	Point2D const b{3, 0};
	Check("no pixels: false", !none.DrawLineEx(&whole, &a, &b, 1u));
	Check("no pixels: still locked once", none.LockLevel == 1);
}

} // namespace

int main()
{
	Test();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
