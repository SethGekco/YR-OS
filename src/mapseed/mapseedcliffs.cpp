// The random-map generator's cliff stage as a method of its own (wave 21b,
// middle range). Generate (0x598960) has the same code in line; this copy
// has no caller in the executable.
#include "mapseed/mapseedclass.h"

#include "map/mapclass.h"
#include "mapseed/mapregionclass.h"
#include "mapseed/rmgcells.h"

// gamemd 0x5A1E10 MapSeedClass::MakeCliffRegions() (?)
void MapSeedClass::MakeCliffRegions()
{
	if (MapType == 4 || MapType == 3) { // +0x3C
		MapRegionClass::SplitAll(); // 0x58EBC0
		RMG::ConnectRegions(); // 0x58EF10; its answer is not looked at
		RMG::FixCliffCorners(); // 0x5A19E0
		RMG::BuildCliffs(MapClass::Instance, 0, -1); // 0x87F7E8; 0x578E60
		RMG::VaryCliffs(); // 0x5A17F0
	}
}
