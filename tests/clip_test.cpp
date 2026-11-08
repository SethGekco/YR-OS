// VERIFIES 0x7BBE20
// VERIFIES 0x7BC2B0
// VERIFIES 0x7BBE20 (Drawing::BlitClip) and 0x7BC2B0 (Line_In_Bounds).
// Expected values worked out by hand from the pseudocode (the clipping
// cases step by step in the comments).
#include "drawing/clip.h"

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

bool Same(RectangleStruct const & r, int x, int y, int w, int h)
{
	return r.X == x && r.Y == y && r.Width == w && r.Height == h;
}

} // namespace

int main()
{
	// BlitClip, same size: src {-5,-3,20,10} in 100x100, dest {10,10,20,10}
	// in 30x15. src.X < 0: dest.X 15, dest.W 15, src {0,-3,15,10};
	// src.Y < 0: dest.Y 13, dest.H 7, src {0,0,15,7}; no source overflow;
	// dest right edge: 15 - 30 + 15 = 0, nothing; dest bottom edge:
	// 13 - 15 + 7 = 5 -> dest.H 2, src.H 2.
	{
		RectangleStruct src{-5, -3, 20, 10};
		RectangleStruct srcBounds{0, 0, 100, 100};
		RectangleStruct dest{10, 10, 20, 10};
		RectangleStruct destBounds{0, 0, 30, 15};
		bool ok = Drawing::BlitClip(src, srcBounds, dest, destBounds);
		Check("same size: visible", ok);
		Check("same size: src", Same(src, 0, 0, 15, 2));
		Check("same size: dest", Same(dest, 15, 13, 15, 2));
	}
	// The source bounds' origin is ignored: only Width/Height clip.
	{
		RectangleStruct src{35, 0, 10, 10};
		RectangleStruct srcBounds{30, 30, 40, 40};
		RectangleStruct dest{0, 0, 10, 10};
		RectangleStruct destBounds{0, 0, 100, 100};
		bool ok = Drawing::BlitClip(src, srcBounds, dest, destBounds);
		Check("source origin ignored: visible", ok);
		Check("source origin ignored: src clipped by width only", Same(src, 35, 0, 5, 10));
		Check("source origin ignored: dest follows", Same(dest, 0, 0, 5, 10));
	}
	// Entirely outside: 50 - 40 + 10 = 20 over -> widths go negative.
	{
		RectangleStruct src{50, 0, 10, 10};
		RectangleStruct srcBounds{0, 0, 40, 40};
		RectangleStruct dest{0, 0, 10, 10};
		RectangleStruct destBounds{0, 0, 100, 100};
		bool ok = Drawing::BlitClip(src, srcBounds, dest, destBounds);
		Check("outside: nothing left", !ok);
		Check("outside: widths negative", src.Width == -10 && dest.Width == -10);
	}
	// Different sizes: each rectangle is intersected with its bounds.
	{
		RectangleStruct src{5, 5, 10, 10};
		RectangleStruct srcBounds{0, 0, 8, 8};
		RectangleStruct dest{0, 0, 4, 4};
		RectangleStruct destBounds{2, 2, 10, 10};
		bool ok = Drawing::BlitClip(src, srcBounds, dest, destBounds);
		Check("different sizes: visible", ok);
		Check("different sizes: src", Same(src, 5, 5, 3, 3));
		Check("different sizes: dest", Same(dest, 2, 2, 2, 2));
	}
	{
		RectangleStruct src{20, 20, 10, 10};
		RectangleStruct srcBounds{0, 0, 8, 8};
		RectangleStruct dest{0, 0, 4, 4};
		RectangleStruct destBounds{0, 0, 10, 10};
		bool ok = Drawing::BlitClip(src, srcBounds, dest, destBounds);
		Check("different sizes, no overlap: nothing left", !ok);
		Check("different sizes, no overlap: src zeroed", Same(src, 0, 0, 0, 0));
	}

	// Line_In_Bounds against {0,0,100,100} (right and bottom exclusive).
	RectangleStruct bounds{0, 0, 100, 100};
	{
		Point2D a{10, 10};
		Point2D b{20, 30};
		Check("line inside", Line_In_Bounds(&a, &b, &bounds) && a.X == 10 && a.Y == 10 && b.X == 20 && b.Y == 30);
	}
	{
		Point2D a{-10, 5};
		Point2D b{-5, 50};
		Check("line left of bounds", !Line_In_Bounds(&a, &b, &bounds));
	}
	{
		Point2D a{5, 100};
		Point2D b{50, 150};
		Check("line below bounds (bottom exclusive)", !Line_In_Bounds(&a, &b, &bounds));
	}
	{
		// Start left: slopes 1; start moves to (0, 10 + 10) = (0, 20).
		Point2D a{-10, 10};
		Point2D b{10, 30};
		Check("line crossing the left edge", Line_In_Bounds(&a, &b, &bounds) && a.X == 0 && a.Y == 20 && b.X == 10 && b.Y == 30);
	}
	{
		// Horizontal line out of the right edge: end moves to right - 1.
		Point2D a{50, 50};
		Point2D b{150, 50};
		Check("horizontal line crossing the right edge", Line_In_Bounds(&a, &b, &bounds) && a.X == 50 && a.Y == 50 && b.X == 99 && b.Y == 50);
	}
	{
		// Vertical line out of the bottom edge: end moves to bottom - 1.
		Point2D a{20, 50};
		Point2D b{20, 150};
		Check("vertical line crossing the bottom edge", Line_In_Bounds(&a, &b, &bounds) && b.X == 20 && b.Y == 99);
	}
	{
		// Diagonal out of the bottom-right corner region: bottom is clipped
		// first (code 4 before 2): end (99, 99).
		Point2D a{50, 50};
		Point2D b{150, 150};
		Check("diagonal crossing bottom and right", Line_In_Bounds(&a, &b, &bounds) && b.X == 99 && b.Y == 99);
	}
	{
		// Start above, end right, both outside, line passes inside: start
		// -> top: x = (0 - (-20)) * (80/100) + 40 = 56, (56, 0); end ->
		// right: x = 99, y = (99 - 56) * (100/80) + 0 = 53.75 -> 53.
		Point2D a{40, -20};
		Point2D b{120, 80};
		Check("both ends outside, line inside", Line_In_Bounds(&a, &b, &bounds) && a.X == 56 && a.Y == 0 && b.X == 99 && b.Y == 53);
	}
	// A line through an exclusive corner exactly, such as (50,-50)-(150,50)
	// through (100, 0), makes the original alternate between the top and
	// right clips forever; that case is kept and therefore not run.

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
