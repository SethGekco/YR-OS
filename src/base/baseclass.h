#pragma once

#include "core/basicstructures.h"

// One planned building of an AI base (YRpp HouseClass.h, class
// BaseNodeClass), 16 bytes.
struct BaseNodeClass
{
	int BuildingTypeIndex = 0; // +0x00
	CellStruct MapCoords{};    // +0x04
	bool Placed = false;       // +0x08
	int Attempts = 0;          // +0x0C
};

// The AI's base plan: the nodes to build and where (YRpp HouseClass.h,
// class BaseClass). Only one bookkeeping function is converted; none of
// the fields are declared yet (MERGE).
class BaseClass
{
public:
	// Counts one more failed attempt to place `node`; the new count, 0 for
	// a null node.
	int FailedToPlaceNode(BaseNodeClass * node);
};
