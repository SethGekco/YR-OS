// Library Delta 6 (Phobos 0.5): "Customize the chained damage of the
// wall"; delta6.h.
//
// gamemd's wall in its last damage stage (CellClass::DamageWall, a wall
// with more than two DamageLevels=) hits each whole wall of its kind in
// the four cells beside it for 200. From Delta 6 [CombatDamage]
// AdjacentWallDamage= (default 200) is that damage.
//
// Modelled: read with the other rules (a map's rules can change it); the
// value goes through DamageWall as gamemd's 200 does (below a wall's
// Strength= it gets through only by chance, -1 knocks it down).

#include "library/delta6.h"

#include "ini/cciniclass.h"

namespace Library {
namespace Delta6 {

namespace {

int adjacent = 200; // AdjacentWallDamage=

} // namespace

void Read_Wall_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	adjacent = ini->ReadInteger("CombatDamage", "AdjacentWallDamage", adjacent);
}

int Adjacent_Wall_Damage()
{
	return In_Series() ? adjacent : 200;
}

void Reset_Wall()
{
	adjacent = 200;
}

} // namespace Delta6
} // namespace Library
