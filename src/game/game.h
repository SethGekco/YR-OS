#pragma once

// Free functions of the game that YRpp lists under Game:: (Unsorted.h). The
// variables are in game/globals.h.
namespace Game {

// Half of [AudioVisual] Gravity: the rate floating things (parachutes,
// debris) fall at. The executable leaves the product on the x87 stack;
// halving is exact, so a double carries it.
double GetFloaterGravity();

// The audio clock: what the installed AudioGetTimeCallback (globals.h)
// answers, 0 while none is installed.
unsigned long long AudioGetTime();

// (?) A predicate that always answers no (`xor al, al; ret`); whatever it
// once asked is compiled out. The map's cell allocation calls it and drops
// the answer; the light sources' update chooses its next pause by it (50
// rather than 1). Named by behavior.
bool AlwaysFalse();

} // namespace Game
