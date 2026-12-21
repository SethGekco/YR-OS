// Library Delta 6 (Phobos 0.6, the development line): the heal crate
// leaves full-health objects alone; delta6.h.
//
// [CrateRules] HealBaseNoScatter= (yes): gamemd's HealBase crate
// (CellClass::CollectCrate) heals everything of the collector's house in
// the logic list by "damage" of its health less its type's strength, with
// C4Warhead; an object already at full strength takes damage 0, which
// still counts as a hit, so units scatter. With yes such an object is
// passed over. Modelled: "at full health" as no strength missing (health
// at or above the type's strength).
//
// Before Delta 6 the key is not read and gamemd's rules hold.

#include "library/delta6.h"

#include "ini/cciniclass.h"
#include "library/library.h"

namespace Library {
namespace Delta6 {

namespace {

bool noScatter = true; // [CrateRules] HealBaseNoScatter=

} // namespace

void Read_Crate_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	noScatter = ini->ReadBool("CrateRules", "HealBaseNoScatter", noScatter);
}

bool Heal_Base_Skips(int damage)
{
	return In_Series() && noScatter && damage >= 0;
}

void Reset_Crate()
{
	noScatter = true;
}

} // namespace Delta6
} // namespace Library
