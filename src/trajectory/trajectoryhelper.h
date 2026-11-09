#pragma once

class CellClass;
class HouseClass;

// Helpers of the projectile path code (YRpp's TrajectoryHelper); free
// functions in the executable.
namespace TrajectoryHelper {

// Whether a shot from `source` toward `target` is stopped at `cell`: the
// cell (not the target itself) holds a Wall overlay and the source stands
// no higher than the target; unless [WallModel] AlliedWallTransparency is
// on and the wall's owner (by the cell's WallOwnerIndex) is allied with
// `house`. The original indexes the house array with the owner index
// unchecked; a negative index counts as no owner here.
bool IsWallHit(CellClass const * source, CellClass const * cell, CellClass const * target, HouseClass const * house);

} // namespace TrajectoryHelper
