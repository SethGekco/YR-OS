// VERIFIES 0x421B60 (Drawing::Intersect) and VERIFIES 0x487F40
// (Drawing::Union). Expected rectangles worked out by hand from the
// pseudocode, including Union's extra pixel.
#include "drawing/drawing.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, RectangleStruct const & got, int x, int y, int w, int h)
{
	if (got.X != x || got.Y != y || got.Width != w || got.Height != h) {
		std::printf("FAIL %s: got (%d,%d,%d,%d) want (%d,%d,%d,%d)\n", what,
			got.X, got.Y, got.Width, got.Height, x, y, w, h);
		++failures;
	}
}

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
	RectangleStruct out{};
	RectangleStruct const frame{0, 0, 100, 100};

	int deltaLeft = 0;
	int deltaTop = 0;
	Drawing::Intersect(&out, frame, RectangleStruct{50, 50, 100, 100}, &deltaLeft, &deltaTop);
	Check("intersect: overlap at the corner", out, 50, 50, 50, 50);
	Check("intersect: no move", deltaLeft == 0 && deltaTop == 0);

	Drawing::Intersect(&out, frame, RectangleStruct{-20, -10, 50, 50}, &deltaLeft, &deltaTop);
	Check("intersect: clipped at the origin", out, 0, 0, 30, 40);
	Check("intersect: deltas take the move", deltaLeft == -20 && deltaTop == -10);

	Drawing::Intersect(&out, frame, RectangleStruct{-20, -10, 50, 50}, nullptr, nullptr);
	Check("intersect: null deltas", out, 0, 0, 30, 40);

	Drawing::Intersect(&out, frame, RectangleStruct{200, 0, 10, 10}, nullptr, nullptr);
	Check("intersect: apart", out, 0, 0, 0, 0);

	Drawing::Intersect(&out, frame, RectangleStruct{0, 100, 10, 10}, nullptr, nullptr);
	Check("intersect: touching is apart", out, 0, 0, 0, 0);

	Drawing::Intersect(&out, RectangleStruct{0, 0, 0, 100}, RectangleStruct{0, 0, 10, 10}, nullptr, nullptr);
	Check("intersect: empty first", out, 0, 0, 0, 0);

	Drawing::Intersect(&out, frame, RectangleStruct{10, 10, 0, 10}, nullptr, nullptr);
	Check("intersect: empty second", out, 0, 0, 0, 0);

	Drawing::Intersect(&out, frame, RectangleStruct{10, 10, 20, 20}, nullptr, nullptr);
	Check("intersect: inside", out, 10, 10, 20, 20);

	Drawing::Union(&out, RectangleStruct{0, 0, 10, 10}, RectangleStruct{5, 5, 10, 10});
	Check("union: quirk adds a pixel right and down", out, 0, 0, 16, 16);

	Drawing::Union(&out, RectangleStruct{0, 0, 10, 10}, RectangleStruct{-5, -5, 3, 3});
	Check("union: grows left and up exactly", out, -5, -5, 15, 15);

	Drawing::Union(&out, RectangleStruct{0, 0, 10, 10}, RectangleStruct{2, 2, 3, 3});
	Check("union: contained second", out, 0, 0, 10, 10);

	Drawing::Union(&out, RectangleStruct{0, 0, 0, 10}, RectangleStruct{5, 5, 10, 10});
	Check("union: empty first gives the second", out, 5, 5, 10, 10);

	Drawing::Union(&out, RectangleStruct{1, 2, 3, 4}, RectangleStruct{5, 5, 10, 0});
	Check("union: empty second gives the first", out, 1, 2, 3, 4);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
