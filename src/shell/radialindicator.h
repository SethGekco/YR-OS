#pragma once

#include "runtime/structures.h"

// The range ring the game draws around a spot of the battlefield (wave 14a,
// dialog pass): an ellipse twice as wide as high, in two strokes, with a
// sweeping line.
namespace Game {

// Draws a range ring on DSurface::Temp around `coords` (TacticalClass::
// CoordsToClient, moved by DSurface::ViewBounds' corner). Its half-width
// is `radius` cells, (radius + 0.5) * 60 / sqrt(2) pixels truncated
// (`wholeCells` truncates `radius` first; `radiusInPixels` takes it as the
// half-width in pixels, truncated), its half-height half that (toward
// zero). Nothing is drawn when the ring's box {centre - half-width, top,
// 2 * half-width, half-width} misses ViewBounds. Two ellipses (Surface
// slot 8, clipped to ViewBounds): the half sizes and both one less, in
// `color` packed with the Drawing shifts, first moved 50/256 of the way to
// black when `adjustColor` is set. With `drawLine`, four lines (slot 15,
// DrawSubtractiveLine_AZ) from the centre to the ring at the angles
// (CurrentFrame + i) * 0.005 radians (i 0 to 3, kept to one turn), with
// the intensities 0.05, 0.2, 0.4 and 1.0 (the doubles at 0x818CC8), depth
// -500 at both ends, no depth written, all three channels: an angle within
// 0.001 of a quarter or three quarters of a turn ends straight up or down
// at the half-height; any other at the ring's point x = sqrt(1 / (1 / w^2
// + tan^2 / h^2)), y = sqrt((1 - x^2 / w^2) * h^2) (Math::tan, Math::sqrt),
// x negative between a quarter and three quarters of a turn, y up below
// half a turn. Quirk kept: the lines take `color` as given, never the
// adjusted one. YRpp names the last two flags unknown1 and unknown2;
// `radiusInPixels` and `wholeCells` are named by behavior. A __fastcall
// (`drawLine` in ECX, `adjustColor` in EDX).
void DrawRadialIndicator(bool drawLine, bool adjustColor, CoordStruct coords, ColorStruct color, float radius,
	bool radiusInPixels, bool wholeCells);

} // namespace Game
