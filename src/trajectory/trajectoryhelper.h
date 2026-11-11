#pragma once

#include "runtime/structures.h"

class BulletTypeClass;
class CellClass;
class HouseClass;
class WeaponTypeClass;

// Helpers of the projectile path code (YRpp's TrajectoryHelper); free
// functions in the executable.
namespace TrajectoryHelper {

// Whether a shot that started over `source` runs into a cliff going from
// the cell `before` into `after`: `after` lies four or more levels above
// `before` and above `source` (levels as CellClass::GetLevel, 0x487D50).
bool IsCliffHit(CellClass const * source, CellClass const * before, CellClass const * after);

// Whether a shot from `source` toward `target` is stopped at `cell`: the
// cell (not the target itself) holds a Wall overlay and the source stands
// no higher than the target; unless [WallModel] AlliedWallTransparency is
// on and the wall's owner (by the cell's WallOwnerIndex) is allied with
// `house`. The original indexes the house array with the owner index
// unchecked; a negative index counts as no owner here.
bool IsWallHit(CellClass const * source, CellClass const * cell, CellClass const * target, HouseClass const * house);

// The cell under `position` when a projectile of `type` fired from the
// cell `source` at the cell `target`, last seen over `bulletCell`, is
// stopped there, else null. A cliff (SubjectToCliffs; IsCliffHit's test)
// or a wall (SubjectToWalls; IsWallHit's test) stops it only near the
// cell's centre (85 leptons or less) or when the position is off the
// centre along the shot's main axis; a position off to the side is tested
// a second time (see the definition).
CellClass * GetObstacle(CellClass const * source, CellClass const * target, CellClass const * bulletCell,
                        CoordStruct position, BulletTypeClass const * type, HouseClass const * owner);

// Walks the straight line from `source` to `target` one cell step at a
// time (as many steps as the larger cell distance) and answers the first
// cell GetObstacle reports, or null. Nothing is looked at for a type that
// is subject to neither cliffs nor walls; the target's own cell is not
// reached.
CellClass * FindFirstObstacle(CoordStruct const & source, CoordStruct const & target,
                              BulletTypeClass const * type, HouseClass const * owner);

// FindFirstObstacle for the projectile of `weapon`, except that a cell
// that connects to an overlay (CellClass::ConnectsToOverlay(-1, -1): a
// wall piece) is no obstacle to a warhead that destroys walls.
CellClass * FindFirstImpenetrableObstacle(CoordStruct const & source, CoordStruct const & target,
                                          WeaponTypeClass const * weapon, HouseClass const * owner);

} // namespace TrajectoryHelper
