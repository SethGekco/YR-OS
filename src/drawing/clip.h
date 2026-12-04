#pragma once

#include "runtime/structures.h"

// Clipping helpers of the drawing code (YRpp Drawing.h). drawing/drawing.h
// holds Intersect and Union; these two are converted from gamemd 0x7BBE20
// and 0x7BC2B0.

namespace Drawing {

// Clips a blit: `src` is moved inside `srcBounds` and `dest` inside
// `destBounds`, each adjustment applied to both so they keep describing the
// same pixels. Returns whether anything is left to blit. When the two
// rectangles do not have the same size each is simply intersected with its
// bounds. Only the Width and Height of `srcBounds` are read.
bool BlitClip(RectangleStruct & src, RectangleStruct const & srcBounds,
	RectangleStruct & dest, RectangleStruct const & destBounds);

} // namespace Drawing

// Cohen-Sutherland clipping of the segment `start`-`end` against `bounds`
// (right and bottom edges exclusive), in double precision. Returns whether a
// part of the segment is inside and writes the clipped end points back,
// truncated toward zero. A __fastcall free function in the original (start
// in ECX, end in EDX).
bool Line_In_Bounds(Point2D * start, Point2D * end, RectangleStruct const * bounds);

// (?) The region code of the point (x, y) against `bounds` (0x7BC580; a
// __thiscall in the original, `bounds` in ECX): 1 left of the bounds, 2 at
// or right of the right edge (X + Width), 4 at or below the bottom edge (Y
// + Height), 8 above the top; 0 inside. A point at or past the right or
// bottom edge returns at once without the left or top test. Line_In_Bounds
// holds the same code in line; no call in the executable reaches this
// one. Named by behavior.
unsigned Clip_Code(RectangleStruct const * bounds, double x, double y);
