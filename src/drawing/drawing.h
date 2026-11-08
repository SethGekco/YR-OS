#pragma once

#include "runtime/structures.h"

// Rectangle arithmetic of the drawing code (YRpp Drawing.h). Both write
// their result through `result` and return nothing; YRpp declares them
// returning `result`.
namespace Drawing {

// The overlap of `rect1` and `rect2`, or an all-zero rectangle when they do
// not overlap or either is empty. When given, `deltaLeft` and `deltaTop`
// have the amount `rect2`'s origin moved added to them (zero or negative).
void Intersect(RectangleStruct * result, RectangleStruct const & rect1, RectangleStruct const & rect2,
	int * deltaLeft, int * deltaTop);

// The rectangle enclosing both; an empty argument yields the other one.
void Union(RectangleStruct * result, RectangleStruct const & rect1, RectangleStruct const & rect2);

} // namespace Drawing
