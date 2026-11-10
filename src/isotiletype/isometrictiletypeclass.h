#pragma once

#include "runtime/vectorclass.h"
#include "types/objecttypeclass.h"

enum class LandType : int;

// (?) One cell's picture in a tile file, as far as converted code reads it
// (0x34 bytes of header before the pixels). Named by behavior.
struct IsoTileCellImage
{
	int unknown_00 = 0;        // +0x00
	int Y = 0;                 // +0x04  (?) the picture's top within the tile
	int unknown_08[4] = {};    // +0x08
	int ExtraY = 0;            // +0x18  (?) the top of the extra picture (what rises above the diamond)
	int unknown_1C[2] = {};    // +0x1C
	unsigned Flags = 0;        // +0x24  bit 0: (?) the cell has an extra picture
	char unknown_28 = 0;       // +0x28
	signed char LandKind = 0;  // +0x29  (?) the ground kind, an index into IsometricTileTypeClass::LandKinds
	signed char RampKind = 0;  // +0x2A  (?) the ramp kind (CellClass::SlopeIndex)
};

// (?) A tile file as the loader (0x547020, not converted) leaves it in
// memory: the count of cells across and down, the size of one cell's
// picture, then one pointer per cell (null where the tile has none; the
// file's offsets turned into pointers). Named by behavior.
struct IsoTileFile
{
	int CellsAcross = 0;  // +0x00
	int CellsDown = 0;    // +0x04
	int CellWidth = 0;    // +0x08
	int CellHeight = 0;   // +0x0C

	// The pointers that follow the header (+0x10).
	IsoTileCellImage * Cell(int index) const
	{
		return reinterpret_cast<IsoTileCellImage * const *>(this + 1)[index];
	}
};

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

	// The tile file: slot 39 (+0x9C). IsometricTileTypeClass's own body
	// (0x544CB0) loads the file on demand through 0x547020 and is not
	// converted; ObjectTypeClass's answers Image meanwhile (see src/types/
	// objecttypeclass.h), which is where the loader puts it (+0xA4).
	IsoTileFile const * GetTileFile() const { return reinterpret_cast<IsoTileFile const *>(GetImage()); }

	// (?) What the tile file says about cell `subTile` of the tile (the
	// index is taken modulo the tile's cell count; a file without cells
	// divides by zero, as the original does). Without a file, or where the
	// tile has no such cell: Clear, 0 and no change to the outputs (false).
	// Named by behavior.
	//
	// The ground kind, through LandKinds.
	LandType GetLandType(int subTile) const;
	// The ramp kind.
	int GetRampKind(int subTile) const;
	// The size of the cell's picture: the file's cell width and height,
	// the height grown by the extra picture's rise above the cell's when
	// the cell has one. True with a file (also for an absent cell).
	bool GetCellSize(int subTile, int * width, int * height) const;

	// (?) The LandType of each ground kind a tile file names (16 ints at
	// 0x8288E4). Named by behavior.
	static LandType const LandKinds[16]; // 0x8288E4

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
