#pragma once

#include "runtime/vectorclass.h"
#include "types/objecttypeclass.h"

// The theater's tile sets: for each named set, the index of its first tile
// in the tile type array, or -1 (DestroyableCliffs: -2) when the theater
// has none. The tile loader (gamemd 0x545150, not converted) reads them
// from [General] of the theater INI; each name here is that INI key, which
// is also how the executable's strings name them. Addresses are the
// executable's globals. The class itself is an ObjectTypeClass (YRpp
// IsometricTileTypeClass.h); none of its instance fields are declared yet
// (MERGE), only these statics.
class IsometricTileTypeClass : public ObjectTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::IsotileType; }

	// Every tile of the loaded theater, by tile index (CellClass::
	// IsoTileTypeIndex).
	static DynamicVectorClass<IsometricTileTypeClass *> Array; // 0xA8ED28

	// Whether the tile may be replaced by another (the tile set's Morphable
	// key): a building that turns into a tile (ToTile) goes only on such.
	bool Morphable = false; // +0x2E0

	// Whether ore may spread onto this tile (the tile set's AllowTiberium
	// key). YRpp's name; its layout puts the field at +0x304, the
	// executable reads +0x306 (CellClass::CanTiberiumGerminate).
	bool AllowTiberium = false; // +0x306

	static int RampBase;          // 0xABC1D8
	static int RampSmooth;        // 0xAA1058
	static int GreenTile;         // 0xAA0E18
	static int PaveTile;          // 0xABC2B0
	static int MiscPaveTile;      // 0xAA10A4
	static int ClearToSandLat;    // 0xAA0E24
	static int ClearToGreenLat;   // 0xAA0748
	static int BridgeSet;         // 0xAA0E28
	static int WoodBridgeSet;     // 0xABAD1C
	static int CliffSet;          // 0xAA1020
	static int ShorePieces;       // 0xABAD28
	static int WaterSet;          // 0xAA0738
	static int WaterfallEast;     // 0xAA073C
	static int WaterfallWest;     // 0xABB110
	static int WaterfallNorth;    // 0xAA10A0
	static int WaterfallSouth;    // 0xAA1050
	static int CliffRamps;        // 0xABBEBC
	static int PavedRoads;        // 0xABBEC8
	static int PavedRoadEnds;     // 0xABBEC4
	static int Medians;           // 0xAA0E20
	static int DestroyableCliffs; // 0xABC2C8
	static int WaterCliffs;       // 0xAA101C
	static int WaterCaves;        // 0xABAD24
	static int DirtRoadJunction;  // 0xABAD20
	static int DirtRoadCurve;     // 0xABC1D4
	static int DirtRoadStraight;  // 0xAA10AC
	static int PavedRoadSlopes;   // 0xAA1094
};
