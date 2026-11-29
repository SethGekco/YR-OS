#pragma once

// Two rectangle helpers (wave 25a): hand-written assembly at 0x7C5DB0 and
// 0x7C5E7E (cdecl, no source), read from the disassembly. Nothing in the
// executable calls them or holds their addresses; they are kept as the
// executable has them. Names chosen by behavior (?): YRpp names none of
// this. All sums and differences are 32-bit and wrap.
namespace RectClip {

// (?) The rectangle (*x, *y, *w, *h) clipped to 0 .. width by 0 .. height
// (0x7C5DB0). Each corner gets an outcode from the signs of x, x - width -
// 1, y and y - height - 1 (left of 0, right of width, above 0, below
// height; a corner at width or height is inside): -1 when both corners are
// out on one side, 0 (nothing changed) when neither is out at all;
// otherwise a top-left corner left or above is moved to 0 (the width or
// height taking the difference), and a bottom-right corner right or below
// makes the width width - x (the height height - y); -1 when that is 0 or
// less (by a signed compare), else 1. Quirk kept: a top-left corner right
// of width (or below height) with the other corner inside (a negative
// width) changes nothing and returns 1.
int Clip(int * x, int * y, int * w, int * h, int width, int height);

// (?) The rectangle at (*x, *y) of `w` by `h` moved inside 0 .. width by
// 0 .. height (0x7C5E7E): x stays when x > 0 and x + w <= width;
// otherwise x becomes 0 when x <= 0, else width - w (negative when w is
// wider); y the same. Returns 1 when either was out, else 0. Quirk kept: x
// (or y) of 0 counts as out (set to 0 again, and 1 returned).
int Confine(int * x, int * y, int w, int h, int width, int height);

} // namespace RectClip
