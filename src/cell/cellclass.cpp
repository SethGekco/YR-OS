#include "cell/cellclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "overlay/overlayclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "session/sessionclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"
#include "tube/tubeclass.h"
#include "types/technotypeclass.h"  // ClassID
#include "types/tiberiumclass.h"

namespace Unsorted {

// The static initializer at 0x49F2F0 (not a function the ledger lists)
// stores these eight offsets into the table at 0x89F688, in FacingType
// order: north is one row up, east one column right.
CellStruct const AdjacentCell[8] = {
	{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1},
};

// The static initializer at 0x49F3A0 stores the same eight offsets in
// leptons (one cell is 256) into the table at 0x89F6D8.
Point2D const AdjacentCoord[8] = {
	{0, -256}, {256, -256}, {256, 0}, {256, 256}, {0, 256}, {-256, 256}, {-256, 0}, {-256, -256},
};

} // namespace Unsorted

namespace {

// `first <= index < first + count`. Most tile set tests do not check for a
// missing set (-1), so with no such set in the theater the tiles 0 ..
// count - 2 pass the test; that is the game's behavior and is kept.
bool In_Set(int index, int first, int count)
{
	return first <= index && index < first + count;
}

// The object-of-a-kind search the five Get* functions share: the first
// object in the cell's (or its bridge's) chain whose WhatAmI is `kind`.
// Nothing is found outside a game.
ObjectClass * Find_Kind(CellClass const & cell, AbstractType kind, bool alt)
{
	if (Game::IsActive) {
		for (ObjectClass * object = alt ? cell.AltObject : cell.FirstObject; object != nullptr; object = object->NextObject) {
			if (object->WhatAmI() == kind) {
				return object;
			}
		}
	}
	return nullptr;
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

// gamemd 0x47C4D0 CellClass::FindObjectOfType(AbstractType, bool) const
ObjectClass * CellClass::FindObjectOfType(AbstractType type, bool alt) const
{
	return Find_Kind(*this, type, alt);
}

// gamemd 0x47C550 CellClass::GetTerrain(bool) const
ObjectClass * CellClass::GetTerrain(bool alt) const
{
	return Find_Kind(*this, AbstractType::Terrain, alt);
}

// gamemd 0x47EBA0 CellClass::GetUnit(bool) const
ObjectClass * CellClass::GetUnit(bool alt) const
{
	return Find_Kind(*this, AbstractType::Unit, alt);
}

// gamemd 0x47EBF0 CellClass::GetAircraft(bool) const
ObjectClass * CellClass::GetAircraft(bool alt) const
{
	return Find_Kind(*this, AbstractType::Aircraft, alt);
}

// gamemd 0x47EC40 CellClass::GetInfantry(bool) const
ObjectClass * CellClass::GetInfantry(bool alt) const
{
	return Find_Kind(*this, AbstractType::Infantry, alt);
}

// gamemd 0x481810 CellClass::GetNeighbourCell(FacingType) const
CellClass * CellClass::GetNeighbourCell(FacingType facing) const
{
	// The direction is compared unsigned, so None (-1) counts as out of
	// range. Quirk: out of range, the register that would carry the result
	// still holds `this`, so the cell returns itself.
	unsigned const direction = static_cast<unsigned>(static_cast<int>(facing));
	if (direction >= 8) {
		return const_cast<CellClass *>(this);
	}
	// The two sums are 16-bit (CONCAT22 in the pseudocode): operator+ on
	// CellStruct truncates the same way.
	CellStruct const neighbour = MapCoords + Unsorted::AdjacentCell[direction & 7];
	return MapClass::Instance.GetCellAt(neighbour);
}

// gamemd 0x4870D0 CellClass::IsSensedByHouse(int) const (?)
bool CellClass::IsSensedByHouse(int houseIndex) const
{
	// The index is not checked against the 24 slots; a higher house index
	// reads the DisguiseSensorsOfHouses that follow, as in the original.
	return SensorsOfHouses[houseIndex] > 0;
}

// gamemd 0x487690 CellClass::IncreaseShroudCounter()
void CellClass::IncreaseShroudCounter()
{
	int const before = ShroudCounter;
	if (before == -1) {
		ShroudCounter = 0; // -1 marks a cell no generator ever covered
	}
	++ShroudCounter;
	if (GapsCoveringThisCell < ShroudCounter) {
		ShroudCounter = GapsCoveringThisCell;
	}
	// The first generator to cover the cell marks it to be shrouded (unless
	// the ceiling is 0 or less, which keeps the counter there).
	if (before < 1 && ShroudCounter > 0) {
		Flags |= static_cast<unsigned>(CellFlag::FlagToShroud);
	}
}

// gamemd 0x487630 CellClass::ReduceShroudCounter()
void CellClass::ReduceShroudCounter()
{
	// Quirk: a counter of exactly 1 is zeroed first and then decremented
	// like every other value, so the last generator leaving puts the cell
	// at -1 (the never-covered marker), not 0.
	if (ShroudCounter == 1) {
		ShroudCounter = 0;
	}
	--ShroudCounter;

	unsigned const alt = AltFlags;
	unsigned const clear = static_cast<unsigned>(AltCellFlag::Mapped) | static_cast<unsigned>(AltCellFlag::NoFog);
	if ((alt & static_cast<unsigned>(AltCellFlag::Mapped)) == 0 || (alt & static_cast<unsigned>(AltCellFlag::NoFog)) == 0) {
		// A cell that was not fully clear is cleared once no generator
		// covers it.
		if (ShroudCounter < 1) {
			AltFlags = alt | clear;
		}
	} else if (ShroudCounter < 1 && (Flags & static_cast<unsigned>(CellFlag::FlagToShroud)) != 0) {
		Flags &= ~static_cast<unsigned>(CellFlag::FlagToShroud);
	}
}

// gamemd 0x4876F0 CellClass::Unshroud()
void CellClass::Unshroud()
{
	AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped) | static_cast<unsigned>(AltCellFlag::NoFog);
	// A covered cell is marked to be shrouded again.
	if (ShroudCounter > 0) {
		Flags |= static_cast<unsigned>(CellFlag::FlagToShroud);
	}
}

// gamemd 0x487CE0 CellClass::RadLevel_Increase(double)
void CellClass::RadLevel_Increase(double amount)
{
	RadLevel = FPU::Chop_Add(amount, RadLevel);
}

// gamemd 0x487D00 CellClass::RadLevel_Decrease(double)
void CellClass::RadLevel_Decrease(double amount)
{
	// The original stores the difference, tests it, and stores it (or
	// zero) again.
	RadLevel = FPU::Chop_Subtract(RadLevel, amount);
	if (RadLevel < 0.0) {
		RadLevel = 0.0;
	}
}

// gamemd 0x485240 CellClass::SetMapCoords(CoordStruct const &)
void CellClass::SetMapCoords(CoordStruct const & coords)
{
	// One dword is copied: the low and high halves of the position's X
	// become the cell's X and Y. YRpp declares the parameter a CoordStruct;
	// the caller must be passing a CellStruct for this to make sense.
	MapCoords.X = static_cast<short>(coords.X & 0xFFFF);
	MapCoords.Y = static_cast<short>(static_cast<unsigned>(coords.X) >> 16);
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

// gamemd 0x486900 CellClass::Tile_Is_DestroyableCliff() const
bool CellClass::Tile_Is_DestroyableCliff() const
{
	// The set is two tiles; no test for a missing set (its default is -2,
	// which no tile index equals).
	return IsoTileTypeIndex == IsometricTileTypeClass::DestroyableCliffs
		|| IsoTileTypeIndex == IsometricTileTypeClass::DestroyableCliffs + 1;
}

// gamemd 0x487C90 CellClass::IsRadiated() const
bool CellClass::IsRadiated() const
{
	return 1.0 < RadLevel;
}

// gamemd 0x487CB0 CellClass::GetRadLevel() const
int CellClass::GetRadLevel() const
{
	// From the disassembly (the pseudocode shows only the tail call to
	// _ftol): the level, or RadLevelMax when the level reaches it, truncated
	// to an integer. The x87 compare sends a NaN level down the "below the
	// cap" path.
	double const cap = static_cast<double>(RulesClass::Instance->RadLevelMax);
	if (!(RadLevel >= cap)) {
		return FPU::Ftol(RadLevel);
	}
	return FPU::Ftol(cap);
}

// gamemd 0x47C3D0 CellClass::FindTechnoNearestTo(Point2D const&, bool, TechnoClass const*)
ObjectClass * CellClass::FindTechnoNearestTo(Point2D const & point, bool alt, ObjectClass const * exclude) const
{
	ObjectClass * nearest = nullptr;
	int nearestDistance = 0;
	for (ObjectClass * object = alt ? AltObject : FirstObject; object != nullptr; object = object->NextObject) {
		if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0 || object == exclude) {
			continue;
		}
		// GetCoords through the vtable (slot 18); only the low byte of each
		// coordinate (the position within the cell) is compared with seven
		// times the point's coordinate, as the original does.
		CoordStruct coords;
		object->GetCoords(&coords);
		double const dy = static_cast<double>((coords.Y & 0xFF) - 7 * point.Y);
		double const dx = static_cast<double>((coords.X & 0xFF) - 7 * point.X);
		// The squares and their sum are exact in a double (small integers);
		// the root is the game's table one, truncated.
		int const distance = FPU::Ftol(Math::sqrt(dy * dy + dx * dx));
		if (nearest == nullptr || distance < nearestDistance) {
			nearest = object;
			nearestDistance = distance;
		}
	}
	return nearest;
}

// gamemd 0x484F20 CellClass::GetTunnel()
TubeClass * CellClass::GetTunnel() const
{
	if (TubeIndex >= 0 && TubeIndex < TubeClass::ArrayCount) {
		return TubeClass::ArrayItems[TubeIndex];
	}
	return nullptr;
}

// gamemd 0x486800 CellClass::DrawObjectsCloaked(int)
bool CellClass::DrawObjectsCloaked(int houseIndex) const
{
	HouseClass const * const player = HouseClass::CurrentPlayer;
	if (player == nullptr) {
		return false;
	}
	// The house bit is taken modulo 32 (a shift count).
	if ((CloakedByHouses & (1u << (houseIndex & 0x1F))) == 0) {
		return false;
	}
	if (houseIndex == player->ArrayIndex) {
		return true;
	}
	return SensorsOfHouses[player->ArrayIndex] < 1;
}

// gamemd 0x480510 CellClass::ConnectsToOverlay(int, int)
bool CellClass::ConnectsToOverlay(int overlayIndex, int facing) const
{
	int const here = OverlayTypeIndex;
	if (here == overlayIndex && here != -1) {
		return true;
	}
	if (overlayIndex == -1) {
		// The three wall overlays the executable knows by their index in
		// the stock [OverlayTypes] order.
		return here == 2 || here == 0x1A || here == 0xF3;
	}
	RulesClass const * const rules = RulesClass::Instance;
	// A gate joins the wall across it: the first kind of gate when the
	// wall comes from the east or west, the second from the north or
	// south; the wall tower joins the first wall from any side. The
	// building's type is read from its Type field (+0x520), which is what
	// its GetType slot answers (MERGE: the TechnoClass base chain).
	if (overlayIndex == 2 || overlayIndex == 0) {
		for (ObjectClass * object = FirstObject; object != nullptr; object = object->NextObject) {
			if (object->WhatAmI() != AbstractType::Building || object->Health <= 0) {
				continue;
			}
			ObjectTypeClass const * const type = object->GetType();
			if ((type == static_cast<ObjectTypeClass const *>(rules->GDIGateOne) && (facing == 2 || facing == 6))
				|| (type == static_cast<ObjectTypeClass const *>(rules->GDIGateTwo) && (facing == 0 || facing == 4))
				|| type == static_cast<ObjectTypeClass const *>(rules->WallTower)) {
				return true;
			}
		}
	}
	if (overlayIndex == 0x1A) {
		for (ObjectClass * object = FirstObject; object != nullptr; object = object->NextObject) {
			if (object->WhatAmI() != AbstractType::Building || object->Health <= 0) {
				continue;
			}
			ObjectTypeClass const * const type = object->GetType();
			if ((type == static_cast<ObjectTypeClass const *>(rules->NodGateOne) && (facing == 2 || facing == 6))
				|| (type == static_cast<ObjectTypeClass const *>(rules->NodGateTwo) && (facing == 0 || facing == 4))) {
				return true;
			}
		}
	}
	return false;
}

// gamemd 0x486690 CellClass::Tile_Is_DirtRoad() const
bool CellClass::Tile_Is_DirtRoad() const
{
	using Sets = IsometricTileTypeClass;
	return In_Set(IsoTileTypeIndex, Sets::DirtRoadJunction, 11)
		|| In_Set(IsoTileTypeIndex, Sets::DirtRoadCurve, 24)
		|| In_Set(IsoTileTypeIndex, Sets::DirtRoadStraight, 66);
}

// gamemd 0x486710 CellClass::Tile_Is_PavedRoadSlope() const
bool CellClass::Tile_Is_PavedRoadSlope() const
{
	return In_Set(IsoTileTypeIndex, IsometricTileTypeClass::PavedRoadSlopes, 4);
}

// gamemd 0x4867E0 CellClass::Tile_Is_NotWater() const
bool CellClass::Tile_Is_NotWater() const
{
	return !In_Set(IsoTileTypeIndex, IsometricTileTypeClass::WaterSet, 14);
}

// gamemd 0x483480 CellClass::RevealCellObjects()
void CellClass::RevealCellObjects()
{
	// Every object standing here (not those on the bridge) is revealed
	// through its vtable (slot 63).
	for (ObjectClass * object = FirstObject; object != nullptr; object = object->NextObject) {
		object->Reveal();
	}
}

// gamemd 0x47EA90 CellClass::RemoveContent(ObjectClass*, bool)
void CellClass::RemoveContent(ObjectClass * object, bool alt)
{
	if (object == nullptr) {
		return;
	}
	ObjectClass *& head = alt ? AltObject : FirstObject;
	bool unlinked = true;
	if (head == object) {
		head = object->NextObject;
	} else {
		// Walk the chain for the link before `object`; a chain that ends
		// without it leaves the object's own link alone.
		ObjectClass * previous = head;
		for (;;) {
			if (previous == nullptr) {
				unlinked = false;
				break;
			}
			ObjectClass * const next = previous->NextObject;
			if (next == object) {
				previous->NextObject = object->NextObject;
				break;
			}
			previous = next;
		}
	}
	if (unlinked) {
		object->NextObject = nullptr;
	}
	// Anything but infantry that stands still gives its occupation bits
	// back: a building those of this cell's centre, anything else those
	// under its own position.
	if (object->WhatAmI() != AbstractType::Infantry && object->IsStandingStill()) {
		if (object->WhatAmI() == AbstractType::Building) {
			CoordStruct const centre{MapCoords.X * 256 + 128, MapCoords.Y * 256 + 128, 0};
			object->UnmarkAllOccupationBits(centre);
			return;
		}
		CoordStruct const location = object->Location;
		object->UnmarkAllOccupationBits(location);
	}
}

#include "foot/footclass.h"
#include "trigger/tagclass.h"

DynamicVectorClass<CellStruct> CellClass::TaggedCells;

// gamemd 0x486890 CellClass::GetCenterCoords(CoordStruct *) const
CoordStruct * CellClass::GetCenterCoords(CoordStruct * result) const
{
	// GetCoords through the vtable (slot 18), raised by the bridge height
	// on a bridge head.
	GetCoords(result);
	if ((Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) {
		result->Z += Unsorted::BridgeHeight;
	}
	return result;
}

namespace {

// One ramp kind of GetFloorHeight's table at 0x81C900 (20 entries of five
// doubles): the rise is X * XCoefficient + Y * YCoefficient (each scaled by
// LevelHeight / 256) + Offset + Offset2, held between 0 and Maximum.
struct SlopePlane
{
	double XCoefficient;
	double YCoefficient;
	double Offset;
	double Maximum;
	double Offset2;
};

// The table is a function-local static of the executable, initialized on
// the first call from LevelHeight (the first entry's X, Y and Offset are
// compile-time constants in .data: 1, 0, 0; everything from its Maximum on
// is stored by the initializer at 0x47B3ED..0x47BA8E).
struct SlopeTable
{
	SlopePlane Planes[20];
};

SlopeTable Make_Slope_Table()
{
	double const h = static_cast<double>(Unsorted::LevelHeight);
	double const half = FPU::Chop_Multiply(h, 0.5);
	double const twice = FPU::Chop_Add(h, h);
	return SlopeTable{{
		{1.0, 0.0, 0.0, h, 0.0},       // 1: rising toward +X
		{0.0, 1.0, 0.0, h, 0.0},       // 2: rising toward +Y
		{-1.0, 0.0, h, h, 0.0},        // 3: rising toward -X
		{0.0, -1.0, h, h, 0.0},        // 4: rising toward -Y
		{1.0, 1.0, -h, h, 0.0},        // 5..8: one corner raised
		{-1.0, 1.0, 0.0, h, 0.0},
		{-1.0, -1.0, h, h, 0.0},
		{1.0, -1.0, 0.0, h, 0.0},
		{1.0, 1.0, 0.0, h, 0.0},       // 9..12: three corners raised
		{-1.0, 1.0, h, h, 0.0},
		{-1.0, -1.0, twice, h, 0.0},
		{1.0, -1.0, h, h, 0.0},
		{1.0, 1.0, 0.0, twice, 0.0},   // 13..16: two levels along a diagonal
		{-1.0, 1.0, h, twice, 0.0},
		{-1.0, -1.0, twice, twice, 0.0},
		{1.0, -1.0, h, twice, 0.0},
		{0.0, 0.0, 0.0, half, half},   // 17..20: flat at half a level
		{0.0, 0.0, h, half, -half},
		{0.0, 0.0, 0.0, half, half},
		{0.0, 0.0, h, half, -half},
	}};
}

SlopePlane const * Slope_Planes()
{
	static SlopeTable const table = Make_Slope_Table();
	return table.Planes;
}

} // namespace

// gamemd 0x47B3A0 CellClass::GetFloorHeight(Point2D const &) const
int CellClass::GetFloorHeight(Point2D const & position) const
{
	// From the disassembly. The base is Level * LevelHeight plus a half,
	// truncated: for a negative level that truncation lands one lepton
	// above the product (quirk kept).
	double const levels = static_cast<double>(static_cast<int>(Level) * Unsorted::LevelHeight);
	int const base = FPU::Ftol(FPU::Chop_Add(levels, 0.5));
	if (SlopeIndex == 0) {
		return base;
	}
	if (SlopeIndex > 20) {
		// Deliberate change: the original indexes past the 20-entry table
		// into whatever .data holds there; such a cell answers its level.
		return base;
	}
	SlopePlane const & plane = Slope_Planes()[SlopeIndex - 1];
	// The second static: LevelHeight / 256, computed once as a double.
	static double const scale = FPU::Chop_Multiply(static_cast<double>(Unsorted::LevelHeight), 0.00390625);
	double const y = static_cast<double>(position.Y & 0xFF);
	double const x = static_cast<double>(position.X & 0xFF);
	double rise = FPU::Chop_Multiply(FPU::Chop_Multiply(y, plane.YCoefficient), scale);
	rise = FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Multiply(x, plane.XCoefficient), scale), rise);
	rise = FPU::Chop_Add(rise, plane.Offset);
	rise = FPU::Chop_Add(rise, plane.Offset2);
	if (rise < 0.0) {
		rise = 0.0;
	}
	if (rise > plane.Maximum) {
		rise = plane.Maximum;
	}
	return FPU::Ftol(FPU::Chop_Add(static_cast<double>(base), rise));
}

// gamemd 0x47C5A0 CellClass::GetSomeObject(const CoordStruct&, bool)
ObjectClass * CellClass::GetSomeObject(CoordStruct const & coords, bool alt) const
{
	if (Game::IsActive) {
		for (ObjectClass * object = FirstObject; object != nullptr; object = object->NextObject) {
			if (object->WhatAmI() == AbstractType::Aircraft) {
				return object;
			}
		}
	}
	// The X and Y of the position are read as a Point2D.
	ObjectClass * const techno = FindTechnoNearestTo(Point2D{coords.X, coords.Y}, alt, nullptr);
	if (techno != nullptr) {
		return techno;
	}
	if (Game::IsActive) {
		for (ObjectClass * object = FirstObject; object != nullptr; object = object->NextObject) {
			if (object->WhatAmI() == AbstractType::Terrain) {
				return object;
			}
		}
	}
	return nullptr;
}

// gamemd 0x485250 CellClass::ReplaceTag(TagClass*)
void CellClass::ReplaceTag(TagClass * tag)
{
	if (AttachedTag != nullptr) {
		--AttachedTag->InstanceCount;
	}
	AttachedTag = tag;
	if (tag != nullptr) {
		TaggedCells.AddItem(MapCoords); // inlined in the original
		++AttachedTag->InstanceCount;
	}
}

// gamemd 0x487D70 CellClass::TryAssignJumpjet(FootClass*)
bool CellClass::TryAssignJumpjet(FootClass * jumpjet)
{
	FootClass * const occupant = Jumpjet;
	if (jumpjet == nullptr) {
		// The old occupant, if it really is a foot, is told it occupies the
		// no-cell value: the CellStruct at 0x89E748, which 0x47B2F0 zeroes.
		if (occupant != nullptr && (occupant->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0) {
			occupant->Jumpjet_OccupyCell(CellStruct{0, 0});
		}
		Jumpjet = nullptr;
		return true;
	}
	if (occupant != nullptr && occupant != jumpjet) {
		return false;
	}
	Jumpjet = jumpjet;
	if ((jumpjet->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0) {
		jumpjet->Jumpjet_OccupyCell(MapCoords);
	}
	return true;
}

// gamemd 0x4810A0 CellClass::OccupationBitOfPosition(CoordStruct const &) (?)
int CellClass::OccupationBitOfPosition(CoordStruct const & coords)
{
	// The position within the cell (the low byte of each coordinate) as a
	// signed offset from the centre; the distance is rounded toward zero.
	unsigned const x = static_cast<unsigned>(coords.X);
	unsigned const y = static_cast<unsigned>(coords.Y);
	double const dy = static_cast<double>(static_cast<int>((y & 0xFF) - 0x80));
	double const dx = static_cast<double>(static_cast<int>((x & 0xFF) - 0x80));
	int const distance = FPU::Ftol(Math::sqrt(dy * dy + dx * dx));
	if (distance < 60) {
		return 0;
	}
	int quarter = (x & 0xFF) > 0x80 ? 1 : 0;
	if ((y & 0xFF) > 0x80) {
		quarter |= 2;
	}
	if (quarter == 0) {
		return 0;
	}
	return quarter + 1;
}

// gamemd 0x485200 CellClass::GetClassID(ClassID *) const
long CellClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xC1BF99CE, 0x11D21A8C, 0x60007581, 0xB55B0508.
	*id = ClassID{0xC1BF99CE, 0x1A8C, 0x11D2, {0x81, 0x75, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x47E8A0 CellClass::AddContent(ObjectClass*, bool)
void CellClass::AddContent(ObjectClass * object, bool alt)
{
	ObjectClass * head = alt ? AltObject : FirstObject;
	if (object == nullptr) {
		return;
	}

	if (object->WhatAmI() == AbstractType::Building && head != nullptr) {
		// A building goes behind everything already here.
		ObjectClass * last = head;
		while (last->NextObject != nullptr) {
			last = last->NextObject;
		}
		last->NextObject = object;
		object->NextObject = nullptr;
	} else if (head == nullptr || head->NextObject != object) {
		// Everything else goes to the front. Nothing guards against an
		// object that is already the head (it would then follow itself);
		// only the object that is the second link is left alone.
		object->NextObject = head;
		if (alt) {
			AltObject = object;
		} else {
			FirstObject = object;
		}
	}

	// The player at this computer sees what arrives on a cell that is
	// neither shrouded nor fogged; outside a campaign (GameMode 0) the
	// object is told so even when the cell is hidden. Fog is only asked
	// about when the cell is not shrouded.
	CoordStruct const center{MapCoords.X * 256 + 128, MapCoords.Y * 256 + 128, GetFloorHeight(Point2D{0x80, 0x80})};
	bool const hidden = MapClass::Instance.IsLocationShrouded(center) || MapClass::Instance.IsLocationFogged(center);
	if (!hidden || SessionClass::Instance.GameMode != 0) {
		object->DiscoveredBy(HouseClass::CurrentPlayer);
	}

	if (object->WhatAmI() != AbstractType::Infantry && object->IsStandingStill()) {
		if (object->WhatAmI() == AbstractType::Building) {
			// At ground level under the cell's centre, whatever the ramp.
			object->MarkAllOccupationBits(CoordStruct{MapCoords.X * 256 + 128, MapCoords.Y * 256 + 128, 0});
		} else {
			object->MarkAllOccupationBits(object->Location);
		}
	}
}

// gamemd 0x480A30 CellClass::GetCellCoords(CoordStruct*) const
CoordStruct * CellClass::GetCellCoords(CoordStruct * result) const
{
	int const height = GetFloorHeight(Point2D{0x80, 0x80});
	result->X = MapCoords.X * 256 + 128;
	result->Y = MapCoords.Y * 256 + 128;
	result->Z = height;
	return result;
}

// gamemd 0x486840 CellClass::GetCoords(CoordStruct *) const
CoordStruct * CellClass::GetCoords(CoordStruct * result) const
{
	int const x = MapCoords.X * 256 + 128;
	int const y = MapCoords.Y * 256 + 128;
	// The whole coordinates go in; GetFloorHeight keeps their low bytes
	// (0x80, 0x80), so this is the height at the centre.
	int const height = GetFloorHeight(Point2D{x, y});
	result->X = x;
	result->Y = y;
	result->Z = height;
	return result;
}

// gamemd 0x487950 CellClass::IsShrouded() const
bool CellClass::IsShrouded() const
{
	CoordStruct center;
	GetCellCoords(&center);
	return MapClass::Instance.IsLocationShrouded(center);
}

// gamemd 0x4879B0 CellClass::IsFogged()
bool CellClass::IsFogged() const
{
	CoordStruct center;
	GetCellCoords(&center);
	return MapClass::Instance.IsLocationFogged(center);
}

// gamemd 0x485010 CellClass::GetContainedTiberiumIndex() const
int CellClass::GetContainedTiberiumIndex() const
{
	return OverlayClass::GetTiberiumType(OverlayTypeIndex);
}

// gamemd 0x484FF0 CellClass::GetUIName() const
WideChar const * CellClass::GetUIName() const
{
	int const index = OverlayClass::GetTiberiumType(OverlayTypeIndex);
	if (index == -1) {
		return nullptr;
	}
	return TiberiumClass::ArrayItems[index]->UIName;
}

// gamemd 0x485020 CellClass::GetContainedTiberiumValue() const
int CellClass::GetContainedTiberiumValue() const
{
	int const index = OverlayClass::GetTiberiumType(OverlayTypeIndex);
	if (index == -1) {
		return 0;
	}
	// OverlayData is the ore's frame: one unit of ore per step, the first
	// frame being one unit.
	return TiberiumClass::ArrayItems[index]->Value * (OverlayData + 1);
}

// gamemd 0x481870 CellClass::UpdateThreat(unsigned int, int)
void CellClass::UpdateThreat(unsigned houseIndex, int delta)
{
	int const index = MapClass::GetThreatPosedIndex(MapCoords);
	for (int i = 0; i < HouseClass::ArrayCount; ++i) {
		HouseClass * const house = HouseClass::ArrayItems[i];
		if (house != nullptr && house->ArrayIndex != static_cast<int>(houseIndex)
		    && !house->IsAlliedWith(static_cast<int>(houseIndex))) {
			house->AdjustThreatPosed(index, delta);
		}
	}
}

// gamemd 0x4838E0 CellClass::CanTiberiumGerminate(TiberiumClass*)
bool CellClass::CanTiberiumGerminate(TiberiumClass const * /*tiberium*/) const
{
	if (!MapClass::Instance.IsWithinUsableArea(MapCoords, true)) {
		return false;
	}
	// Neither a bridge head nor the body of a bridge.
	if ((static_cast<unsigned>(Flags) & 0x500u) != 0) {
		return false;
	}

	if (Game::IsActive) {
		// Only the first building of the chain is looked at: alive and
		// visible, it keeps ore off; dead or invisible, the search stops
		// all the same.
		for (ObjectClass * object = FirstObject; object != nullptr; object = object->NextObject) {
			if (object->WhatAmI() == AbstractType::Building) {
				BuildingClass const * const building = static_cast<BuildingClass const *>(object);
				if (building->Health > 0 && !building->Type->Invisible && !building->Type->InvisibleInGame) {
					return false;
				}
				break;
			}
		}
		// The executable tests the flag again here; nothing between the
		// two tests can change it.
		for (ObjectClass * object = FirstObject; object != nullptr; object = object->NextObject) {
			if (object->WhatAmI() == AbstractType::Terrain) {
				if (static_cast<TerrainClass const *>(object)->Type->SpawnsTiberium) {
					return false;
				}
				break;
			}
		}
	}

	if (!GroundType::Array[static_cast<int>(Land)].Buildable) {
		return false;
	}
	if (OverlayTypeIndex != -1) {
		return false;
	}
	if (SlopeIndex != 0) {
		return false;
	}
	// A tile index outside the theater's tiles passes.
	if (IsoTileTypeIndex >= 0 && IsoTileTypeIndex < IsometricTileTypeClass::Array.Count
	    && !IsometricTileTypeClass::Array.Items[IsoTileTypeIndex]->AllowTiberium) {
		return false;
	}
	return true;
}

#include "housetype/housetypeclass.h"
#include "overlaytype/overlaytypeclass.h"

// gamemd 0x47D210 CellClass::SetWallOwner()
void CellClass::SetWallOwner()
{
	if (OverlayTypeIndex == -1 || !OverlayTypeClass::ArrayItems[OverlayTypeIndex]->Wall) {
		return;
	}
	int owner = -1;
	int nearest = 0x7FFFFFFF;
	// The count is read again on every pass.
	for (int index = 0; index < BuildingClass::Array.Count; ++index) {
		BuildingClass * const building = BuildingClass::Array.Items[index];
		if (building->IsAlive && building->IsOnMap && building->Owner->Type->WallOwner) {
			int const distance = building->DistanceFrom3D(this);
			if (distance < nearest) {
				nearest = distance;
				owner = building->GetOwningHouseIndex(); // slot 14
			}
		}
	}
	WallOwnerIndex = owner;
}
