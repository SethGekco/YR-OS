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

} // namespace Ballistics
