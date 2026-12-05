#pragma once

#include "core/basicstructures.h"

class Surface;

// (?) A picture drawn turned and scaled onto an 8-bit surface (0x6B8F00;
// nothing in the executable calls it), with the turn's sine and cosine
// tables beside it. Named by behavior.
namespace RotatedBlit {

// (?) The picture the blit reads: its size and its pixels, one byte each,
// row by row (Width bytes a row); 0 is see-through. Named by behavior.
struct Image
{
	int Width = 0;                         // +0x00
	int Height = 0;                        // +0x04
	unsigned char const * Pixels = nullptr; // +0x08
};

// (?) The sine and cosine of a turn in 256 steps, 256 standing for 1
// (0x84026C and 0x84066C, 256 ints each). Named by behavior.
extern int const Sine[256];   // 0x84026C
extern int const Cosine[256]; // 0x84066C

// (?) `image` drawn on `surface` (a __fastcall: `surface` in ECX, `image`
// in EDX; `center`, `scale` and `angle` on the stack, ret 0xC) turned by
// the low byte of `angle` (256 a turn) and scaled by `scale` (256 for
// 1): its corners worked out from half its scaled size and the tables
// (each product shifted right by 8, then each sum by 8 again, plus
// `center`), then the picture walked along the two edges from the first
// corner with Bresenham steps (the longer of the first edge's two sides
// drawn pixel by pixel, a second pixel where the shorter side steps),
// rows of the picture taken by the second edge. The surface is locked
// (slot 23, unchecked) and unlocked (slot 24); its pitch asked (slot 29)
// for the steps and the first corner's offset, and the walk stops at a
// row that starts before the surface's first byte. Pixels are written
// along the pitch unchecked (see FIX RotatedBlitBound). Named by behavior.
void Draw(Surface * surface, Image const * image, Point2D const * center, int scale, int angle);

} // namespace RotatedBlit
