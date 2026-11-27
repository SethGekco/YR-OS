#pragma once

#include "runtime/structures.h"

class TechnoClass;
class WarheadTypeClass;

// (?) A blast laid cell by cell (map/damagecells.cpp; nothing in the
// executable calls it, a __fastcall with `center` in ECX and `radius` in
// EDX). Without a warhead, nothing. The reach is (radius + 255) / 256
// cells (toward zero); every cell of the square around the cell of
// `center` (columns outer, -reach .. reach) that is not past 512 on
// either axis (unsigned, so negative ones are out; 512 itself is in) and
// is legal on the map (MapClass::CoordinatesLegal) takes
// MapClass::DamageArea at its centre (the height of `center`) with
// `damage` scaled by 1 / (reach / d), d being the truncated distance in
// cells (Math::sqrt of dx * dx + dy * dy), 1 at the centre: the scale
// grows with the distance (d / reach, the inner cells hit least). The
// arithmetic chopped, the damage truncated; the source handed on,
// affecting Tiberium, no house. Named by behavior.
void Damage_Cells_Around(CoordStruct const & center, int radius, int damage, TechnoClass * source,
	WarheadTypeClass * warhead);
