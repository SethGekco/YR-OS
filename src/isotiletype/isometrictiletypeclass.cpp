#include "isotiletype/isometrictiletypeclass.h"

#include "cell/cellclass.h"  // LandType

DynamicVectorClass<IsometricTileTypeClass *> IsometricTileTypeClass::Array;

// The table's 16 ints as the executable holds them: 0, 8, 8, 8, 8, 10, 9,
// 3, 3, 2, 6, 1, 1, 0, 7, 3.
LandType const IsometricTileTypeClass::LandKinds[16] = {
	LandType::Clear, LandType::Ice, LandType::Ice, LandType::Ice, LandType::Ice, LandType::Tunnel,
	LandType::Railroad, LandType::Rock, LandType::Rock, LandType::Water, LandType::Beach, LandType::Road,
	LandType::Road, LandType::Clear, LandType::Rough, LandType::Rock,
};

// gamemd 0x544BE0 IsometricTileTypeClass::GetLandType(int) const (?)
LandType IsometricTileTypeClass::GetLandType(int subTile) const
{
	IsoTileFile const * const file = GetTileFile();
	if (file != nullptr) {
		IsoTileCellImage const * const cell = file->Cell(subTile % (file->CellsDown * file->CellsAcross));
		if (cell != nullptr) {
			// The byte is signed and not checked: one outside 0..15 reads
			// the executable's data around the table. Such a kind is
			// Clear here.
			if (cell->LandKind < 0 || cell->LandKind > 15) {
				return LandType::Clear;
			}
			return LandKinds[cell->LandKind];
		}
	}
	return LandType::Clear;
}

// gamemd 0x5471B0 IsometricTileTypeClass::GetRampKind(int) const (?)
int IsometricTileTypeClass::GetRampKind(int subTile) const
{
	IsoTileFile const * const file = GetTileFile();
	if (file != nullptr) {
		IsoTileCellImage const * const cell = file->Cell(subTile % (file->CellsDown * file->CellsAcross));
		if (cell != nullptr) {
			return cell->RampKind; // sign-extended
		}
	}
	return 0;
}

// gamemd 0x547150 IsometricTileTypeClass::GetCellSize(int, int*, int*) const (?)
bool IsometricTileTypeClass::GetCellSize(int subTile, int * width, int * height) const
{
	IsoTileFile const * const file = GetTileFile();
	if (file == nullptr) {
		return false;
	}
	IsoTileCellImage const * const cell = file->Cell(subTile % (file->CellsDown * file->CellsAcross));
	*width = file->CellWidth;
	*height = file->CellHeight;
	if (cell != nullptr && (cell->Flags & 1) != 0) {
		*height = cell->Y - cell->ExtraY + file->CellHeight;
	}
	return true;
}

// The values the loader resets them to before reading the theater.
int IsometricTileTypeClass::RampBase = -1;
int IsometricTileTypeClass::RampSmooth = -1;
int IsometricTileTypeClass::GreenTile = -1;
int IsometricTileTypeClass::PaveTile = -1;
int IsometricTileTypeClass::MiscPaveTile = -1;
int IsometricTileTypeClass::ClearToSandLat = -1;
int IsometricTileTypeClass::ClearToGreenLat = -1;
int IsometricTileTypeClass::BridgeSet = -1;
int IsometricTileTypeClass::WoodBridgeSet = -1;
int IsometricTileTypeClass::CliffSet = -1;
int IsometricTileTypeClass::ShorePieces = -1;
int IsometricTileTypeClass::WaterSet = -1;
int IsometricTileTypeClass::WaterfallEast = -1;
int IsometricTileTypeClass::WaterfallWest = -1;
int IsometricTileTypeClass::WaterfallNorth = -1;
int IsometricTileTypeClass::WaterfallSouth = -1;
int IsometricTileTypeClass::CliffRamps = -1;
int IsometricTileTypeClass::PavedRoads = -1;
int IsometricTileTypeClass::PavedRoadEnds = -1;
int IsometricTileTypeClass::Medians = -1;
int IsometricTileTypeClass::DestroyableCliffs = -2;
int IsometricTileTypeClass::WaterCliffs = -1;
int IsometricTileTypeClass::WaterCaves = -1;
int IsometricTileTypeClass::DirtRoadJunction = -1;
int IsometricTileTypeClass::DirtRoadCurve = -1;
int IsometricTileTypeClass::DirtRoadStraight = -1;
int IsometricTileTypeClass::PavedRoadSlopes = -1;
