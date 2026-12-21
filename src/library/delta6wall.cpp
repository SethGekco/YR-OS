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
//
// Phobos 0.6, "Fixed the bug that units keep attacking ground after target
// wall has been destroyed by adjacent damage/crush/wave damage": gamemd
// lets the technos aiming at a wall's cell go (TechnoClass::
// BecomeUntargetable) only in MapClass::DamageArea, for the cell its blast
// struck; a wall knocked down another way (the hit DamageWall passes to
// the walls beside it, a vehicle crushing it, a wave, a building's death)
// stays their target and they fire at the empty ground. From Delta 6
// Wall_Gone, at the end of DamageWall, lets them go for every wall that
// goes (the blast's cell asked again finds none).

#include "library/delta6.h"

#include "cell/cellclass.h"
#include "ini/cciniclass.h"
#include "techno/technoclass.h"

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

void Wall_Gone(CellClass * cell)
{
	if (In_Series() && cell != nullptr) {
		TechnoClass::BecomeUntargetable(cell);
	}
}

void Reset_Wall()
{
	adjacent = 200;
}

} // namespace Delta6
} // namespace Library
