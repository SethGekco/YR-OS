#pragma once

// The smallest world for a test whose objects look at the map when they die
// (RadSiteClass's destructor, 0x65B2F0, clears its base cell's site through
// MapClass::GetCellAt): a map of the full 512 x 512 layout with no cells,
// so that every cell is the map's InvalidCell. Installed for the fixture's
// life; the map's cells before are put back afterwards. Declare it before
// the objects that need it, so that it outlives them.

#include "cell/cellclass.h"
#include "map/mapclass.h"

#include <vector>

namespace W15aMap {

struct NoCells
{
	NoCells()
		: Pointers(0x40000, nullptr), SavedItems(MapClass::Instance.CellItems),
		  SavedCapacity(MapClass::Instance.CellCapacity)
	{
		MapClass::Instance.CellItems = Pointers.data();
		MapClass::Instance.CellCapacity = static_cast<int>(Pointers.size());
	}

	~NoCells()
	{
		MapClass::Instance.CellItems = SavedItems;
		MapClass::Instance.CellCapacity = SavedCapacity;
	}

	NoCells(NoCells const &) = delete;
	NoCells & operator=(NoCells const &) = delete;

	std::vector<CellClass *> Pointers;
	CellClass ** SavedItems;
	int SavedCapacity;
};

} // namespace W15aMap
