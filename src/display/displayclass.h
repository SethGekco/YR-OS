#pragma once

#include "map/mapclass.h"

// The map as displayed: the layer above MapClass in the GScreen /
// Display / Radar / ... hierarchy (YRpp DisplayClass.h). Only one static
// helper is converted so far (MERGE: the fields and the rest).
class DisplayClass : public MapClass
{
public:
	// The width and height in cells of a building foundation: a list of
	// cell offsets ended by (0x7FFF, 0x7FFF). An empty list gives 1 x 1, a
	// null list 0 x 0.
	static void FoundationBoundsSize(CellStruct * result, CellStruct const * foundation);
};
