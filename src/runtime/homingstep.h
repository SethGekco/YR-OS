#pragma once

#include "runtime/structures.h"

// The flight step of a homing projectile (BulletClass::Update, 0x4666E0,
// calls it once a frame for a ROT bullet) and the velocity helper it uses.
// Free functions of the executable (the step is a __fastcall, the helper a
// member of Vector3D<double>), named by behavior.

// (?) One frame of a homing flight. `*coord` first moves by `*velocity`
// (each component truncated), then the velocity turns:
// - With no target (`*target` the zero coordinate 0xABEF10) the climb
//   turns toward 0x2000 (45 degrees up) by `turn->Raw` (the move comes
//   after the turn here), and the answer is the new speed.
// - Otherwise the heading turns toward the target by `turn->Raw`; then the
//   climb: for a target that is not an aircraft, far off (more than 0x300
//   leptons across, 0x600 for `veryHigh`, or any distance for `airburst`)
//   and a turn of more than one 256th of a circle (rounded), the bullet
//   holds a height of up to five levels over the ground ahead (ten for
//   `airburst` or `veryHigh`), nudging `coord->Z` by 18 leptons and the
//   climb by half the turn; otherwise the climb turns toward the target
//   by half of (turn + 0x100). `level` keeps the climb as it is in both
//   cases. The answer is the distance to the target from before the turn
//   with its height difference quartered (dropped for `airburst`); the
//   caller compares it with half the speed.
int HomingFlightStep(CoordStruct * coord, Vector3D<double> * velocity, CoordStruct const * target, DirStruct * turn,
	bool targetIsAircraft, bool airburst, bool veryHigh, bool level);

// (?) Gives `vector` the climb `pitch` and keeps its length and heading:
// the horizontal part is divided by the cosine of its old climb (as the
// table facing gives it; not when that angle is 0) and multiplied by the
// new one's, the height becomes the sine of the new climb times the old
// length. Through the game's tables, so lengths drift a little.
void Vector_Set_Pitch(Vector3D<double> & vector, DirStruct const & pitch);
