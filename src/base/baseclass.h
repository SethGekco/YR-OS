#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

class CRCEngine;

// One planned building of an AI base (YRpp HouseClass.h, class
// BaseNodeClass), 16 bytes.
struct BaseNodeClass
{
	int BuildingTypeIndex = 0; // +0x00
	CellStruct MapCoords{};    // +0x04
	bool Placed = false;       // +0x08
	int Attempts = 0;          // +0x0C
};

// Equality for DynamicVectorClass<BaseNodeClass>::FindItemIndex as the
// executable's instantiation has it inlined (0x42F5E0): the type and the
// cell; Placed and Attempts are not compared.
inline bool operator==(BaseNodeClass const & left, BaseNodeClass const & right)
{
	return left.BuildingTypeIndex == right.BuildingTypeIndex
		&& left.MapCoords.X == right.MapCoords.X
		&& left.MapCoords.Y == right.MapCoords.Y;
}

// The AI's base plan: the nodes to build and where (YRpp HouseClass.h,
// class BaseClass), 0x78 bytes at HouseClass +0x5700. The vtable (0x7E3880)
// has three slots: Load (0x42EE30) and Save (0x42F070), neither converted
// nor declared (MERGE), and ComputeCRC. Only the node list is declared; the
// rest (PercentBuilt +0x1C, two cell lists +0x20 and +0x38, Center +0x50,
// Owner +0x74 in YRpp) waits for the functions that touch it, as does the
// constructor (0x42E6F0).
class BaseClass
{
public:
	// Slot 2 (+0x08): the node count, then each node's type index and
	// cell (X, Y); Placed and Attempts are left out.
	virtual void ComputeCRC(CRCEngine & crc) const;

	// Counts one more failed attempt to place `node`; the new count, 0 for
	// a null node.
	int FailedToPlaceNode(BaseNodeClass * node);

	DynamicVectorClass<BaseNodeClass> BaseNodes; // +0x04
};
