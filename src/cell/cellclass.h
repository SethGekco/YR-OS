#pragma once

#include "abstract/abstractclass.h"
#include "runtime/structures.h"

class ObjectClass;

// YRpp LandType; only the values the converted functions test.
enum class LandType : int
{
	Clear = 0,
	Tunnel = 10,
};

// One map cell. Only the fields the converted functions touch are declared
// (names and original offsets from YRpp CellClass.h; the AbstractClass base
// takes the first 0x24 bytes).
class CellClass : public AbstractClass
{
public:
	// A cell's kind; the TargetClass constructor (0x6E6AB0) tests for it
	// before reading MapCoords. The executable's function behind this vtable
	// slot has no pseudocode (vtable-only virtual, docs/PLAN.md).
	AbstractType WhatAmI() const override { return AbstractType::Cell; }

	CellStruct MapCoords{};                     // +0x24
	int IsoTileTypeIndex = 0;                   // +0x38
	unsigned short SensorsOfHouses[0x18] = {};  // +0x7C  one counter per house (24 slots)
	ObjectClass * FirstObject = nullptr;        // +0xE4  head of the objects standing here (ObjectClass::NextObject links them)
	LandType Land = LandType::Clear;            // +0xEC  YRpp: LandType
	short TubeIndex = -1;                       // +0x116
	char Height = 0;                            // +0x11A
	char Level = 0;                             // +0x11B
	unsigned char SlopeIndex = 0;               // +0x11C

	// The building standing on this cell, or null. The result is a
	// BuildingClass (WhatAmI() == Building); typed ObjectClass until that
	// class exists (MERGE).
	ObjectClass * GetBuilding() const;

	// Whether the given house has a sensor covering this cell (?).
	bool IsSensedByHouse(int houseIndex) const;

	// Tile set membership of IsoTileTypeIndex (YRpp Tile_Is_*).
	bool Tile_Is_Tunnel() const;
	bool Tile_Is_Water() const;
	bool Tile_Is_Blank() const;
	bool Tile_Is_Ramp() const;
	bool Tile_Is_Cliff() const;
	bool Tile_Is_Shore() const;
	bool Tile_Is_Wet() const;
	bool Tile_Is_MiscPave() const;
	bool Tile_Is_Pave() const;
	bool Tile_Is_PavedRoad() const;
	bool Tile_Is_PavedRoadEnd() const;
	bool Tile_Is_Median() const;
	bool Tile_Is_Bridge() const;
	bool Tile_Is_WoodBridge() const;
	bool Tile_Is_ClearToSandLAT() const;
	bool Tile_Is_Green() const;
};
