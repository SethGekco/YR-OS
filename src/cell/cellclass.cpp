#include "cell/cellclass.h"

#include "game/globals.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "object/objectclass.h"
#include "tube/tubeclass.h"

namespace {

// `first <= index < first + count`. Most tile set tests do not check for a
// missing set (-1), so with no such set in the theater the tiles 0 ..
// count - 2 pass the test; that is the game's behavior and is kept.
bool In_Set(int index, int first, int count)
{
	return first <= index && index < first + count;
}

} // namespace

// gamemd 0x47C520 CellClass::GetBuilding() const
ObjectClass * CellClass::GetBuilding() const
{
	if (Game::IsActive) {
		for (ObjectClass * object = FirstObject; object != nullptr; object = object->NextObject) {
			if (object->WhatAmI() == AbstractType::Building) {
				return object;
			}
		}
	}
	return nullptr;
}

// gamemd 0x4870D0 CellClass::IsSensedByHouse(int) const (?)
bool CellClass::IsSensedByHouse(int houseIndex) const
{
	// The index is not checked against the 24 slots; a higher house index
	// reads the DisguiseSensorsOfHouses that follow, as in the original.
	return SensorsOfHouses[houseIndex] > 0;
}

// gamemd 0x484AB0 CellClass::Tile_Is_Tunnel() const
bool CellClass::Tile_Is_Tunnel() const
{
	return TubeIndex >= 0 && TubeIndex < TubeClass::ArrayCount && Land == LandType::Tunnel;
}

// gamemd 0x485060 CellClass::Tile_Is_Water() const
bool CellClass::Tile_Is_Water() const
{
	return In_Set(IsoTileTypeIndex, IsometricTileTypeClass::WaterSet, 14);
}

// gamemd 0x486380 CellClass::Tile_Is_Blank() const
bool CellClass::Tile_Is_Blank() const
{
	return IsoTileTypeIndex == 0xFFFF || IsoTileTypeIndex == 0;
}

// gamemd 0x4863A0 CellClass::Tile_Is_Ramp() const
bool CellClass::Tile_Is_Ramp() const
{
	return In_Set(IsoTileTypeIndex, IsometricTileTypeClass::RampBase, 20)
		|| In_Set(IsoTileTypeIndex, IsometricTileTypeClass::RampSmooth, 12);
}

// gamemd 0x4863D0 CellClass::Tile_Is_Cliff() const
bool CellClass::Tile_Is_Cliff() const
{
	using Sets = IsometricTileTypeClass;
	int const tile = IsoTileTypeIndex;

	if (Sets::CliffSet != -1 && In_Set(tile, Sets::CliffSet, 40)) {
		return true;
	}

	// A waterfall set is four tiles: its first and last are cliff only at
	// particular cell heights, the middle two always. Each waterfall
	// direction has its own pair of heights.
	struct Waterfall
	{
		int First;
		char HeightA;
		char HeightB;
	};
	Waterfall const waterfalls[] = {
		{Sets::WaterfallEast, 0, 4},
		{Sets::WaterfallWest, 1, 3},
		{Sets::WaterfallSouth, 0, 1},
		{Sets::WaterfallNorth, 2, 3},
	};
	for (Waterfall const & fall : waterfalls) {
		if (fall.First != -1 && In_Set(tile, fall.First, 4)) {
			if (tile != fall.First && tile != fall.First + 3) {
				return true;
			}
			return Height != fall.HeightA && Height != fall.HeightB;
		}
	}

	if (Sets::CliffRamps != -1 && In_Set(tile, Sets::CliffRamps, 20)) {
		return true;
	}
	if (Sets::WaterCaves != -1 && In_Set(tile, Sets::WaterCaves, 4)) {
		return true;
	}
	if (Sets::BridgeSet != -1 && In_Set(tile, Sets::BridgeSet, 16)) {
		return true;
	}
	if (Sets::WoodBridgeSet != -1 && In_Set(tile, Sets::WoodBridgeSet, 16)) {
		return true;
	}
	if (Sets::DestroyableCliffs != -1 && In_Set(tile, Sets::DestroyableCliffs, 2)) {
		return true;
	}
	if (Sets::WaterCliffs != -1 && In_Set(tile, Sets::WaterCliffs, 28)) {
		return true;
	}
	return false;
}

// gamemd 0x4865B0 CellClass::Tile_Is_Shore() const
bool CellClass::Tile_Is_Shore() const
{
	return In_Set(IsoTileTypeIndex, IsometricTileTypeClass::ShorePieces, 42);
}

// gamemd 0x4865D0 CellClass::Tile_Is_Wet() const
bool CellClass::Tile_Is_Wet() const
{
	using Sets = IsometricTileTypeClass;
	int const tile = IsoTileTypeIndex;
	return In_Set(tile, Sets::ShorePieces, 42)
		|| In_Set(tile, Sets::WaterSet, 14)
		|| In_Set(tile, Sets::WaterfallEast, 4)
		|| In_Set(tile, Sets::WaterfallWest, 4)
		|| In_Set(tile, Sets::WaterfallSouth, 4)
		|| In_Set(tile, Sets::WaterfallNorth, 4);
}

// gamemd 0x486650 CellClass::Tile_Is_MiscPave() const
bool CellClass::Tile_Is_MiscPave() const
{
	return In_Set(IsoTileTypeIndex, IsometricTileTypeClass::MiscPaveTile, 14);
}

// gamemd 0x486670 CellClass::Tile_Is_Pave() const
bool CellClass::Tile_Is_Pave() const
{
	return In_Set(IsoTileTypeIndex, IsometricTileTypeClass::PaveTile, 16);
}

// gamemd 0x4866D0 CellClass::Tile_Is_PavedRoad() const
bool CellClass::Tile_Is_PavedRoad() const
{
	return In_Set(IsoTileTypeIndex, IsometricTileTypeClass::PavedRoads, 15);
}

// gamemd 0x4866F0 CellClass::Tile_Is_PavedRoadEnd() const
bool CellClass::Tile_Is_PavedRoadEnd() const
{
	return In_Set(IsoTileTypeIndex, IsometricTileTypeClass::PavedRoadEnds, 4);
}

// gamemd 0x486730 CellClass::Tile_Is_Median() const
bool CellClass::Tile_Is_Median() const
{
	return In_Set(IsoTileTypeIndex, IsometricTileTypeClass::Medians, 14);
}

// gamemd 0x486750 CellClass::Tile_Is_Bridge() const
bool CellClass::Tile_Is_Bridge() const
{
	return IsometricTileTypeClass::BridgeSet != -1
		&& In_Set(IsoTileTypeIndex, IsometricTileTypeClass::BridgeSet, 16);
}

// gamemd 0x486770 CellClass::Tile_Is_WoodBridge() const
bool CellClass::Tile_Is_WoodBridge() const
{
	return IsometricTileTypeClass::WoodBridgeSet != -1
		&& In_Set(IsoTileTypeIndex, IsometricTileTypeClass::WoodBridgeSet, 16);
}

// gamemd 0x486790 CellClass::Tile_Is_ClearToSandLAT() const
bool CellClass::Tile_Is_ClearToSandLAT() const
{
	return In_Set(IsoTileTypeIndex, IsometricTileTypeClass::ClearToSandLat, 16);
}

// gamemd 0x4867B0 CellClass::Tile_Is_Green() const
bool CellClass::Tile_Is_Green() const
{
	return IsoTileTypeIndex == IsometricTileTypeClass::GreenTile
		|| In_Set(IsoTileTypeIndex, IsometricTileTypeClass::ClearToGreenLat, 16);
}
