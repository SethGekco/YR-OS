#pragma once

#include "runtime/structures.h"

// Two free functions of the arcing-projectile code (no class in the
// executable, none named by YRpp); named by behavior (?).
namespace Ballistics {

// The speed an arcing projectile needs to cover `range` under `gravity`:
// the square root (Math::sqrt) of range * gravity * 1.2, truncated.
// WeaponTypeClass::CalculateSpeed stores it as the weapon's Speed.
int SpeedForRange(int range, double gravity);

// Whether a projectile thrown at `speed` under `gravity` can reach a point
// `distance` away and `height` above: the ballistic equation has a
// solution (a non-negative squared flight parameter). A distance of 0 is
// taken as 0.001.
bool CanReach(int speed, int distance, int height, double gravity);

// The elevation, in radians, at which a projectile thrown at `speed` under
// `gravity` lands `distance` away and `height` above: the steeper of the
// two solutions when `high`, the flatter otherwise, written to `angle`;
// false when there is none (a negative discriminant or squared cosine).
// A target above (`height` > 0) always answers true with a constant just
// under pi/4 (the double 0x3FE921D9F4D37C12). A __fastcall in the
// executable: `high` in CL, `speed` in EDX.
bool FindAngle(bool high, int speed, int distance, int height, double gravity, double * angle);

// FindAngle as a facing for `direction`: the angle less a quarter turn, in
// 1/65536 turns, the padding word the high half of `height` (the argument
// slot the executable reuses). For the flatter solution the angle one
// lepton farther is worked out as well (its success not checked), and the
// angle is negated when that one is smaller. False, `direction` untouched,
// when FindAngle finds none.
bool FindDirection(bool high, int speed, int distance, int height, double gravity, DirStruct * direction);

// (?) The low arc's facing without FindDirection's second look: FindAngle
// (not high) as a facing, an angle under 0 (or a NaN) first turned a full
// turn (2 pi) up. The facing's high half gets `height`'s high half, as
// FindDirection's does. False when FindAngle finds none. A __fastcall
// (speed and distance in ECX and EDX). No caller in the executable. Named
// by behavior.
bool FindDirection(int speed, int distance, int height, double gravity, DirStruct * direction);

} // namespace Ballistics
