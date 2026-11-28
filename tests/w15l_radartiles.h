#pragma once

// Ground that shows a chosen radar colour (wave 15b, lower range).
// CellClass::GetRadarColors (0x47C060) is converted since wave 15b: a cell
// with no tree, no bridge head and no overlay shows the first colour of
// its piece in its tile's file, scaled by the theater's
// RadarTerrainBrightness (1.0 for temperate, theater 0) and halved, on
// both halves. RadarTiles lends IsometricTileTypeClass::Array a list of
// one-cell tile types, one per colour asked for (each channel 0 to 127,
// stored doubled), and gives a cell the tile of a colour. The types are
// never deleted (type destructors leave the arrays and need the rules).
// Needs ScenarioClass::Instance (its Theater 0).

#include "cell/cellclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "runtime/structures.h"

#include <vector>

namespace W15l {

class RadarTiles
{
public:
	RadarTiles()
		: SavedItems(IsometricTileTypeClass::Array.Items), SavedCount(IsometricTileTypeClass::Array.Count),
		  SavedCapacity(IsometricTileTypeClass::Array.Capacity),
		  SavedAllocated(IsometricTileTypeClass::Array.IsAllocated), SavedClear(IsometricTileTypeClass::ClearTile)
	{
		Types.reserve(64);
		Lend();
	}
	~RadarTiles()
	{
		IsometricTileTypeClass::Array.Items = SavedItems;
		IsometricTileTypeClass::Array.Count = SavedCount;
		IsometricTileTypeClass::Array.Capacity = SavedCapacity;
		IsometricTileTypeClass::Array.IsAllocated = SavedAllocated;
		IsometricTileTypeClass::ClearTile = SavedClear;
	}
	RadarTiles(RadarTiles const &) = delete;
	RadarTiles & operator=(RadarTiles const &) = delete;

	// The index of a new tile type whose piece 0 shows `color`.
	int Add(ColorStruct color)
	{
		auto * file = new File;
		file->Header.CellsAcross = 1;
		file->Header.CellsDown = 1;
		file->Header.CellWidth = 60;
		file->Header.CellHeight = 30;
		file->Image = IsoTileCellImage{};
		file->Image.FirstColor[0] = static_cast<unsigned char>(color.R * 2);
		file->Image.FirstColor[1] = static_cast<unsigned char>(color.G * 2);
		file->Image.FirstColor[2] = static_cast<unsigned char>(color.B * 2);
		file->Cells[0] = &file->Image;
		LastFile = file;
		auto * type = new IsometricTileTypeClass;
		type->Image = reinterpret_cast<SHPStruct *>(&file->Header); // +0xA4
		type->VariantCount = 1;                                      // +0x2F0
		Types.push_back(type);
		Lend();
		return static_cast<int>(Types.size()) - 1;
	}

	// `cell` on piece 0 of a new tile of `color`.
	void Give(CellClass & cell, ColorStruct color)
	{
		cell.IsoTileTypeIndex = Add(color); // +0x38
		cell.SubTileIndex = 0;              // +0x11A
	}

	// The clear tile (for cells without a tile) shows `color`.
	void Clear(ColorStruct color) { IsometricTileTypeClass::ClearTile = Add(color); }

	// The clear tile with no picture for its piece 0 (a null cell, the
	// executable's own check): the missing piece's grey (60, 60, 60). A
	// world without tiles needs one, since the executable reads the tile
	// type and its file unchecked (FIX CellRadarColorBadTile only under
	// Fixes).
	void ClearMissing()
	{
		IsometricTileTypeClass::ClearTile = Add(ColorStruct{0, 0, 0});
		LastFile->Cells[0] = nullptr;
	}

private:
	struct File
	{
		IsoTileFile Header;
		IsoTileCellImage * Cells[1];
		IsoTileCellImage Image;
	};

	void Lend()
	{
		IsometricTileTypeClass::Array.Items = Types.data();
		IsometricTileTypeClass::Array.Count = static_cast<int>(Types.size());
		IsometricTileTypeClass::Array.Capacity = static_cast<int>(Types.capacity());
		IsometricTileTypeClass::Array.IsAllocated = false;
	}

	std::vector<IsometricTileTypeClass *> Types;
	File * LastFile = nullptr;
	IsometricTileTypeClass ** SavedItems;
	int SavedCount;
	int SavedCapacity;
	bool SavedAllocated;
	int SavedClear;
};

} // namespace W15l
