#pragma once

#include "core/basicstructures.h"

// (?) The eight-way direction from one screen point to another, named by
// behavior (0x75F230, a __fastcall with `from` in ECX and `to` in EDX; its
// caller is ParticleClass::vt_entry_1E8). Up the screen is 0, then
// clockwise in 45-degree steps: 1 up-right, 2 right, 3 down-right, 4 down,
// 5 down-left, 6 left, 7 up-left.
// - dx is to.X - from.X and dy from.Y - to.Y (screen Y grows downward).
// - dx 0: 0 when dy is above 0, else 4 (the same point answers 4).
// - Otherwise the slope dy / dx is compared with t = sin(pi/8) / cos(pi/8)
//   (Math::sin and Math::cos of 0.39269908169872414) and with 1 / t,
//   -t and -1 / t: [t, 1/t) is 1 (5 when dx is not above 0), [-t, t) is
//   2 (6), [-1/t, -t) is 3 (7), anything steeper is 0 (4 when dy is not
//   above 0). Every step at the x87's 53 bits, chopping.
int ScreenDirection8(Point2D const * from, Point2D const * to);
