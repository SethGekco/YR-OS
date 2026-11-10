#pragma once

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

} // namespace Ballistics
