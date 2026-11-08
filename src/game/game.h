#pragma once

// Free functions of the game that YRpp lists under Game:: (Unsorted.h). The
// variables are in game/globals.h.
namespace Game {

// Half of [AudioVisual] Gravity: the rate floating things (parachutes,
// debris) fall at. The executable leaves the product on the x87 stack;
// halving is exact, so a double carries it.
double GetFloaterGravity();

} // namespace Game
