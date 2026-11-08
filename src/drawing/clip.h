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
