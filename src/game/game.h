#pragma once

#include "runtime/structures.h"

// Free functions of the game that YRpp lists under Game:: (Unsorted.h). The
// variables are in game/globals.h.
namespace Game {

// Half of [AudioVisual] Gravity: the rate floating things (parachutes,
// debris) fall at. The executable leaves the product on the x87 stack;
// halving is exact, so a double carries it.
double GetFloaterGravity();

// (?) What is added to the depth of an explosion animation at `coords`: -15
// wherever it is (the position is not looked at). Named by behavior: every
// caller hands the answer to the AnimClass constructor as its ZAdjust.
int GetExplosionZAdjust(CoordStruct coords);

// The audio clock: what the installed AudioGetTimeCallback (globals.h)
// answers, 0 while none is installed.
unsigned long long AudioGetTime();

// (?) Asks about the processor: runs the two tests of platform/cpu.h
// (CPU::DetectMMX, then CPU::DetectCMOV), stores whether MMX is there in
// `*hasMMX` and the processor family (CPU::Family, read as a signed byte)
// in `*family`, and, when `vendor` is not null, copies up to `size`
// characters of the vendor text into it (strncpy: zero-filled, not
// terminated when the text is as long as the buffer). The family's address
// arrives in ECX and the flag's in EDX; neither is checked for null. Named
// by behavior.
void IdentifyProcessor(int * family, bool * hasMMX, char * vendor, int size);

// (?) A predicate that always answers no (`xor al, al; ret`); whatever it
// once asked is compiled out. The map's cell allocation calls it and drops
// the answer; the light sources' update chooses its next pause by it (50
// rather than 1). Named by behavior.
bool AlwaysFalse();

} // namespace Game
