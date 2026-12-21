#include "cell/cellclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "foggedobject/foggedobjectclass.h"
#include "game/globals.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "library/alpha2.h"
#include "library/alpha5.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "lighting/lightconvertclass.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "overlay/overlayclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "saveload/classids.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "tactical/pixelfxclass.h"
#include "techno/technoclass.h"
#include "techno/veterancystruct.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"
#include "tube/tubeclass.h"
#include "types/technotypeclass.h"  // ClassID
#include "types/tiberiumclass.h"

#include <new>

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

// The executable stores every field below, the vtables, then the unique id
// (0x410230, through the interface at +0x04). Of the members with a default
// in the header (the same values: zeros, -1 for the owners, overlay,
// smudge, tube and the two frames before InViewportRect, 0xFF at +0x118)
// only those whose old defaults differed are listed here. Three stores
// keep part of the memory: AltFlags loses only its low five bits, Flags
// only its low 23, and the two occupation words only their low bytes; a
// fresh object is zero there, and so are they here.
// gamemd 0x47BBF0 CellClass::CellClass()
CellClass::CellClass()
	: IsoTileTypeIndex(0xFFFF)  // +0x38
	, VisibleFrame(-1)          // +0x5C
	, Intensity(0x10000)        // +0x104
	, Intensity_Normal(1000)    // +0x10A
	, Intensity_Terrain(1000)   // +0x10C
	, Color1_Blue(1000)         // +0x10E
	, Color2_Red(1000)          // +0x110
	, Color2_Green(1000)        // +0x112
	, Color2_Blue(1000)         // +0x114
	, Visibility(-2)            // +0x120
	, Foggedness(-2)            // +0x121
	, ShroudCounter(1)          // +0x130
{
	// MapCoords is the CellStruct at 0x89E748, which 0x47B2F0 zeroes.
	AltFlags &= ~0x1Fu;          // +0x12C
	Flags &= 0xFF800000u;        // +0x140
	OccupationFlags &= ~0xFFu;   // +0x124 (a byte store)
	AltOccupationFlags &= ~0xFFu; // +0x128 (a byte store)
	Create_ID();                 // 0x410230
}

// The deleting destructor (slot 8) is this body and the memory freed under
// flag 1; `delete` stands for both.
// gamemd 0x47BB60 CellClass::~CellClass() (?)
// gamemd 0x487E80 CellClass::~CellClass() (deleting)
CellClass::~CellClass()
{
	if (FoggedObjects != nullptr) { // +0x28
		delete FoggedObjects;       // slot 0, flag 1
		FoggedObjects = nullptr;
	}
	// The glint TacticalClass::DrawPixelEffects made goes the same way.
	if (PixelFX != nullptr) { // +0xFC
		delete PixelFX;       // slot 0, flag 1
		PixelFX = nullptr;
	}
	FirstObject = nullptr; // +0xE4
	// The palette's count is lowered (in a game only) and the pointer
	// cleared, except for a cell at the zero cell (0x89E748), whose palette
	// keeps the count it was given (kept).
	if ((MapCoords.X != 0 || MapCoords.Y != 0) && LightConvert != nullptr) { // +0x24, +0x34
		if (Game::IsActive) {
			--LightConvert->RefCount; // +0x194
		}
		LightConvert = nullptr;
	}
}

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

// gamemd 0x487EA0 Adjacent_Cell(CellStruct *, CellStruct const *, int) (?)
CellStruct * Adjacent_Cell(CellStruct * result, CellStruct const * cell, int direction)
{
	CellStruct const & step = Unsorted::AdjacentCell[direction & 7]; // 0x89F688
	*result = CellStruct{static_cast<short>(step.X + cell->X), static_cast<short>(step.Y + cell->Y)};
	return result;
}

// gamemd 0x484AE0 CellClass::IsAtTunnelMouth() const (?)
bool CellClass::IsAtTunnelMouth() const
{
	if (Tile_Is_Tunnel()) { // inlined: TubeIndex +0x116, 0x8B4148, Land +0xEC
		return true;
	}
	// Northward, the first two steps through CellStruct::operator+
	// (0x42D510), the third through Adjacent_Cell.
	if (CellClass const * const first = MapClass::Instance.GetCellAt(MapCoords + Unsorted::AdjacentCell[0])) { // +0x24; 0x5657A0
		if (CellClass const * const second = MapClass::Instance.GetCellAt(first->MapCoords + Unsorted::AdjacentCell[0])) {
			if (first->Tile_Is_Tunnel() && !second->Tile_Is_Tunnel()) {
				return true;
			}
			CellStruct step;
			if (CellClass const * const third = MapClass::Instance.GetCellAt(*Adjacent_Cell(&step, &second->MapCoords, 0))) {
				if (second->Tile_Is_Tunnel() && !third->Tile_Is_Tunnel()) {
					return true;
				}
			}
		}
	}
	// Westward.
	CellStruct step;
	CellClass const * const first = MapClass::Instance.GetCellAt(*Adjacent_Cell(&step, &MapCoords, 6));
	if (first == nullptr) {
		return false;
	}
	CellClass const * const second = MapClass::Instance.GetCellAt(*Adjacent_Cell(&step, &first->MapCoords, 6));
	if (second == nullptr) {
		return false;
	}
	if (first->Tile_Is_Tunnel() && !second->Tile_Is_Tunnel()) {
		return true;
	}
	CellClass const * const third = MapClass::Instance.GetCellAt(*Adjacent_Cell(&step, &second->MapCoords, 6));
	if (third == nullptr) {
		return false;
	}
	// The last pair through the out-of-line Tile_Is_Tunnel (0x484AB0).
	return second->Tile_Is_Tunnel() && !third->Tile_Is_Tunnel();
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
			return SubTileIndex != fall.HeightA && SubTileIndex != fall.HeightB;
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
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 TrainBridgeSet (1.05): the rail set's too.
		if (Library::Alpha2::Tile_Is_Rail_Bridge(this)) {
			return true;
		}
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

// gamemd 0x481670 CellClass::ScatterContent(CoordStruct const &, bool, bool, bool)
void CellClass::ScatterContent(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination, bool alt)
{
	// An elite techno on the cell makes everyone move; looked for only
	// when the move is not forced already.
	bool elite = false;
	if (!ignoreDestination) {
		for (ObjectClass * object = alt ? AltObject : FirstObject; object != nullptr; object = object->NextObject) { // +0xE8, +0xE4, +0x30
			TechnoClass * const techno = AbstractClass::AsTechno(object);
			if (techno != nullptr && techno->Veterancy.IsElite()) { // +0x150
				elite = true;
				break;
			}
		}
	}

	// The chain is copied into a local DynamicVectorClass (growing by 10;
	// an object it cannot take is left out) before anyone moves.
	DynamicVectorClass<ObjectClass *> objects;
	for (ObjectClass * object = alt ? AltObject : FirstObject; object != nullptr; object = object->NextObject) {
		objects.AddItem(object);
	}

	for (int i = 0; i < objects.Count; ++i) {
		ObjectClass * const object = objects.Items[i];
		TechnoClass * const techno = AbstractClass::AsTechno(object);
		// LIBRARY Delta4 (Phobos 0.4): an elite on the cell no longer moves
		// everyone.
		bool const asked = (Library::Points ? Library::Delta4::Elite_Asks(elite) : elite) || ignoreDestination
			|| RulesClass::Instance->PlayerScatter // +0x17ED
			|| (techno != nullptr
				&& (techno->HasAbility(3) // scatter
					|| techno->Owner->IQLevel2 >= RulesClass::Instance->IQScatter)); // +0x21C, +0x24C, +0x144C
		if (asked) {
			object->Scatter(coords, ignoreMission, ignoreDestination); // slot 93 (+0x174)
		}
	}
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
	if constexpr (Library::Points) {
		// LIBRARY Delta3 (Phobos 0.3): EWGates=/NSGates= gates join walls.
		if (Library::Delta3::Gate_Links_Wall(this, overlayIndex, facing)) {
			return true;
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

// gamemd 0x47B360 CellClass::CellClass(noinit_t) (?)
void CellClass::ConstructNoInit()
{
	// AbstractClass's no-init constructor (0x4101C0) sets the vtables only.
	LightConvert = nullptr; // +0x34
	Passability = 0;        // +0x4C
	// The four vtable words (0x7E4EEC ..) have no counterpart here.
}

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
	if constexpr (Fixes::Enabled) {
		// FIX CellFloorSlopeBound: the executable indexes past the 20-entry
		// slope table into whatever its .data holds there (C++ cannot
		// reproduce those bytes; the default build reads past this table);
		// this answers the cell's level for such a cell.
		if (SlopeIndex > 20) {
			return base;
		}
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

// gamemd 0x485130 CellClass::PointerGotInvalid(AbstractClass*) (?)
void CellClass::PointerGotInvalid(AbstractClass * pointer)
{
	if (static_cast<AbstractClass *>(AttachedTag) == pointer) {
		if (AttachedTag != nullptr) {
			--AttachedTag->InstanceCount;
		}
		AttachedTag = nullptr;
		// Also with a null `pointer` on a cell without a tag: the cell's
		// position leaves the list if it is in it. The removal is inlined
		// in the original.
		int const index = TaggedCells.FindItemIndex(MapCoords);
		if (index != -1) {
			TaggedCells.RemoveItem(index);
		}
	}
	if (static_cast<AbstractClass *>(BridgeOwnerCell) == pointer) {
		BridgeOwnerCell = nullptr;
	}
	if (unknown_30 == pointer) {
		unknown_30 = nullptr;
	}
	// The original asks a null `pointer` for its kind here (a crash); a
	// null pointer is no fogged object.
	if (FoggedObjects != nullptr && pointer != nullptr && pointer->WhatAmI() == AbstractType::FoggedObject) {
		FoggedObjectClass * const fogged = static_cast<FoggedObjectClass *>(pointer);
		int const index = FoggedObjects->FindItemIndex(fogged);
		if (index != -1) {
			FoggedObjects->RemoveItem(index);
		}
	}
}

// The offset of each infantry sub-position from the cell's corner (the five
// CoordStructs at 0x89E9F0, stored by the static initializer 0x48E480): the
// centre, then the four quarters' centres in the order north-west,
// north-east, south-west, south-east.
CoordStruct const CellClass::SubpositionOffset[5] = {
	{128, 128, 0}, {64, 64, 0}, {192, 64, 0}, {64, 192, 0}, {192, 192, 0},
};

namespace {

// The order the other sub-positions are tried in when the wanted one is
// taken, by wanted sub-position (the bytes at 0x81CC84) ...
unsigned char const SubpositionFallback[5][4] = {
	{1, 2, 3, 4}, {0, 2, 3, 4}, {0, 1, 4, 3}, {0, 1, 4, 2}, {0, 2, 3, 1},
};

// ... and the four orders one is picked from at random for a position near
// the centre (the bytes at 0x81CC98).
unsigned char const SubpositionRandom[4][4] = {
	{1, 2, 3, 4}, {2, 3, 4, 1}, {3, 4, 1, 2}, {4, 1, 2, 3},
};

} // namespace

// gamemd 0x481180 CellClass::FindInfantrySubposition(CoordStruct*, const CoordStruct&, bool, bool, bool)
CoordStruct * CellClass::FindInfantrySubposition(CoordStruct * result, CoordStruct const & coords, bool ignoreContents,
	bool alt, bool useCellCoords)
{
	// The wanted sub-position: the same arithmetic as OccupationBitOfPosition
	// (0x4810A0), inlined in the original.
	int const wanted = OccupationBitOfPosition(coords);

	// The corner the offsets are added to. The height stored here is never
	// used: the result's comes from the map under `coords` below.
	int cornerX;
	int cornerY;
	if (useCellCoords) {
		CoordStruct own;
		CoordStruct const * const position = GetCoords(&own);
		cornerX = position->X - static_cast<int>(static_cast<unsigned>(position->X) & 0xFF);
		cornerY = position->Y - static_cast<int>(static_cast<unsigned>(position->Y) & 0xFF);
	} else {
		cornerX = coords.X - static_cast<int>(static_cast<unsigned>(coords.X) & 0xFF);
		cornerY = coords.Y - static_cast<int>(static_cast<unsigned>(coords.Y) & 0xFF);
	}
	unsigned const occupied = alt ? AltOccupationFlags : OccupationFlags;

	int spot = wanted;
	if (!ignoreContents) {
		// A vehicle here (on the bridge with `alt`): no room.
		if ((occupied & 0x20) != 0) {
			*result = CoordStruct{0, 0, 0}; // the zero CoordStruct at 0x89E778
			return result;
		}
		// An object on the ground (the ground's flags even with `alt`):
		// only an open gate lets infantry in.
		if ((OccupationFlags & 0x40) != 0) {
			ObjectClass * const object = FindObjectOfType(AbstractType::Building, false);
			if (object == nullptr || !static_cast<BuildingClass *>(object)->Type->Gate
				|| !static_cast<BuildingClass *>(object)->IsTraversable()) {
				*result = CoordStruct{0, 0, 0};
				return result;
			}
		}
		unsigned char const * order;
		bool search = true;
		if (wanted == 0) {
			order = SubpositionRandom[ScenarioClass::Instance->Random.RandomRanged(0, 3)];
		} else if (wanted == 1) {
			// Quirk: unreachable in practice (OccupationBitOfPosition gives
			// 0 or 2..4); it would search without looking at position 1.
			order = SubpositionFallback[1];
		} else if ((occupied & 0xFF & (1u << wanted)) == 0) {
			search = false; // the wanted position is free
			order = nullptr;
		} else {
			order = SubpositionFallback[wanted];
		}
		if (search) {
			// Quirk: positions 0 (the centre) and 1 are skipped wherever
			// they come in the order, so only 2, 3 and 4 are ever given
			// out by a search.
			int index = 0;
			for (;; ++index) {
				if (index >= 4) {
					*result = CoordStruct{0, 0, 0};
					return result;
				}
				spot = order[index];
				if (spot != 0 && spot != 1 && (occupied & 0xFF & (1u << spot)) == 0) {
					break;
				}
			}
		}
	}
	int height = MapClass::Instance.GetZPos(coords);
	if (alt) {
		height += Unsorted::BridgeHeight;
	}
	result->X = SubpositionOffset[spot].X + cornerX;
	result->Y = SubpositionOffset[spot].Y + cornerY;
	result->Z = height;
	return result;
}

// gamemd 0x4834A0 CellClass::IsClearToMove(SpeedType, bool, bool, int, MovementZone, int, bool)
bool CellClass::IsClearToMove(int speedType, bool ignoreInfantry, bool ignoreVehicles, int zone,
	MovementZone movementZone, int level, bool isBridge) const
{
	if (speedType == 4) { // Winged
		return true;
	}
	if (zone != -1 && zone != MapClass::Instance.GetMovementZoneType(MapCoords, movementZone, isBridge)) {
		return false;
	}
	bool const bridgeHead = (Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0;
	if (level != -1) {
		if (level == Level) {
			if (bridgeHead && !isBridge) {
				return false;
			}
		} else if (!bridgeHead || level != Level + 4) {
			return false;
		}
	}
	bool const onBridge = (level == -1 || level == Level + 4) && bridgeHead;
	// The low byte of the flags only.
	unsigned occupied = (onBridge ? AltOccupationFlags : OccupationFlags) & 0xFF;
	if (ignoreInfantry) {
		occupied &= 0xE0;
	}
	if (ignoreVehicles) {
		occupied &= 0x5F;
	}
	if (occupied != 0) {
		return false;
	}
	int land = static_cast<int>(Land);
	if (OverlayTypeIndex != -1) {
		OverlayTypeClass const * const overlay = OverlayTypeClass::Array.Items[OverlayTypeIndex];
		if (overlay != nullptr && overlay->Wall) {
			// A wall: the destroyers and CrusherAll go through any, the
			// crushers through a crushable one; the ground then counts as
			// clear.
			bool const crusher = movementZone == MovementZone::Crusher || movementZone == MovementZone::AmphibiousCrusher;
			if (movementZone != MovementZone::Destroyer && movementZone != MovementZone::AmphibiousDestroyer
				&& movementZone != MovementZone::InfantryDestroyer && !(crusher && overlay->Crushable)
				&& movementZone != MovementZone::CrusherAll) {
				return false;
			}
			land = 0;
		}
	}
	// Exactly zero: an integer-free comparison, so no x87 mode matters.
	if (GroundType::Array[land].Cost[speedType] == 0.0f && !onBridge) {
		return false;
	}
	return true;
}

// gamemd 0x47C620 CellClass::CanThisExistHere(SpeedType, BuildingTypeClass*, HouseClass*)
bool CellClass::CanThisExistHere(int speedType, BuildingTypeClass const * type, HouseClass const * house) const
{
	if (Unsorted::ScenarioInit != 0) {
		return true;
	}
	unsigned const bridge = static_cast<unsigned>(CellFlag::BridgeHead) | static_cast<unsigned>(CellFlag::BridgeBody);
	if (type != nullptr) {
		if (type->LaserFence) {
			// A laser fence section: no building and no terrain object
			// (both seen only during a game).
			// LIBRARY Delta3 CanBeBuiltOn= (Phobos 0.3): not a terrain object
			// the fence may stand on.
			if (Find_Kind(*this, AbstractType::Building, false) != nullptr
				|| (Find_Kind(*this, AbstractType::Terrain, false) != nullptr
					&& !(Library::Points && Library::Delta3::Buildable_Terrain(Find_Kind(*this, AbstractType::Terrain, false))))) {
				return false;
			}
		} else if (!type->LaserFencePost && !type->Gate && type->ToTile != nullptr) {
			// A building that turns into a tile: the tile here must be
			// replaceable and no building may stand here. Quirk: nothing
			// else on the cell is looked at.
			int const tile = IsoTileTypeIndex;
			if (tile >= 0 && tile < IsometricTileTypeClass::Array.Count && !IsometricTileTypeClass::Array.Items[tile]->Morphable) {
				return false;
			}
			if (Find_Kind(*this, AbstractType::Building, false) != nullptr) {
				return false;
			}
		} else {
			// What stands here: an aircraft, else the techno nearest the
			// cell's corner, else a terrain object.
			ObjectClass * object = Find_Kind(*this, AbstractType::Aircraft, false);
			if (object == nullptr) {
				object = FindTechnoNearestTo(Point2D{0, 0}, false, nullptr);
			}
			if (object == nullptr) {
				object = FindObjectOfType(AbstractType::Terrain, false);
				if constexpr (Library::Points) {
					// LIBRARY Delta3 CanBeBuiltOn= (Phobos 0.3): one the
					// building may stand on.
					if (Library::Delta3::Buildable_Terrain(object)) {
						object = nullptr;
					}
				}
			}
			if (object != nullptr) {
				// Only a fence post or a gate may share the cell, and only
				// with a laser fence section of the same house.
				if (!type->LaserFencePost && !type->Gate) {
					return false;
				}
				if (object->WhatAmI() != AbstractType::Building
					|| !static_cast<BuildingClass const *>(object)->Type->LaserFence
					|| object->GetOwningHouse() != house) {
					return false;
				}
			}
			// Nothing but a building's or an object's bit may be set.
			if ((OccupationFlags & 0x3F) != 0) {
				// LIBRARY Delta3 CanBeBuiltOn= (Phobos 0.3): but those of
				// terrain objects the building may stand on.
				if (!(Library::Points && (OccupationFlags & 0x3F & ~Library::Delta3::Buildable_Bits(this)) == 0)) {
					return false;
				}
			}
		}
	}

	// Inside the map: the usable area, or with the armageddon switch
	// (0xA8ED6B) any legal cell.
	if (!Unsorted::ArmageddonMode) {
		if (!MapClass::Instance.IsWithinUsableArea(this, true)) {
			return false;
		}
	} else if (!MapClass::Instance.CoordinatesLegal(MapCoords)) {
		return false;
	}

	int const overlay = OverlayTypeIndex;
	if (overlay != -1) {
		HouseClass const * const wallOwner = WallOwnerIndex >= 0 ? HouseClass::ArrayItems[WallOwnerIndex] : nullptr;
		RulesClass const * const rules = RulesClass::Instance;
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 (Ares 0.1): a gate on any wall of the house's.
			if (Library::Gamma1::Gate_On_Wall(type, overlay) && wallOwner == house) {
				return true;
			}
		}
		// On the house's own wall of the first or third kind (overlays 0
		// and 2): the building that turns into that very wall where the
		// overlay's frame is above 15, a wall tower, or one of the GDI
		// gates.
		if ((overlay == 2 || overlay == 0) && type != nullptr
			&& ((type->ToOverlay != nullptr && type->ToOverlay->ArrayIndex == overlay && OverlayData > 0xF)
				|| type == rules->WallTower || type == rules->GDIGateOne || type == rules->GDIGateTwo)
			&& wallOwner == house) {
			return true;
		}
		// The same for the wall of overlay 26 and the Nod gates.
		if (overlay == 0x1A && type != nullptr
			&& ((type->ToOverlay != nullptr && type->ToOverlay->ArrayIndex == 0x1A && OverlayData > 0xF)
				|| type == rules->NodGateOne || type == rules->NodGateTwo)
			&& wallOwner == house) {
			return true;
		}
		// A laser fence section goes over overlay 126 and over ore, on
		// flat ground that is no bridge.
		if (type != nullptr && type->LaserFence && (overlay == 0x7E || OverlayClass::GetTiberiumType(overlay) != -1)) {
			return (Flags & bridge) == 0 && SlopeIndex == 0;
		}
		// Any other overlay is in the way, but with the armageddon switch
		// only a wall is.
		if (!Unsorted::ArmageddonMode) {
			return false;
		}
		if (OverlayTypeClass::Array.Items[OverlayTypeIndex]->Wall) {
			return false;
		}
	}

	if (speedType != -1) {
		return GroundType::Array[static_cast<int>(Land)].Cost[speedType] != 0.0f;
	}
	if ((Flags & bridge) != 0 || SlopeIndex != 0) {
		return false;
	}
	// The original reads the type's Naval flag without checking for a null
	// type (a crash); no type counts as not naval here.
	// LIBRARY Delta3 (Phobos 0.3): a naval building without WaterBound= as
	// a land one.
	if (type == nullptr || !type->Naval || (Library::Points && Library::Delta3::Naval_On_Land(type))) {
		return GroundType::Array[static_cast<int>(Land)].Buildable;
	}
	// A naval building: one of the 14 tiles of the water set.
	return IsometricTileTypeClass::WaterSet <= IsoTileTypeIndex && IsoTileTypeIndex < IsometricTileTypeClass::WaterSet + 14;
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
long OPENYR_SYSTEM_CALL CellClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xC1BF99CE, 0x11D21A8C, 0x60007581, 0xB55B0508.
	*id = ClassIds::Cell;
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
	return TiberiumClass::Array.Items[index]->UIName;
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
	return TiberiumClass::Array.Items[index]->Value * (OverlayData + 1);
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

#include "graphics/surface.h"
#include "tactical/tacticalclass.h"

// gamemd 0x4852D0 CellClass::MarkDiamondDirty() const (?)
void CellClass::MarkDiamondDirty() const
{
	// The cell's centre, then rounded down (toward zero) to a multiple of
	// 256: the cell's corner at height 0.
	int const x = MapCoords.X * 256 + 128;
	int const y = MapCoords.Y * 256 + 128;
	CoordStruct corner;
	corner.X = ((x + ((x >> 31) & 0xFF)) >> 8) << 8;
	corner.Y = ((y + ((y >> 31) & 0xFF)) >> 8) << 8;
	corner.Z = 0;
	Point2D point;
	TacticalClass * const tactical = TacticalClass::Instance;
	tactical->CoordsToClient(&corner, &point); // whether it is in view is not asked
	point.X -= 30;
	point.Y += DSurface::ViewBounds.Y - Level * 15 - 15;
	tactical->RegisterDirtyArea(RectangleStruct{point.X, point.Y, 60, 30}, false);
}

// gamemd 0x483C80 CellClass::RecalcPassability() (?)
void CellClass::RecalcPassability()
{
	if (!MapClass::Instance.IsWithinUsableArea(MapCoords, true)) {
		Passability = 7;
		return;
	}
	bool searchOccupants = true;
	if (OverlayTypeIndex != -1) {
		OverlayTypeClass const * const overlay = OverlayTypeClass::ArrayItems[OverlayTypeIndex];
		if (overlay->Crushable) {
			Passability = 1;
			return;
		}
		if (overlay->Wall) {
			Passability = 2;
			return;
		}
		// The third speed type's multiplier on the overlay's ground kind
		// (the entry's float at +8); an unordered compare counts as equal
		// (fcomps, C3 tested).
		float const overlayCost = GroundType::Array[static_cast<int>(overlay->Land)].Cost[2];
		if (overlayCost == 0.0f || overlayCost != overlayCost) {
			Passability = 6;
			return;
		}
		if (overlay->IsARock) {
			Passability = 6;
			return;
		}
		// Rubble: neither the ground nor the occupants are looked at.
		searchOccupants = !overlay->IsRubble;
	}
	if (searchOccupants) {
		if (Land == LandType::Water) {
			Passability = 4;
			return;
		}
		if (Land == LandType::Beach) {
			Passability = 3;
			return;
		}
		// Against the double 0.01 (fcompl, C0 and C3 tested: below, equal
		// or unordered).
		double const cost = GroundType::Array[static_cast<int>(Land)].Cost[2];
		if (!(cost > 0.01)) {
			Passability = 6;
			return;
		}
		for (ObjectClass * object = FirstObject; object != nullptr; object = object->NextObject) {
			AbstractType const kind = object->WhatAmI();
			if (kind == AbstractType::Building) {
				BuildingClass const * const building = static_cast<BuildingClass *>(object);
				if constexpr (Library::Points) {
					// LIBRARY Delta4 IsDestroyableObstacle= (Phobos 0.4): as
					// a wall.
					if (Library::Delta4::Obstacle_Cell(building, this)) {
						Passability = 2;
						return;
					}
				}
				if (building->Type->FirestormWall) {
					if (building->Owner->FirestormActive) {
						Passability = 6;
						return;
					}
				} else if (building->Type->LaserFence && building->LaserFenceFrame != 12
					&& building->LaserFenceFrame != 8) {
					// Written, and the search goes on: the 0 below (or a
					// later occupant) replaces it.
					Passability = 6;
				}
			} else if (kind == AbstractType::Terrain) {
				if constexpr (Library::Points) {
					// LIBRARY Delta3 IsPassable= (Phobos 0.3): no obstacle.
					if (Library::Delta3::Passable_Terrain(object)) {
						continue;
					}
				}
				TerrainTypeClass const * const type = static_cast<TerrainClass *>(object)->Type;
				// The theater is asked twice; the second answer cannot
				// differ.
				int const bits = ScenarioClass::Instance->Theater != 1 ? type->TemperateOccupationBits
					: type->SnowOccupationBits;
				Passability = bits == 7 ? 2 : 5;
				return;
			}
		}
	}
	Passability = 0;
}

// gamemd 0x47FF80 CellClass::GetTileRect(RectangleStruct *) const (?)
RectangleStruct * CellClass::GetTileRect(RectangleStruct * result) const
{
	// From the disassembly. The cell's centre at height 0 through the
	// divide-by-256 idiom and back, which drops the 128: the cell's
	// corner (the centre would put the rectangle 15 pixels low, and the
	// strips a scroll uncovers would miss cells along their edges).
	CoordStruct const corner{(MapCoords.X * 256 + 128) / 256 * 256, (MapCoords.Y * 256 + 128) / 256 * 256, 0};
	Point2D client;
	TacticalClass::Instance->CoordsToClient(&corner, &client);
	int const x = client.X - 30;
	int y = client.Y + DSurface::ViewBounds.Y - static_cast<signed char>(Level) * 15;
	int height = 30;

	if (IsoTileTypeIndex != 0xFFFF) {
		if (IsoTileTypeIndex < 0 || IsoTileTypeIndex >= IsometricTileTypeClass::Array.Count) {
			// "Invalid tile at (%d, %d)" to the compiled-out log
			// (0x4068E0); the plain rectangle is answered.
		} else {
			IsoTileFile const * const file = IsometricTileTypeClass::Array.Items[IsoTileTypeIndex]->GetTileFile();
			if (file == nullptr) {
				// The original answers a rectangle it never filled in:
				// the compiler laid it over the coordinates above, so X
				// and Y are the corner's leptons, the width is 0 (the Z)
				// and the height is whatever the stack held. An empty
				// rectangle at that place here.
				*result = RectangleStruct{corner.X, corner.Y, 0, 0};
				return result;
			}
			// The sub-tile (an unsigned byte) is held to the tile's last
			// cell, not taken modulo the count as 0x547150 does.
			int subTile = static_cast<unsigned char>(SubTileIndex);
			int const last = file->CellsDown * file->CellsAcross - 1;
			if (subTile >= last) {
				subTile = last;
			}
			// A file without cells reads the header's last field as the
			// pointer, and a tile without that cell reads through null;
			// both count as a cell without an extra picture here.
			IsoTileCellImage const * const image = subTile >= 0 ? file->Cell(subTile) : nullptr;
			if (image != nullptr && (image->Flags & 1) != 0) {
				int rise = image->Y - image->ExtraY;
				if (rise < 0) {
					rise = 0;
				}
				y -= rise;
				height = rise + 30;
			}
		}
	}
	*result = RectangleStruct{x, y, 60, height};
	return result;
}

#include "drawing/drawing.h"
#include "graphics/shpstruct.h"
#include "radar/radarclass.h"

// gamemd 0x480110 CellClass::GetOverlayDrawOffset(Point2D *) const (?)
Point2D * CellClass::GetOverlayDrawOffset(Point2D * result) const
{
	// From the disassembly.
	Point2D offset;
	OverlayClass::GetDrawOffset(&offset, OverlayTypeIndex);
	int y = offset.Y;
	if ((Flags & 0x80) != 0) { // BridgeOwner
		y -= 16;
		if (OverlayData >= 9 && OverlayData <= 17) {
			y -= 15;
		}
	} else if (OverlayTypeIndex == 0xEF) {
		y -= 15;
	}
	result->X = offset.X + 30;
	result->Y = y + (DSurface::ViewBounds.Y - static_cast<signed char>(Level) * 15) + 15;
	return result;
}

#include "convert/colorscheme.h"
#include "drawing/shapedraw.h"
#include "file/filesystem.h"

namespace {

// The frame added to an empty (0) or ninth (9) bridge-owner piece by the
// cell's place in a 4 x 4 pattern ((Y & 3) * 4 + (X & 3)): the sixteen
// ints at 0x81CC30, which nothing writes.
int const BridgePieceFrames[16] = {0, 1, 2, 3, 3, 2, 1, 0, 2, 3, 0, 1, 1, 0, 3, 2};

// The byte at 0x880940 a bridge-owner cell's drawing is compared with and
// copies into unknown_118. Only CellClass::DrawOverlay reads or writes it
// (it is in the zeroed data and never written otherwise): always 0.
char const BridgeDrawMark = 0;

// The ramp's depth shape for slope `slope` (1 or more): the executable
// indexes the four pointers at 0xAA1060 by slope - 1 with no limit, so a
// slope above 4 would read the globals after them (a double and tile
// numbers) as a shape. Ore and veins are not placed on those ramps (the
// ore's slope pictures are four sets too); here such a slope gets no
// depth shape.
SHPStruct * SlopeDepthShape(int slope)
{
	if (slope >= 1 && slope <= 4) {
		return IsometricTileTypeClass::SlopeDepthShapes[slope - 1];
	}
	return nullptr;
}

} // namespace

// gamemd 0x47F510 CellClass::DrawOverlayShadow(const Point2D&, const RectangleStruct&)
void CellClass::DrawOverlayShadow(Point2D const & location, RectangleStruct const & bounds)
{
	// From the disassembly.
	int const height = static_cast<signed char>(Level) * 15; // +0x11B
	OverlayTypeClass * const type = OverlayTypeClass::ArrayItems[OverlayTypeIndex]; // 0xA83D84; +0x44
	SHPStruct * image = type->GetImage(); // slot 39
	Point2D offset;
	GetOverlayDrawOffset(&offset);
	Point2D where{location.X + offset.X - bounds.X, offset.Y + location.Y - bounds.Y};
	if ((Flags & static_cast<unsigned>(CellFlag::BridgeOwner)) != 0 && OverlayData >= 9 && OverlayData <= 17) { // +0x140; +0x11E
		where.X -= 15;
		where.Y += 7;
	}
	if (LightConvert == nullptr) { // +0x34
		InitLightConvert(nullptr, 0x10000, 0, 1000, 1000, 1000); // 0x483E30
	}
	int frame;
	if (type->Crate) { // +0x2AA
		// The shadow of the crate's first frame.
		frame = image->Frames / 2; // +0x06, signed halving
	} else if (!type->IsRubble) { // +0x2B4
		frame = image->Frames / 2 + OverlayData;
	} else {
		// Rubble: the damaged look's picture and frame as given (no half
		// added); nothing without a building type or that picture.
		if (Rubble == nullptr) { // +0x40
			return;
		}
		int rubbleFrame = 0;
		if (!Rubble->GetDamagedRubbleImage(&image, &rubbleFrame)) { // 0x45F1D0
			return;
		}
		frame = rubbleFrame;
	}
	CC_Draw_Shape(DSurface::Temp, LightConvert, image, frame, &where, &bounds, 0x4601, nullptr, -2 - height, 0, 1000, 0,
		nullptr, 0, 0, 0); // 0x887314; 0x4AED70
}

// gamemd 0x47F6A0 CellClass::DrawOverlay(const Point2D&, const RectangleStruct&)
void CellClass::DrawOverlay(Point2D const & location, RectangleStruct const & bounds)
{
	// From the disassembly (the pseudocode loses the drawers).
	if (OverlayTypeIndex == 0xA7 || OverlayTypeIndex == 0xB2) { // +0x44
		return;
	}
	OverlayTypeClass * const type = OverlayTypeClass::ArrayItems[OverlayTypeIndex];
	Point2D offset;
	GetOverlayDrawOffset(&offset);
	bool const bridgeOwner = (Flags & static_cast<unsigned>(CellFlag::BridgeOwner)) != 0; // +0x140
	// A bridge owner cell counts four levels higher. LIBRARY Delta4 (Phobos
	// 0.4): the art's ZAdjust= on top (the depth is -2 less this).
	int const height = Library::Points
		? (static_cast<signed char>(Level) + (bridgeOwner ? 4 : 0)) * 15 - Library::Delta4::Overlay_ZAdjust(type)
		: (static_cast<signed char>(Level) + (bridgeOwner ? 4 : 0)) * 15; // +0x11B
	Point2D where{location.X + offset.X - bounds.X, offset.Y + location.Y - bounds.Y};
	if (LightConvert == nullptr) { // +0x34
		InitLightConvert(nullptr, 0x10000, 0, 1000, 1000, 1000); // 0x483E30
	}
	SHPStruct * image = type->GetImage(); // slot 39
	int const frameHere = OverlayData; // +0x11E

	if (bridgeOwner) {
		// Drawn once a frame for the same bounds; the rectangle kept is the
		// view's (DSurface::ViewBounds), not `bounds`, as in the original.
		if (RedrawFrame == Unsorted::CurrentFrame && unknown_118 == BridgeDrawMark // +0x64; 0xA8ED84; +0x118
			&& InViewportRect.X == bounds.X && InViewportRect.Y == bounds.Y // +0x68
			&& InViewportRect.Width == bounds.Width && InViewportRect.Height == bounds.Height) {
			return;
		}
		int frame = frameHere;
		if (frame == 0 || frame == 9) {
			frame += BridgePieceFrames[((MapCoords.Y & 3) << 2) | (MapCoords.X & 3)]; // +0x26, +0x24 (low bytes)
		}
		CC_Draw_Shape(DSurface::Temp, LightConvert, image, frame, &where, &bounds, 0x4E00, nullptr, -2 - height, 0,
			static_cast<short>(Color1_Blue), 0, nullptr, 0, 0, 0); // +0x10E, signed
		RedrawFrame = Unsorted::CurrentFrame;
		InViewportRect = DSurface::ViewBounds; // 0x886FA0
		unknown_118 = BridgeDrawMark;
		return;
	}

	if (type->Tiberium) { // +0x2A9
		int const ore = OverlayClass::GetTiberiumType(OverlayTypeIndex); // 0x5FDD20
		if (ore == -1) {
			return;
		}
		TiberiumClass const * const tiberium = TiberiumClass::Array.Items[ore]; // 0xB0F4EC
		// The ore's picture for the cell: by X * Y among its plain ones, or
		// on a ramp among the quarter of its slope ones for that slope.
		int const spread = MapCoords.Y * MapCoords.X; // +0x26, +0x24 as shorts
		int index;
		if (SlopeIndex != 0) { // +0x11C
			int const perSlope = tiberium->NumSlopes / 4; // +0xEC, toward zero
			index = spread % perSlope + (SlopeIndex - 1) * perSlope + tiberium->Image->ArrayIndex + tiberium->NumImages; // +0xE0, +0x294, +0xE8
		} else {
			index = spread % tiberium->NumImages + tiberium->Image->ArrayIndex;
		}
		image = OverlayTypeClass::ArrayItems[index]->GetImage();
		SHPStruct * const depth = SlopeIndex != 0 ? SlopeDepthShape(SlopeIndex) : nullptr; // 0xAA105C[slope]
		CC_Draw_Shape(DSurface::Temp, FileSystem::x_PAL, image, frameHere, &where, &bounds, 0x4E00, nullptr, -2 - height, 0,
			1000, 0, depth, 0, 0, 0); // 0x87F6B8
		return;
	}
	if (type->Wall) { // +0x2A8
		int scheme = HouseClass::CurrentPlayer->ColorSchemeIndex; // 0xA83D4C; +0x16054
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 (Ares 0.2): the wall's owner's colours.
			scheme = Library::Gamma2::Wall_Scheme(WallOwnerIndex, scheme); // +0x50
		}
		// LIBRARY Delta4 (Phobos 0.4): the art's Palette= in that colour.
		ConvertClass * const colours = Library::Points
			? Library::Delta4::Wall_Palette(type, scheme, ColorScheme::Array.Items[scheme]->LightConvert)
			: ColorScheme::Array.Items[scheme]->LightConvert; // 0xB054D4; +0x30C
		CC_Draw_Shape(DSurface::Temp, colours, image, frameHere, &where, &bounds, 0x4E00, nullptr, -2 - height, 2,
			static_cast<short>(Intensity_Normal), 0, nullptr, 0, 0, 0); // +0x10A, signed
		return;
	}
	if (type->ArrayIndex == 0x7E) { // +0x294: the veins
		if (SlopeIndex != 0) {
			// On a ramp: its depth shape, 30 right and 2 up.
			CC_Draw_Shape(DSurface::Temp, FileSystem::x_PAL, image, frameHere, &where, &bounds, 0x4E00, nullptr,
				-2 - height, 0, static_cast<short>(Intensity_Terrain), 0, SlopeDepthShape(SlopeIndex), 0, 0x1E, -2); // +0x10C
		} else {
			CC_Draw_Shape(DSurface::Temp, FileSystem::x_PAL, image, frameHere, &where, &bounds, 0x4E00, nullptr,
				-2 - height, 0, static_cast<short>(Intensity_Terrain), 0, nullptr, 0, 0, 0);
		}
		return;
	}
	// Anything else through the cell's light: unless flat (DrawFlat) or a
	// rock (IsARock), 15 off the depth adjustment; unless flat, a depth
	// gradient of 2.
	int const raise = type->IsARock ? 0 : (type->DrawFlat ? 0 : -15); // +0x2B5, +0x2B3
	int const zGradient = type->DrawFlat ? 0 : 2;
	int const zAdjust = raise - height - 2;
	if (type->Crate) { // +0x2AA
		CC_Draw_Shape(DSurface::Temp, LightConvert, image, 0, &where, &bounds, 0x4E00, nullptr, zAdjust, zGradient,
			static_cast<short>(Intensity_Terrain), 0, nullptr, 0, 0, 0);
		return;
	}
	if (type->IsRubble) { // +0x2B4
		if (Rubble == nullptr) { // +0x40
			return;
		}
		SHPStruct * rubbleImage = nullptr;
		int rubbleFrame = 0;
		if (!Rubble->GetRubbleImage(&rubbleImage, &rubbleFrame)) { // 0x45F160
			return;
		}
		CC_Draw_Shape(DSurface::Temp, LightConvert, rubbleImage, rubbleFrame, &where, &bounds, 0x4E00, nullptr, zAdjust,
			zGradient, static_cast<short>(Intensity_Terrain), 0, nullptr, 0, 0, 0);
		return;
	}
	CC_Draw_Shape(DSurface::Temp, LightConvert, image, frameHere, &where, &bounds, 0x4E00, nullptr, zAdjust, zGradient,
		static_cast<short>(Intensity_Terrain), 0, nullptr, 0, 0, 0);
}

// gamemd 0x47FB90 CellClass::GetContainingRect(RectangleStruct*)
RectangleStruct * CellClass::GetContainingRect(RectangleStruct * result)
{
	// From the pseudocode and the disassembly.
	if (OverlayTypeIndex != -1) {
		OverlayTypeClass * const type = OverlayTypeClass::ArrayItems[OverlayTypeIndex];
		int frame = OverlayData;
		SHPStruct * image = nullptr;
		if (type->Tiberium) {
			int const kind = OverlayClass::GetTiberiumType(OverlayTypeIndex);
			if (kind != -1) {
				// The picture of one of the ore's overlay types, chosen by
				// the cell's position: among the flat ones, or among the
				// quarter of the slope ones that belongs to the ramp. An
				// ore without such types divides by zero, as the original
				// does.
				TiberiumClass const * const tiberium = TiberiumClass::Array.Items[kind];
				int const spot = static_cast<int>(MapCoords.Y) * static_cast<int>(MapCoords.X);
				int index;
				if (SlopeIndex == 0) {
					index = spot % tiberium->NumImages + tiberium->Image->ArrayIndex;
				} else {
					int const perRamp = tiberium->NumSlopes / 4;
					index = spot % perRamp + (SlopeIndex - 1) * perRamp + tiberium->Image->ArrayIndex
						+ tiberium->NumImages;
				}
				image = OverlayTypeClass::ArrayItems[index]->GetImage();
			}
		} else if (type->IsRubble) {
			if (Rubble != nullptr) {
				Rubble->GetRubbleImage(&image, &frame);
			}
		} else {
			image = type->GetImage();
		}

		// The centre through the divide-by-256 idiom and back: the corner.
		CoordStruct const corner{(MapCoords.X * 256 + 128) / 256 * 256, (MapCoords.Y * 256 + 128) / 256 * 256, 0};
		Point2D client;
		TacticalClass::Instance->CoordsToClient(&corner, &client);
		Point2D offset;
		GetOverlayDrawOffset(&offset);
		client.X += offset.X - 30;
		client.Y += offset.Y;
		if (image != nullptr) {
			image->Load();
			if (type->Crate) {
				frame = 0;
			}
			int const x = client.X - image->Width / 2;
			int const y = client.Y - image->Height / 2;
			RectangleStruct bounds;
			image->GetFrameBounds(&bounds, frame);
			*result = RectangleStruct{bounds.X + x, bounds.Y + y, bounds.Width, bounds.Height};
			return result;
		}
	}
	*result = RectangleStruct{0, 0, 0, 0};
	return result;
}

// gamemd 0x47FDE0 CellClass::ShapeRect(RectangleStruct*)
RectangleStruct * CellClass::ShapeRect(RectangleStruct * result)
{
	if (OverlayTypeIndex != -1) {
		OverlayTypeClass * const type = OverlayTypeClass::ArrayItems[OverlayTypeIndex];
		SHPStruct * const image = type->GetImage();
		if (image != nullptr) {
			int const frame = type->Crate ? 0 : OverlayData;
			// The picture is not loaded here as GetContainingRect does.
			int const frames = image->Frames;
			// The centre through the divide-by-256 idiom and back: the corner.
			CoordStruct const corner{(MapCoords.X * 256 + 128) / 256 * 256, (MapCoords.Y * 256 + 128) / 256 * 256, 0};
			Point2D client;
			TacticalClass::Instance->CoordsToClient(&corner, &client);
			Point2D offset;
			GetOverlayDrawOffset(&offset);
			int x = client.X + offset.X - 30;
			int y = client.Y + offset.Y;
			if ((Flags & 0x80) != 0 && OverlayData > 8 && OverlayData < 18) { // BridgeOwner
				x -= 15;
				y += 7;
			}
			x -= image->Width / 2;
			y -= image->Height / 2;
			// The shadow's frame: half the frame count further on.
			RectangleStruct bounds;
			image->GetFrameBounds(&bounds, frames / 2 + frame);
			*result = RectangleStruct{bounds.X + x, bounds.Y + y, bounds.Width, bounds.Height};
			return result;
		}
	}
	*result = RectangleStruct{0, 0, 0, 0};
	return result;
}

// gamemd 0x486E70 CellClass::MarkForRedraw()
void CellClass::MarkForRedraw()
{
	RectangleStruct tile;
	GetTileRect(&tile);
	RectangleStruct overlay;
	GetContainingRect(&overlay);
	// Two rectangle unions (0x487F40) inlined, with that function's
	// one-pixel overshoot to the right and down.
	RectangleStruct both;
	Drawing::Union(&both, tile, overlay);
	RectangleStruct shadow;
	ShapeRect(&shadow);
	RectangleStruct all;
	Drawing::Union(&all, both, shadow);
	TacticalClass::Instance->RegisterDirtyArea(
		RectangleStruct{all.X - DSurface::ViewBounds.X, all.Y - DSurface::ViewBounds.Y, all.Width, all.Height}, false);
	RadarClass::Instance.QueueCell(&MapCoords);
}

// gamemd 0x486C50 CellClass::ClearFoggedObjects()
void CellClass::ClearFoggedObjects()
{
	if (FoggedObjects == nullptr) {
		return;
	}
	for (int i = FoggedObjects->Count - 1; i >= 0; --i) {
		FoggedObjectClass * const fogged = FoggedObjects->Items[i];
		// A fogged building is listed on every cell of its foundation: the
		// other cells forget it before it goes. (The foundation is asked
		// for twice, as in the original.)
		if (fogged->GetFoundationData() != nullptr) {
			for (CellStruct const * offset = fogged->GetFoundationData(); offset->X != 0x7FFF || offset->Y != 0x7FFF; ++offset) {
				// (Signed division by 256, toward zero.)
				CellStruct const base{static_cast<short>(fogged->Location.X / 256), static_cast<short>(fogged->Location.Y / 256)};
				CellStruct const where{static_cast<short>(offset->X + base.X), static_cast<short>(offset->Y + base.Y)};
				CellClass * const other = MapClass::Instance.GetCellAt(where);
				if (other == this) {
					continue;
				}
				DynamicVectorClass<FoggedObjectClass *> * const list = other->FoggedObjects;
				if (list == nullptr) {
					continue;
				}
				int const index = list->FindItemIndex(fogged);
				if (index != -1 && index < list->Count) {
					list->RemoveItem(index);
				}
			}
		}
		// The original tests the pointer only here, after using it.
		if (fogged != nullptr) {
			delete fogged;
		}
	}
	FoggedObjects->Clear();
	delete FoggedObjects;
	FoggedObjects = nullptr;
}

// gamemd 0x486BF0 CellClass::CleanFog()
void CellClass::CleanFog()
{
	CellStruct cell = MapCoords;
	// Seven cells, one step south-east each: the cell `n` steps down the
	// screen is drawn over this one when it stands 2n levels higher, so
	// each is cleared only when its level is 2n-1 or 2n ... the test is
	// level - 2 <= Level <= level with level = 1, 3, ... 13, which for the
	// first cell (this one) means a level of -1, 0 or 1.
	for (int level = 1; level < 15; level += 2) {
		CellClass * const other = MapClass::Instance.GetCellAt(cell);
		if (level - 2 <= other->Level && other->Level <= level) {
			other->Flags &= ~static_cast<unsigned>(CellFlag::Fogged);
			other->ClearFoggedObjects();
		}
		++cell.X;
		++cell.Y;
	}
}

// gamemd 0x486A70 CellClass::FogCell()
void CellClass::FogCell()
{
	if ((ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::FogOfWar)) == 0) { // 0xA8B230; +0x00
		return;
	}
	CellStruct cell = MapCoords; // +0x24
	// Eight cells, one step south-east each, the n-th (from 0) taken when
	// its level is 2n-1, 2n or 2n+1 (level = 1, 3, ... 15 below).
	for (int level = 1; level <= 15; level += 2) {
		CellClass * const other = MapClass::Instance.GetCellAt(cell); // 0x5657A0
		if (level - 2 <= other->Level && other->Level <= level // +0x11B, signed
			&& (other->Flags & static_cast<unsigned>(CellFlag::Fogged)) == 0) { // +0x140
			// operator new(0x18): an empty list growing by 10, given room for
			// one (slot 2), then growing by one.
			auto * const list = new DynamicVectorClass<FoggedObjectClass *>();
			list->SetCapacity(1, nullptr);
			list->CapacityIncrement = 1; // +0x14
			other->Flags |= static_cast<unsigned>(CellFlag::Fogged);
			for (ObjectClass * object = other->FirstObject; object != nullptr; object = object->NextObject) { // +0xE4, +0x30
				// WhatAmI through the interface at +4 (its slot 3).
				AbstractType const kind = object->WhatAmI();
				if (kind == AbstractType::Building) {
					BuildingClass * const building = static_cast<BuildingClass *>(object);
					// Slot 110; its answer is not used.
					CellStruct unused;
					building->GetMapCoords(&unused);
					if (building->IsAllFogged()) { // 0x457A10
						// The flag: not a strange building (slot 32) and a
						// translucency other than 15.
						bool const flag = !building->IsStrange() && building->Translucency != 0xF; // +0x6ED
						building->FreezeInFog(list, other, flag); // 0x457AA0
					}
				} else if (kind == AbstractType::Unit || kind == AbstractType::Aircraft || kind == AbstractType::Infantry) {
					object->Deselect(); // slot 84
				}
			}
			if (list->Count > 0) { // +0x10
				// Quirk kept: a list the cell already had is not freed, only
				// replaced (it cannot have one here: CleanFog, which clears
				// the flag, also deletes the list).
				other->FoggedObjects = list; // +0x28
			} else {
				delete list; // slot 0, flag 1
			}
		}
		++cell.X;
		++cell.Y;
	}
}

// gamemd 0x486FF0 CellClass::CanBurrowHere() const (?)
bool CellClass::CanBurrowHere() const
{
	if (!MapClass::Instance.IsWithinUsableArea(this, true)) {
		return true;
	}
	int const tile = IsoTileTypeIndex; // +0x38
	if (tile >= 0 && tile < IsometricTileTypeClass::Array.Count
		&& !IsometricTileTypeClass::Array.Items[tile]->AllowBurrowing) { // +0x305
		return false;
	}
	if (SlopeIndex != 0) { // +0x11C
		return false;
	}
	if ((static_cast<unsigned>(Flags) & 0x500u) != 0) { // bridge head or body
		return false;
	}
	if (Game::IsActive) {
		for (ObjectClass const * object = FirstObject; object != nullptr; object = object->NextObject) {
			if (object->WhatAmI() == AbstractType::Building) {
				return false;
			}
		}
		// IsActive is read a second time before the second walk.
		if (Game::IsActive) {
			for (ObjectClass const * object = FirstObject; object != nullptr; object = object->NextObject) {
				if (object->WhatAmI() == AbstractType::Terrain) {
					return false;
				}
			}
		}
	}
	return true;
}

#include "overlay/overlayclass.h"
#include "runtime/randomizer.h"

namespace {

// What SetupLAT asks of each of the four neighbours.
template<class Differs>
unsigned LatNeighbours(CellClass const * cell, Differs differs)
{
	unsigned bits = 0;
	for (int i = 0; i < 4; ++i) {
		// North, east, south, west: every other entry of AdjacentCell.
		CellStruct const where = cell->MapCoords + Unsorted::AdjacentCell[i * 2];
		if (differs(MapClass::Instance.GetCellAt(where)->IsoTileTypeIndex)) {
			bits |= 1u << i;
		}
	}
	return bits;
}

bool FlatNeighbour(CellClass const * cell, int direction)
{
	CellStruct const where = cell->MapCoords + Unsorted::AdjacentCell[direction];
	return MapClass::Instance.GetCellAt(where)->SlopeIndex == 0;
}

// The last tile of a set of `span` + 1, or -1 for a set the theater lacks.
int LastOf(int first, int span)
{
	return first == -1 ? -1 : first + span;
}

} // namespace

// gamemd 0x47CA80 CellClass::SetupLAT()
bool CellClass::SetupLAT()
{
	int const rampBase = IsometricTileTypeClass::RampBase;             // 0xABC1D8
	int const roughLat = IsometricTileTypeClass::ClearToRoughLat;      // 0xAA1134
	int const paveLat = IsometricTileTypeClass::ClearToPaveLat;        // 0xAA10A8
	int const rampSmooth = IsometricTileTypeClass::RampSmooth;         // 0xAA1058
	int const sandLat = IsometricTileTypeClass::ClearToSandLat;        // 0xAA0E24
	int const greenLat = IsometricTileTypeClass::ClearToGreenLat;      // 0xAA0748
	int const waterBridge = IsometricTileTypeClass::WaterBridge;       // 0xAA1090
	int const waterBridgeLast = LastOf(waterBridge, 1);
	int const shore = IsometricTileTypeClass::ShorePieces;             // 0xABAD28
	int const shoreLast = LastOf(shore, 0x29);
	int const roughLatLast = LastOf(roughLat, 0xF);
	int const sandLatLast = LastOf(sandLat, 0xF);
	int const greenLatLast = LastOf(greenLat, 0xF);
	int const paveLatLast = LastOf(paveLat, 0xF);
	int const miscPave = IsometricTileTypeClass::MiscPaveTile;         // 0xAA10A4
	int const miscPaveLast = LastOf(miscPave, 0xD);
	int const pavedRoads = IsometricTileTypeClass::PavedRoads;         // 0xABBEC8
	int const pavedRoadsLast = LastOf(pavedRoads, 0x14);
	int const medians = IsometricTileTypeClass::Medians;               // 0xAA0E20
	int const mediansLast = LastOf(medians, 0xD);
	int const rampSmoothLast = LastOf(rampSmooth, 0xB);
	int const rampBaseLast = LastOf(rampBase, 0x13);
	int const before = IsoTileTypeIndex; // +0x38

	// Rough ground. No test for a theater without the transition set.
	if (before == IsometricTileTypeClass::RoughTile || (roughLat <= before && before <= roughLatLast)) {
		int const plain = IsometricTileTypeClass::RoughTile; // 0xABC2B8
		unsigned const bits = LatNeighbours(this, [&](int tile) {
			return tile != plain && (tile < roughLat || roughLatLast < tile);
		});
		IsoTileTypeIndex = bits == 0 ? plain : static_cast<int>(bits) + roughLat;
	}
	// Sand.
	if (sandLat != -1) {
		int const tile = IsoTileTypeIndex;
		if (tile == IsometricTileTypeClass::SandTile || (sandLat <= tile && tile <= sandLatLast)) {
			int const plain = IsometricTileTypeClass::SandTile; // 0xABB104
			unsigned const bits = LatNeighbours(this, [&](int other) {
				return other != plain && (other < sandLat || sandLatLast < other);
			});
			IsoTileTypeIndex = bits == 0 ? plain : static_cast<int>(bits) + sandLat;
		}
	}
	// Green: shore pieces and the water bridge count as green.
	if (greenLat != -1) {
		int const tile = IsoTileTypeIndex;
		if (tile == IsometricTileTypeClass::GreenTile || (greenLat <= tile && tile <= greenLatLast)) {
			int const plain = IsometricTileTypeClass::GreenTile; // 0xAA0E18
			unsigned const bits = LatNeighbours(this, [&](int other) {
				return other != plain && (other < greenLat || greenLatLast < other)
					&& (other < shore || shoreLast < other) && (other < waterBridge || waterBridgeLast < other);
			});
			IsoTileTypeIndex = bits == 0 ? plain : static_cast<int>(bits) + greenLat;
		}
	}
	// Pavement: the other paved sets count as paved.
	if (paveLat != -1) {
		int const tile = IsoTileTypeIndex;
		if (tile == IsometricTileTypeClass::PaveTile || (paveLat <= tile && tile <= paveLatLast)) {
			int const plain = IsometricTileTypeClass::PaveTile; // 0xABC2B0
			unsigned const bits = LatNeighbours(this, [&](int other) {
				return other != plain && (other < paveLat || paveLatLast < other)
					&& (other < miscPave || miscPaveLast < other) && (other < medians || mediansLast < other)
					&& (other < pavedRoads || pavedRoadsLast < other);
			});
			IsoTileTypeIndex = bits == 0 ? plain : static_cast<int>(bits) + paveLat;
		}
	}

	// Ramps.
	int const tile = IsoTileTypeIndex;
	if ((rampBase <= tile && tile <= rampBaseLast) || (rampSmooth <= tile && tile <= rampSmoothLast)) {
		unsigned bits = 0;
		// AdjacentCell: 0 north, 2 east, 4 south, 6 west.
		if (SlopeIndex == 1) { // +0x11C
			bits = FlatNeighbour(this, 6) ? 1 : 0;
			if (FlatNeighbour(this, 2)) {
				bits |= 2;
			}
			if (bits != 0) {
				IsoTileTypeIndex = static_cast<int>(bits) - 1 + rampSmooth;
			}
		}
		if (SlopeIndex == 2) {
			if (FlatNeighbour(this, 0)) {
				bits |= 1;
			}
			if (FlatNeighbour(this, 4)) {
				bits |= 2;
			}
			if (bits != 0) {
				IsoTileTypeIndex = static_cast<int>(bits) + 2 + rampSmooth;
			}
		}
		if (SlopeIndex == 3) {
			if (FlatNeighbour(this, 2)) {
				bits |= 1;
			}
			if (FlatNeighbour(this, 6)) {
				bits |= 2;
			}
			if (bits != 0) {
				IsoTileTypeIndex = static_cast<int>(bits) + 5 + rampSmooth;
			}
		}
		if (SlopeIndex == 4) {
			if (FlatNeighbour(this, 4)) {
				bits |= 1;
			}
			if (FlatNeighbour(this, 0)) {
				bits |= 2;
			}
			if (bits != 0) {
				IsoTileTypeIndex = static_cast<int>(bits) + 8 + rampSmooth;
			}
		}
		if (bits == 0) {
			// Quirk: for a flat cell (slope 0) this is the tile before
			// RampBase.
			IsoTileTypeIndex = static_cast<int>(SlopeIndex) - 1 + rampBase;
		}
	}

	if (before != IsoTileTypeIndex) {
		// The new tile's file is read when it is not loaded. (The index is
		// not checked in the executable; outside the array there is no
		// type to ask here.)
		int const now = IsoTileTypeIndex;
		if (now >= 0 && now < IsometricTileTypeClass::Array.Count) {
			IsometricTileTypeClass * const type = IsometricTileTypeClass::Array.Items[now];
			if (type->GetImage() == nullptr) { // slot 39
				type->HasTileFile();
			}
		}
	}
	return before != IsoTileTypeIndex;
}

// gamemd 0x4818E0 CellClass::AdjustTiberium(bool) (?)
int CellClass::AdjustTiberium(bool randomize)
{
	if (OverlayTypeIndex == -1) { // +0x44
		return 0;
	}
	int const ore = OverlayClass::GetTiberiumType(OverlayTypeIndex);
	if (ore == -1) {
		return 0;
	}
	TiberiumClass const * const type = TiberiumClass::Array.Items[ore]; // 0xB0F4EC
	int const value = type->Value; // +0xB8
	if (randomize) {
		// See the header: the two bounds are addresses in the executable.
		int const first = static_cast<int>(reinterpret_cast<std::uintptr_t>(type->Image)); // +0xE0
		int const last = static_cast<int>(static_cast<unsigned>(first) + static_cast<unsigned>(type->NumImages) * 700u - 700u); // +0xE8
		OverlayTypeIndex = ScenarioClass::Instance->Random.RandomRanged(first, last);
	}
	int same = 0;
	for (int i = 0; i < 8; ++i) {
		CellStruct const where = MapCoords + Unsorted::AdjacentCell[i];
		if (OverlayClass::GetTiberiumType(MapClass::Instance.GetCellAt(where)->OverlayTypeIndex) == ore) {
			++same;
		}
	}
	// 0x81CD28: the frame for each count of like neighbours.
	static int const Frames[9] = {0, 1, 3, 4, 6, 7, 8, 10, 11};
	// A signed remainder by the ore's NumFrames (+0xE4), which divides by
	// zero for an ore without frames as the original does; the table is
	// read at that index (0 to 8 for any NumFrames of 1 or more).
	unsigned char const frame = static_cast<unsigned char>(Frames[same % TiberiumClass::Array.Items[ore]->NumFrames]);
	OverlayData = frame; // +0x11E
	return (frame + 1) * value;
}

int CellClass::VariantTable[64];          // 0x89E620
bool CellClass::VariantTableBuilt = false; // 0x89E7C7

// gamemd 0x4814F0 CellClass::GetTileVariant(int, int) const (?)
int CellClass::GetTileVariant(int tileIndex, int variants) const
{
	if (!VariantTableBuilt) {
		VariantTableBuilt = true;
		for (int & entry : VariantTable) {
			entry = -1;
		}
		// 0x81CCE8: the eight neighbours as (x, y) steps.
		static int const Around[8][2] = {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}};
		for (int i = 0; i < 64; ++i) {
			int value = 0;
			for (int tries = 0; tries < 64; ++tries) {
				value = Randomizer::Global.Random() & 7; // 0x886B88
				bool taken = false;
				for (int const * step : Around) {
					int at = i + step[1] * 8 + step[0];
					if (at < 0) {
						at += 64;
					}
					if (at >= 64) {
						at -= 64;
					}
					if (VariantTable[at] == value) {
						taken = true;
						break;
					}
				}
				if (!taken) {
					break;
				}
			}
			VariantTable[i] = value;
		}
	}

	short x = MapCoords.X; // +0x24
	short y = MapCoords.Y;
	unsigned char const within = static_cast<unsigned char>(SubTileIndex); // +0x11A: the cell's index within its tile
	if (within != 0) {
		IsometricTileTypeClass * const tile = IsometricTileTypeClass::Array.Items[tileIndex]; // not checked
		if (tile->GetImage() == nullptr) { // slot 39, asked three times
			return 0;
		}
		IsoTileFile const * const file = tile->GetTileFile();
		int const across = file->CellsAcross; // +0x00
		int const down = file->CellsDown;     // +0x04
		// The tile's first cell (word arithmetic), then that position in
		// whole tiles; a tile of no size divides by zero as the original
		// does.
		short const firstX = static_cast<short>(x - static_cast<short>(within % across));
		short const firstY = static_cast<short>(y - static_cast<short>(within / across));
		x = static_cast<short>(firstX / across);
		y = static_cast<short>(firstY / down);
	}
	if (variants > 4) {
		return VariantTable[(x & 7) + (y & 7) * 8];
	}
	// 0x81CCA8.
	static int const Small[16] = {0, 1, 2, 3, 3, 2, 1, 0, 2, 3, 0, 1, 1, 0, 3, 2};
	return Small[((y & 3) << 2) | (x & 3)];
}

// gamemd 0x487110 CellClass::CloakGen_AddHouse(unsigned)
void CellClass::CloakGen_AddHouse(unsigned index)
{
	CloakedByHouses |= 1u << (index & 31); // +0x78
}

// gamemd 0x487130 CellClass::CloakGen_RemHouse(unsigned)
void CellClass::CloakGen_RemHouse(unsigned index)
{
	CloakedByHouses &= ~(1u << (index & 31));
}

// gamemd 0x487150 CellClass::Sensors_AddOfHouse(unsigned)
void CellClass::Sensors_AddOfHouse(unsigned index)
{
	if constexpr (Fixes::Enabled) {
		// FIX CellSensorsAddBound: the executable counts up the word at
		// the index unchecked (an index of 24 or more counts in whatever
		// follows the 24 counters, a negative one before them); this does
		// nothing for an index past them.
		if (index >= 0x18) {
			return;
		}
	}
	++SensorsOfHouses[static_cast<int>(index)]; // +0x7C, unchecked
}

// gamemd 0x487160 CellClass::Sensors_RemOfHouse(unsigned)
void CellClass::Sensors_RemOfHouse(unsigned index)
{
	if constexpr (Fixes::Enabled) {
		// FIX CellSensorsRemBound: the executable counts down the word at
		// the index unchecked (an index of 24 or more counts in whatever
		// follows the 24 counters, a negative one before them); this does
		// nothing for an index past them.
		if (index >= 0x18) {
			return;
		}
	}
	--SensorsOfHouses[static_cast<int>(index)]; // +0x7C, unchecked
}

// gamemd 0x487170 CellClass::DisguiseSensors_AddOfHouse(unsigned)
void CellClass::DisguiseSensors_AddOfHouse(unsigned index)
{
	if constexpr (Fixes::Enabled) {
		// FIX CellDisguiseAddBound: the executable counts up the word at
		// the index unchecked (an index of 24 or more counts in whatever
		// follows the 24 counters, a negative one before them); this does
		// nothing for an index past them.
		if (index >= 0x18) {
			return;
		}
	}
	++DisguiseSensorsOfHouses[static_cast<int>(index)]; // +0xAC, unchecked
}

// gamemd 0x487180 CellClass::DisguiseSensors_RemOfHouse(unsigned)
void CellClass::DisguiseSensors_RemOfHouse(unsigned index)
{
	if constexpr (Fixes::Enabled) {
		// FIX CellDisguiseRemBound: the executable counts down the word at
		// the index unchecked (an index of 24 or more counts in whatever
		// follows the 24 counters, a negative one before them); this does
		// nothing for an index past them.
		if (index >= 0x18) {
			return;
		}
	}
	--DisguiseSensorsOfHouses[static_cast<int>(index)]; // +0xAC, unchecked
}

// gamemd 0x4870B0 CellClass::CloakGen_InclHouse(unsigned) const
bool CellClass::CloakGen_InclHouse(unsigned index) const
{
	return (CloakedByHouses & (1u << (index & 31))) != 0; // +0x78
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for CellClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x589060 VectorClass<CellClass *>::~VectorClass() (deleting)
// gamemd 0x5AD570 DynamicVectorClass<CellClass *>::~DynamicVectorClass() (deleting)
template VectorClass<CellClass *>::~VectorClass();
// gamemd 0x589CA0 VectorClass<CellClass *>::operator==(VectorClass<CellClass *> const &) const
template bool VectorClass<CellClass *>::operator==(VectorClass<CellClass *> const &) const;
// gamemd 0x589DC0 VectorClass<CellClass *>::FindItemIndex(CellClass * const &) const
template int VectorClass<CellClass *>::FindItemIndex(CellClass * const &) const;
// gamemd 0x589E00 VectorClass<CellClass *>::GetItemIndex(CellClass * const *) const
// gamemd 0x5AC5D0 VectorClass<CellClass *>::GetItemIndex(CellClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<CellClass *>::GetItemIndex(CellClass * const *) const;
// gamemd 0x588EF0 VectorClass<CellClass *>::GetItem(int) const
template CellClass * VectorClass<CellClass *>::GetItem(int) const;

#include "locomotion/locomotionclass.h"

// gamemd 0x483690 CellClass::CanTiberiumSpread() const (?)
bool CellClass::CanTiberiumSpread() const
{
	if ((ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::TiberiumSpreads)) == 0) {
		return false;
	}
	int const tiberium = OverlayClass::GetTiberiumType(OverlayTypeIndex);
	if (tiberium == -1) {
		return false;
	}
	// Quirk kept: the amount of ore is compared with half the ore's index
	// in TiberiumClass::Array (signed division).
	if (static_cast<int>(OverlayData) <= tiberium / 2) {
		return false;
	}
	if (SlopeIndex != 0) {
		return false;
	}
	// fcomp against the double 0.00001 at 0x7E3810 with C0 tested: below
	// the constant, or not a number, refuses.
	double const spread = TiberiumClass::Array.Items[tiberium]->SpreadPercentage; // +0xA0
	if (!(spread >= 0.00001)) {
		return false;
	}
	return FirstObject == nullptr;
}

// gamemd 0x487720 CellClass::KillFeetMovingHere() (?)
void CellClass::KillFeetMovingHere()
{
	if (static_cast<unsigned char>(AltOccupationFlags) == 0) {
		return;
	}
	CoordStruct centre{MapCoords.X * 256 + 128, MapCoords.Y * 256 + 128, 0};
	centre.Z = MapClass::Instance.GetZPos(centre) + Unsorted::BridgeHeight; // 0x89E7B4

	auto const sweep = [&centre](ObjectClass * first) {
		ObjectClass * next = first;
		while (ObjectClass * const object = next) {
			// The next link is read before the object is hurt.
			next = object->NextObject;
			if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
				continue;
			}
			FootClass * const foot = static_cast<FootClass *>(object);
			// A foot without a locomotor raises E_POINTER in the
			// executable; here it is passed over.
			if (foot->Locomotor == nullptr) {
				continue;
			}
			if (foot->Locomotor->Is_Moving_Here(centre)) {
				int damage = foot->Health;
				foot->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, true, true, nullptr);
			}
		}
	};

	for (int dx = -2; dx < 3; ++dx) {
		for (int dy = -2; dy < 3; ++dy) {
			CellStruct const where{static_cast<short>(MapCoords.X + dx), static_cast<short>(MapCoords.Y + dy)};
			CellClass * const cell = MapClass::Instance.GetCellAt(where);
			if (cell == this) {
				continue;
			}
			sweep(cell->AltObject);
			sweep(cell->FirstObject);
		}
	}
}

// gamemd 0x487C70 CellClass::SetRadSite(RadSiteClass *)
void CellClass::SetRadSite(RadSiteClass * site)
{
	RadSite = site;
}

// gamemd 0x487C80 CellClass::GetRadSite() const
RadSiteClass * CellClass::GetRadSite() const
{
	return RadSite;
}

// gamemd 0x4870F0 CellClass::DisguiseSensors_InclHouse(unsigned) const
bool CellClass::DisguiseSensors_InclHouse(unsigned index) const
{
	if constexpr (Fixes::Enabled) {
		// FIX CellDisguiseInclBound: the executable reads the word at the
		// index unchecked (past the 24 counters for an index of 24 or more,
		// the fields that follow); this answers false past them.
		if (index >= 0x18) {
			return false;
		}
	}
	return static_cast<short>(DisguiseSensorsOfHouses[static_cast<int>(index)]) > 0; // +0xAC, unchecked
}

// gamemd 0x487DF0 CellClass::IsTiberiumLand() const (?)
bool CellClass::IsTiberiumLand() const
{
	return Land == LandType::Tiberium;
}

// gamemd 0x483460 CellClass::RemoveFlag() (?)
bool CellClass::RemoveFlag()
{
	if ((Flags & static_cast<unsigned>(CellFlag::FlagPresent)) == 0) {
		return false;
	}
	WallOwnerIndex = -1;
	Flags &= ~static_cast<unsigned>(CellFlag::FlagPresent);
	return true;
}

// gamemd 0x483410 CellClass::PlaceFlag(int) (?)
bool CellClass::PlaceFlag(int houseIndex)
{
	if ((Flags & static_cast<unsigned>(CellFlag::FlagPresent)) != 0) { // +0x140
		return false;
	}
	// The pushes: speed 1 (Track), infantry and vehicles counted, zone -1,
	// MovementZone 0, level -1, bridge 1.
	if (!IsClearToMove(1, false, false, -1, MovementZone::Normal, -1, true)) {
		return false;
	}
	Flags |= static_cast<unsigned>(CellFlag::FlagPresent);
	WallOwnerIndex = houseIndex; // +0x50
	return true;
}

// gamemd 0x487E00 CellClass::IsCoveredByBuilding() const (?)
bool CellClass::IsCoveredByBuilding() const
{
	if (Game::IsActive) { // 0xA8E9A0
		for (ObjectClass * object = FirstObject; object != nullptr; object = object->NextObject) { // +0xE4, +0x30
			if (object->WhatAmI() == AbstractType::Building) { // slot 11
				// The building's own cell, covered by that building alone,
				// is not covered.
				if (OccupyHeightsCoveringMe == 1) { // +0x100
					return false;
				}
				break;
			}
		}
	}
	return OccupyHeightsCoveringMe != 0;
}

// gamemd 0x484D60 CellClass::IsNearTunnel() const (?)
bool CellClass::IsNearTunnel() const
{
	if (Tile_Is_Tunnel()) { // inlined: TubeIndex +0x116, 0x8B4148, Land +0xEC
		return true;
	}
	// Two steps south-east (AdjacentCell 3), both through
	// CellStruct::operator+ (0x42D510).
	CellClass const * const first = MapClass::Instance.GetCellAt(MapCoords + Unsorted::AdjacentCell[3]); // 0x89F694
	if (first == nullptr) {
		return false;
	}
	CellClass const * const second = MapClass::Instance.GetCellAt(first->MapCoords + Unsorted::AdjacentCell[3]);
	if (second == nullptr) {
		return false;
	}
	if (first->Tile_Is_Tunnel() || second->Tile_Is_Tunnel()) {
		return true;
	}
	// Then the first cell's neighbours south (4, added inline) and east (2).
	CellClass const * const south = MapClass::Instance.GetCellAt(first->MapCoords + Unsorted::AdjacentCell[4]); // 0x89F698
	CellClass const * const east = MapClass::Instance.GetCellAt(first->MapCoords + Unsorted::AdjacentCell[2]); // 0x89F690
	if (south == nullptr || east == nullptr) {
		return false;
	}
	return south->Tile_Is_Tunnel() || east->Tile_Is_Tunnel();
}

// gamemd 0x483710 CellClass::GrowTiberium() (?)
bool CellClass::GrowTiberium()
{
	// The CanTiberiumGrow checks (0x483620) inlined, then one more ore.
	if (!ScenarioClass::Instance->TiberiumGrowthEnabled) { // +0x34A6
		return false;
	}
	int const tiberium = OverlayClass::GetTiberiumType(OverlayTypeIndex);
	if (tiberium == -1) {
		return false;
	}
	TiberiumClass const * const ore = TiberiumClass::Array.Items[tiberium];
	if (SlopeIndex != 0) { // +0x11C
		return false;
	}
	if (static_cast<int>(OverlayData) >= ore->NumFrames - 1) { // +0x11E; +0xE4
		return false;
	}
	// fcomp against the double 0.00001 with C0 tested: below the constant,
	// or not a number, refuses.
	if (!(ore->GrowthPercentage >= 0.00001)) { // +0xB0
		return false;
	}
	return IncreaseTiberium(OverlayClass::GetTiberiumType(OverlayTypeIndex), 1);
}

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "runtime/gamenew.h"

// gamemd 0x483620 CellClass::CanTiberiumGrow() const (?)
bool CellClass::CanTiberiumGrow() const
{
	if (!ScenarioClass::Instance->TiberiumGrowthEnabled) { // +0x34A6
		return false;
	}
	int const tiberium = OverlayClass::GetTiberiumType(OverlayTypeIndex);
	if (tiberium == -1) {
		return false;
	}
	TiberiumClass const * const ore = TiberiumClass::Array.Items[tiberium];
	if (SlopeIndex != 0) {
		return false;
	}
	if (static_cast<int>(OverlayData) >= ore->NumFrames - 1) { // +0xE4
		return false;
	}
	// fcomp against the double 0.00001 at 0x7E3810 with C0 tested: below
	// the constant, or not a number, refuses.
	return ore->GrowthPercentage >= 0.00001; // +0xB0
}

namespace {

// (Not a game function.) The test RecalcAttributes makes three times for
// [General] CliffBackImpassability: whether one of six cells around - one
// row up, one column left, two and one down the diagonal, and the two
// cells beside it on the other diagonal - stands four or more levels above
// `cell`. The search stops at the first such cell.
bool Cliff_Behind(CellClass const & cell)
{
	static CellStruct const Offsets[6] = {{0, -1}, {-1, 0}, {2, 2}, {1, 1}, {-1, 1}, {1, -1}};
	int const ceiling = static_cast<signed char>(cell.Level) + 4; // +0x11B
	for (CellStruct const & offset : Offsets) {
		CellStruct const at{static_cast<short>(cell.MapCoords.X + offset.X), static_cast<short>(cell.MapCoords.Y + offset.Y)};
		if (static_cast<signed char>(MapClass::Instance.GetCellAt(at)->Level) >= ceiling) {
			return true;
		}
	}
	return false;
}

// The exit face of the tube a tunnel tile makes, by the tile's place in
// its set of four (four ints at 0x81CC20).
constexpr int TunnelExitFaces[4] = {2, 4, 6, 0};

} // namespace

// gamemd 0x47D2B0 CellClass::RecalcAttributes(int)
void CellClass::RecalcAttributes(int level)
{
	if (this == &MapClass::InvalidCell) { // 0xABDC50
		return;
	}
	MapClass & map = MapClass::Instance;
	// The cell's entries in the path finder's two arrays; the index is
	// worked out once for each. The executable makes the arrays with the
	// map and writes through them unchecked (through null for a map
	// without them).
	CellLevelPassabilityStruct * entry = &map.LevelAndPassability[map.GetLevelAndPassabilityIndex(MapCoords)]; // +0x68
	LevelAndPassabilityStruct2 * entry2 = &map.LevelAndPassabilityStruct2pointer_70[map.GetLevelAndPassabilityIndex(MapCoords)]; // +0x70
	if constexpr (Fixes::Enabled) {
		// FIX CellRecalcNoArrays: the executable writes the cell's entries
		// through the path finder's arrays unchecked (through null for a map
		// whose arrays are not made); this writes no entry then.
		if (map.LevelAndPassability == nullptr) {
			entry = nullptr;
		}
		if (map.LevelAndPassabilityStruct2pointer_70 == nullptr) {
			entry2 = nullptr;
		}
	}
	// The three stores every way out ends with (the order of the stores
	// differs between the ways out; nothing can see it).
	auto const store = [this, entry, entry2] {
		if (!Fixes::Enabled || entry != nullptr) {
			entry->CellLevel = Level;                                // +0x01
			entry->CellPassability = static_cast<char>(Passability); // +0x00; cell +0x4C
		}
		if (!Fixes::Enabled || entry2 != nullptr) {
			entry2->CellLevel = static_cast<unsigned char>(Level);   // +0x08
		}
	};
	RulesClass const * const rules = RulesClass::Instance;

	int const overlay = OverlayTypeIndex; // +0x44
	if (overlay != -1) {
		OverlayTypeClass const * const type = OverlayTypeClass::ArrayItems[overlay];
		Land = type->Land; // +0x298
		if (Land == LandType::Wall || Land == LandType::Railroad || type->NoUseTileLandType) { // +0x2AC
			// The overlay decides the ground by itself.
			if (IsoTileTypeIndex != 0xFFFF && IsoTileTypeIndex < IsometricTileTypeClass::Array.Count) {
				SlopeIndex = static_cast<unsigned char>(
					IsometricTileTypeClass::Array.Items[IsoTileTypeIndex]->GetRampKind(static_cast<unsigned char>(SubTileIndex)));
			}
			if (SlopeIndex != 0 && type->Tiberium) { // +0x2A9
				OverlayTypeIndex = -1;
				OverlayData = 0;
			}
			if (rules->CliffBackImpassability != 0 && Cliff_Behind(*this) && rules->CliffBackImpassability == 2) { // +0x664
				Land = LandType::Rock;
			}
			SetupLAT();
			RecalcPassability();
			store();
			return;
		}
	}

	if (IsoTileTypeIndex >= IsometricTileTypeClass::Array.Count) {
		IsoTileTypeIndex = 0xFFFF;
	}
	if (IsoTileTypeIndex == 0xFFFF) {
		// No tile: the overlay's land, or clear ground.
		if (overlay == -1 || OverlayTypeClass::ArrayItems[overlay]->NoUseTileLandType) {
			Land = LandType::Clear;
		} else {
			Land = OverlayTypeClass::ArrayItems[overlay]->Land;
		}
		SlopeIndex = 0;
	} else {
		// The tile as it is now; SetupLAT below may give the cell another
		// one, but everything after it still asks this one.
		IsometricTileTypeClass * const tile = IsometricTileTypeClass::Array.Items[IsoTileTypeIndex];
		bool has = tile->HasCell(static_cast<unsigned char>(SubTileIndex), false);
		if (SlopeIndex != 0 && !has) {
			has = tile->HasCell(static_cast<unsigned char>(SubTileIndex), true);
		}
		if (!has) {
			// The tile has no such cell: the cell loses its tile.
			IsoTileTypeIndex = 0xFFFF;
			SubTileIndex = 0;
			Land = LandType::Clear;
			SlopeIndex = 0;
			if (rules->CliffBackImpassability != 0 && Cliff_Behind(*this) && rules->CliffBackImpassability == 2
				&& Land == LandType::Clear) {
				Land = LandType::Rock;
			}
			RecalcPassability();
			store();
			return;
		}
		SlopeIndex = static_cast<unsigned char>(tile->GetRampKind(static_cast<unsigned char>(SubTileIndex)));
		SetupLAT();
		if (OverlayTypeIndex == -1) {
			Land = tile->GetLandType(static_cast<unsigned char>(SubTileIndex));
		} else {
			int const tiberium = OverlayClass::GetTiberiumType(OverlayTypeIndex);
			if (tiberium == -1) {
				if (!OverlayTypeClass::ArrayItems[OverlayTypeIndex]->NoUseTileLandType) {
					Land = tile->GetLandType(static_cast<unsigned char>(SubTileIndex));
				}
			} else if (SlopeIndex < 5) {
				// Ore on flat ground or one of the four plain ramps: the
				// land is Tiberium when the ore's overlay calls itself
				// clear, and stays the overlay's own (stored above)
				// otherwise.
				if (OverlayTypeClass::ArrayItems[OverlayTypeIndex]->Land == LandType::Clear) {
					Land = LandType::Tiberium;
				}
			} else {
				// Ore does not lie on the other ramps: it goes.
				Land = tile->GetLandType(static_cast<unsigned char>(SubTileIndex));
				OverlayTypeIndex = -1;
				OverlayData = 0;
			}
		}

		// A tunnel tile without a tube gets one: the four tiles of each
		// tunnel set face four ways.
		if (Land == LandType::Tunnel && (TubeIndex < 0 || TubeIndex >= TubeClass::ArrayCount)) { // +0x116; 0x8B4148
			int const index = IsoTileTypeIndex;
			int first = 0;
			bool found = true;
			if (index >= IsometricTileTypeClass::Tunnels && index <= IsometricTileTypeClass::Tunnels + 3) {
				first = IsometricTileTypeClass::Tunnels; // 0xAA1054
			} else if (index >= IsometricTileTypeClass::TrackTunnels && index <= IsometricTileTypeClass::TrackTunnels + 3) {
				first = IsometricTileTypeClass::TrackTunnels; // 0xABB108
			} else if (index >= IsometricTileTypeClass::DirtTunnels && index <= IsometricTileTypeClass::DirtTunnels + 3) {
				first = IsometricTileTypeClass::DirtTunnels; // 0xAA10B4
			} else if (index >= IsometricTileTypeClass::DirtTrackTunnels
				&& index <= IsometricTileTypeClass::DirtTrackTunnels + 3) {
				first = IsometricTileTypeClass::DirtTrackTunnels; // 0xABAD2C
			} else {
				found = false;
			}
			// (The difference is also compared with -1, which it never is.)
			if (found && index - first != -1) {
				new (std::nothrow) TubeClass(&MapCoords, TunnelExitFaces[index - first]); // lists itself in TubeClass::Array
			}
		}

		if (level != -1) {
			Level = static_cast<char>(level);
		}

		int width = 0;
		int height = 0;
		tile->GetCellSize(static_cast<unsigned char>(SubTileIndex), &width, &height);
		unknown_11D = static_cast<char>((height - 30) / 15); // +0x11D

		// The tile's animation, made once per cell.
		if ((Flags & static_cast<unsigned>(CellFlag::AnimAttached)) == 0 && tile->TileAnimIndex != -1 // +0x2C8
			&& tile->TileAttachesTo == static_cast<int>(static_cast<unsigned char>(SubTileIndex))) {       // +0x2D4
			int const z = static_cast<signed char>(Level) * Unsorted::LevelHeight; // 0x89E7C0
			int const x = MapCoords.X * 256 + 128;
			int const y = MapCoords.Y * 256 + 128;
			CoordStruct offset;
			TacticalClass::Instance->PixelToCoords(&offset, tile->TileOffset); // +0x2CC
			CoordStruct const at{offset.X + x, offset.Y + y, offset.Z + z};
			AnimClass * const anim =
				GameNew<AnimClass>(AnimTypeClass::ArrayItems[tile->TileAnimIndex], at, 0, -1, 0x1600u, 0, false);
			// The original writes the three fields through the pointer
			// whether or not the allocation gave one; nothing is written
			// here without an animation.
			if (anim != nullptr) {
				anim->UseCellLightConvert = true;   // +0x196
				anim->ZAdjust = tile->TileZAdjust;  // +0x100; tile +0x2D8
				anim->DeleteOnMapCleanup = true;    // +0x197
			}
			Flags |= static_cast<unsigned>(CellFlag::AnimAttached);
		}

		// The cells a shadow-casting tile darkens for what flies over
		// them. The list ends at (0x7FFF, 0x7FFF) or at the zero cell (the
		// CellStruct at 0x89E748).
		if (tile->ShadowCaster) { // +0x2E1
			if (CellStruct const * cells = tile->GetShadowCells()) {
				for (; !(cells->X == 0x7FFF && cells->Y == 0x7FFF) && !(cells->X == 0 && cells->Y == 0); ++cells) {
					CellStruct const at{static_cast<short>(cells->X + MapCoords.X), static_cast<short>(cells->Y + MapCoords.Y)};
					map.GetCellAt(at)->Flags |= static_cast<unsigned>(CellFlag::DrawDarkenIfInAir);
				}
			}
		}
	}

	if (rules->CliffBackImpassability != 0 && Cliff_Behind(*this) && rules->CliffBackImpassability == 2
		&& (Land == LandType::Clear || Land == LandType::Water || Land == LandType::Beach || Land == LandType::Ice)) {
		Land = LandType::Rock;
	}
	RecalcPassability();
	store();
}

// gamemd 0x480A80 CellClass::ReduceTiberium(int)
int CellClass::ReduceTiberium(int amount)
{
	// The overlay's shadow and picture rectangles, joined (the rectangle
	// union 0x487F40 inlined, with its one-pixel overshoot). Quirk kept:
	// only Y is made relative to the view.
	RectangleStruct shadow;
	ShapeRect(&shadow);
	RectangleStruct picture;
	GetContainingRect(&picture);
	RectangleStruct dirty;
	Drawing::Union(&dirty, picture, shadow);
	dirty.Y -= DSurface::ViewBounds.Y; // 0x886FA4

	int const tiberium = OverlayClass::GetTiberiumType(OverlayTypeIndex);
	if (amount <= 0 || tiberium == -1) {
		return 0;
	}
	TiberiumClass * const ore = TiberiumClass::Array.Items[tiberium];
	// Quirk kept: a cell holding exactly 12 units is offered for growing
	// before anything is taken, and RegisterForGrowth refuses a cell with
	// 12 units, so the offer comes to nothing.
	if (OverlayData == 11) {
		ore->RegisterForGrowth(&MapCoords);
	}
	int taken = OverlayData;
	if (amount < static_cast<int>(OverlayData) + 1) {
		OverlayData = static_cast<unsigned char>(OverlayData - amount);
		taken = amount;
	} else {
		// All of it. (The answer stays the old OverlayData, one less than
		// the units that lay here.)
		OverlayTypeIndex = -1;
		OverlayData = 0;
		RecalcAttributes(-1);
		RadarClass::Instance.QueueCell(&MapCoords);
		TiberiumClass::ClearSpreadCell(MapCoords);
		for (int facing = 0; facing < 8; ++facing) {
			CellStruct const & step = Unsorted::AdjacentCell[facing & 7];
			CellStruct neighbour{static_cast<short>(step.X + MapCoords.X), static_cast<short>(step.Y + MapCoords.Y)};
			if (MapClass::Instance.CoordinatesLegal(neighbour)
				&& !ore->SpreadLogic.CellIndexesWithTiberium[ToSurfaceIndex(neighbour)]) { // +0xF8
				ore->RegisterForSpread(&neighbour);
			}
		}
	}
	TacticalClass::Instance->RegisterDirtyArea(dirty, false);
	return taken;
}

// gamemd 0x487190 CellClass::IncreaseTiberium(int, int)
bool CellClass::IncreaseTiberium(int tiberiumIndex, int amount)
{
	TiberiumClass * const tiberium = TiberiumClass::Array.Items[tiberiumIndex]; // 0xB0F4EC, unchecked
	if (amount >= tiberium->NumFrames) { // +0xE4
		return false;
	}

	if (CanTiberiumGerminate(tiberium)) {
		// operator new(0xB0), then the random pick, then the constructor;
		// without memory there is no pick and no overlay.
		void * const memory = ::operator new(sizeof(OverlayClass), std::nothrow);
		if (memory != nullptr) {
			CellStruct const where = MapCoords; // +0x24
			Randomizer & random = ScenarioClass::Instance->Random; // +0x218
			int const first = tiberium->Image->ArrayIndex; // +0xE0, +0x294
			OverlayTypeClass * type;
			// The slope branch cannot be reached: CanTiberiumGerminate
			// refuses a sloped cell.
			if (SlopeIndex != 0) { // +0x11C
				int const pick = random.RandomRanged(0, 1);
				type = OverlayTypeClass::ArrayItems[first + SlopeIndex * 2 + tiberium->NumImages + pick - 2]; // 0xA83D84; +0xE8
			} else {
				int const pick = random.RandomRanged(0, 11);
				type = OverlayTypeClass::ArrayItems[first + pick];
			}
			new (memory) OverlayClass(type, where, -1); // 0x5FC380
		}
		tiberium->RegisterForGrowth(&MapCoords);
		OverlayData = static_cast<unsigned char>(amount); // +0x11E

		// Shape, containing and tile rectangle, asked in that order; the
		// tile and containing ones joined first, then the shape.
		RectangleStruct shape;
		ShapeRect(&shape);
		RectangleStruct containing;
		GetContainingRect(&containing);
		RectangleStruct tile;
		GetTileRect(&tile);
		RectangleStruct both;
		Drawing::Union(&both, tile, containing);
		RectangleStruct all;
		Drawing::Union(&all, both, shape);
		// RectangleStruct(TopLeft() - the view's corner, width, height).
		TacticalClass::Instance->RegisterDirtyArea(
			RectangleStruct{all.X - DSurface::ViewBounds.X, all.Y - DSurface::ViewBounds.Y, all.Width, all.Height}, false);
		RadarClass::Instance.QueueCell(&MapCoords);
		return true;
	}

	if (!ScenarioClass::Instance->TiberiumGrowthEnabled) { // +0x34A6
		return false;
	}
	int const held = OverlayClass::GetTiberiumType(OverlayTypeIndex); // +0x44
	if (held == -1) {
		return false;
	}
	TiberiumClass const * const here = TiberiumClass::Array.Items[held];
	if (SlopeIndex != 0 || static_cast<int>(OverlayData) >= here->NumFrames - 1) {
		return false;
	}
	// fcomp against the double 0.00001 at 0x7E3810 with C0 tested: below
	// the constant, or not a number, refuses.
	if (!(here->GrowthPercentage >= 1e-05)) { // +0xB0
		return false;
	}
	// The executable asks for the ore's index again.
	if (OverlayClass::GetTiberiumType(OverlayTypeIndex) != tiberiumIndex) {
		return false;
	}
	OverlayData = static_cast<unsigned char>(OverlayData + amount);
	int const last = tiberium->NumFrames - 1;
	if (static_cast<int>(OverlayData) >= last) {
		OverlayData = static_cast<unsigned char>(last);
	}

	// The tile and containing rectangles joined, then the shape (the
	// rectangle union 0x487F40 inlined both times).
	RectangleStruct tile;
	GetTileRect(&tile);
	RectangleStruct containing;
	GetContainingRect(&containing);
	RectangleStruct both;
	Drawing::Union(&both, tile, containing);
	RectangleStruct shape;
	ShapeRect(&shape);
	RectangleStruct all;
	Drawing::Union(&all, both, shape);
	TacticalClass::Instance->RegisterDirtyArea(
		RectangleStruct{all.X - DSurface::ViewBounds.X, all.Y - DSurface::ViewBounds.Y, all.Width, all.Height}, false);
	tiberium->RegisterForSpread(&MapCoords);
	return true;
}

namespace {

// The neighbours UpdateWallConnections visits and asks about, as
// FacingType numbers (five ints at 0x81CC70): north, east, south, west and
// -1 for the cell itself. The join bits are in the order of the first
// four.
constexpr int WallFacings[5] = {0, 2, 4, 6, -1};

// (Not a game function.) The cell `facing` steps to from `cell`; the cell
// itself for a number that is no facing (the unsigned compare with 8 the
// executable makes).
CellClass * Wall_Neighbour(CellClass * cell, int facing)
{
	if (static_cast<unsigned>(facing) >= 8) {
		return cell;
	}
	return MapClass::Instance.GetCellAt(cell->MapCoords + Unsorted::AdjacentCell[facing & 7]);
}

} // namespace

// gamemd 0x480630 CellClass::UpdateWallConnections(bool) (?)
void CellClass::UpdateWallConnections(bool skipSelf)
{
	MapClass & map = MapClass::Instance;
	for (int const which : WallFacings) {
		CellClass * const cell = Wall_Neighbour(this, which);
		if (!skipSelf || which != -1) {
			// The two overlay rectangles are asked for and partly joined,
			// and the result is dropped: nothing but the calls remains.
			RectangleStruct unusedPicture;
			cell->GetContainingRect(&unusedPicture);
			RectangleStruct unusedShadow;
			cell->ShapeRect(&unusedShadow);
		}

		// CellClass::MarkForRedraw (0x486E70) inlined, the rectangles
		// asked for in another order.
		RectangleStruct shadow;
		cell->ShapeRect(&shadow);
		RectangleStruct picture;
		cell->GetContainingRect(&picture);
		RectangleStruct tile;
		cell->GetTileRect(&tile);
		RectangleStruct both;
		Drawing::Union(&both, tile, picture);
		RectangleStruct all;
		Drawing::Union(&all, both, shadow);
		TacticalClass::Instance->RegisterDirtyArea(
			RectangleStruct{all.X - DSurface::ViewBounds.X, all.Y - DSurface::ViewBounds.Y, all.Width, all.Height}, false);
		RadarClass::Instance.QueueCell(&cell->MapCoords);

		if (cell->OverlayTypeIndex == -1 || !OverlayTypeClass::ArrayItems[cell->OverlayTypeIndex]->Wall) { // +0x2A8
			continue;
		}

		unsigned joins = 0;
		for (int bit = 0; bit < 4; ++bit) {
			CellClass const * const neighbour = Wall_Neighbour(cell, WallFacings[bit]);
			if (neighbour->ConnectsToOverlay(cell->OverlayTypeIndex, WallFacings[bit])) {
				joins |= 1u << bit;
			}
		}
		int const oldPassability = cell->Passability; // +0x4C
		cell->OverlayData = static_cast<unsigned char>((cell->OverlayData & 0xF0) | static_cast<unsigned char>(joins));

		// The overlay kinds that vanish at certain stages. Each test reads
		// the cell as the one before left it. The first does not reset the
		// wall's owner.
		bool removed = false;
		if ((cell->OverlayTypeIndex == 2 || cell->OverlayTypeIndex == 0x1A)
			&& (cell->OverlayData == 0x30 || cell->OverlayData == 0x20)) {
			cell->OverlayTypeIndex = -1;
			cell->OverlayData = 0;
			AbstractClass::AnnounceExpiredPointer(cell, true);
			removed = true;
		}
		if (cell->OverlayTypeIndex == 0 && (cell->OverlayData == 0x10 || cell->OverlayData == 0x20)) {
			cell->OverlayTypeIndex = -1;
			cell->OverlayData = 0;
			cell->WallOwnerIndex = -1; // +0x50
			AbstractClass::AnnounceExpiredPointer(cell, true);
			removed = true;
		}
		if (cell->OverlayTypeIndex == 1 && cell->OverlayData == 0x20) {
			cell->OverlayTypeIndex = -1;
			cell->OverlayData = 0;
			cell->WallOwnerIndex = -1;
			AbstractClass::AnnounceExpiredPointer(cell, true);
			removed = true;
		}
		if (cell->OverlayTypeIndex == 0x16 && (cell->OverlayData == 0x10 || cell->OverlayData == 0x20)) {
			cell->OverlayTypeIndex = -1;
			cell->OverlayData = 0;
			cell->WallOwnerIndex = -1;
			AbstractClass::AnnounceExpiredPointer(cell, true);
			removed = true;
		}
		if (cell->OverlayTypeIndex == 3 && cell->OverlayData == 0x10) {
			cell->OverlayTypeIndex = -1;
			cell->OverlayData = 0;
			cell->WallOwnerIndex = -1;
			AbstractClass::AnnounceExpiredPointer(cell, true);
			removed = true;
		}

		cell->RecalcAttributes(-1);
		if (cell->Passability != oldPassability) {
			if (removed) {
				map.ResetZones(cell->MapCoords);
				map.RecalculateSubZones(cell->MapCoords);
				for (unsigned facing = 0; facing < 8; ++facing) {
					CellStruct const & step = Unsorted::AdjacentCell[facing & 7];
					CellStruct const at{static_cast<short>(cell->MapCoords.X + step.X),
						static_cast<short>(cell->MapCoords.Y + step.Y)};
					--map.GetCellAt(at)->BlockedNeighbours; // +0x122
				}
			} else {
				map.RecalculateZones(cell->MapCoords);
				map.RecalculateSubZones(cell->MapCoords);
			}
		}
	}
}

// gamemd 0x480CB0 CellClass::DamageWall(int)
bool CellClass::DamageWall(int damage)
{
	if (OverlayTypeIndex == -1) {
		return false;
	}
	OverlayTypeClass const * const type = OverlayTypeClass::ArrayItems[OverlayTypeIndex];
	if (!type->Wall) { // +0x2A8
		return false;
	}
	// Too weak a hit only sometimes gets through: a number drawn from 0
	// to the wall's Strength must be below the damage. Not during
	// scenario setup, and not for -1 ("remove").
	if (damage != -1 && damage < type->Strength && Unsorted::ScenarioInit == 0 // +0x2A4; 0xA8E7AC
		&& !(ScenarioClass::Instance->Random.RandomRanged(0, type->Strength) < damage)) {
		return false;
	}

	// As in ReduceTiberium: shadow and picture joined, only Y made
	// relative to the view.
	RectangleStruct shadow;
	ShapeRect(&shadow);
	RectangleStruct picture;
	GetContainingRect(&picture);
	RectangleStruct dirty;
	Drawing::Union(&dirty, picture, shadow);
	dirty.Y -= DSurface::ViewBounds.Y;
	TacticalClass::Instance->RegisterDirtyArea(dirty, false);

	OverlayData = static_cast<unsigned char>(OverlayData + 0x10);
	if (static_cast<int>(OverlayData >> 4) == type->DamageLevels - 1 && type->DamageLevels > 2) { // +0x2A0
		// The last stage of a wall with more than two: its orthogonal
		// neighbours of the same kind that are still whole take 200.
		// LIBRARY Delta6 (Phobos 0.5): [CombatDamage] AdjacentWallDamage=.
		for (int facing = 0; facing < 8; facing += 2) {
			CellClass * const neighbour = Wall_Neighbour(this, facing);
			int const other = neighbour->OverlayTypeIndex;
			if (other != -1 && OverlayTypeClass::ArrayItems[other]->Wall && other == OverlayTypeIndex
				&& neighbour->OverlayData < 0x10) {
				neighbour->DamageWall(Library::Points ? Library::Delta6::Adjacent_Wall_Damage() : 200);
			}
		}
	}

	if (damage != -1) {
		int const stage = OverlayData >> 4;
		if (stage < type->DamageLevels) {
			if (stage != type->DamageLevels - 1) {
				return false;
			}
			if ((OverlayData & 0xF) != 0) {
				return false;
			}
		}
	}

	// The wall goes.
	WallOwnerIndex = -1; // +0x50
	OverlayTypeIndex = -1;
	OverlayData = 0;
	RecalcAttributes(-1);
	MapClass & map = MapClass::Instance;
	map.ResetZones(MapCoords);
	map.RecalculateSubZones(MapCoords);
	RadarClass::Instance.QueueCell(&MapCoords);
	map.GetCellAt(MapCoords + Unsorted::AdjacentCell[0])->UpdateWallConnections(false); // north
	map.GetCellAt(MapCoords + Unsorted::AdjacentCell[6])->UpdateWallConnections(false); // west
	map.GetCellAt(MapCoords + Unsorted::AdjacentCell[4])->UpdateWallConnections(false); // south
	map.GetCellAt(MapCoords + Unsorted::AdjacentCell[2])->UpdateWallConnections(false); // east
	AbstractClass::AnnounceExpiredPointer(this, true);
	for (int facing = 0; facing < 8; ++facing) {
		CellStruct const & step = Unsorted::AdjacentCell[facing & 7];
		CellStruct const at{static_cast<short>(MapCoords.X + step.X), static_cast<short>(MapCoords.Y + step.Y)};
		--map.GetCellAt(at)->BlockedNeighbours; // +0x122
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 (Phobos 0.6): whoever aimed at the wall lets go,
		// however it went.
		Library::Delta6::Wall_Gone(this);
	}
	return true;
}

// gamemd 0x483780 CellClass::SpreadTiberium(bool)
bool CellClass::SpreadTiberium(bool forced)
{
	if (!forced) {
		if ((ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::TiberiumSpreads)) == 0) { // 0xA8B230
			return false;
		}
		int const type = OverlayClass::GetTiberiumType(OverlayTypeIndex); // +0x44; 0x5FDD20
		if (type == -1) {
			return false;
		}
		if (OverlayData <= type / 2) { // +0x11E; quirk kept: half the ore's index
			return false;
		}
		if (SlopeIndex != 0) { // +0x11C
			return false;
		}
		if (!(TiberiumClass::Array.Items[type]->SpreadPercentage >= 1e-05)) { // 0xB0F4EC; +0xA0; 0x7E3810
			return false;
		}
		if (FirstObject != nullptr) { // +0xE4
			return false;
		}
	}
	int type = OverlayClass::GetTiberiumType(OverlayTypeIndex);
	if (type == -1) {
		if (!forced) {
			return false;
		}
		type = 0;
	}
	TiberiumClass const * const tiberium = TiberiumClass::Array.Items[type];
	int const first = ScenarioClass::Instance->Random.RandomRanged(0, 7); // +0x218; 0x65C7E0
	for (int i = 0; i < 8; ++i) {
		// (The executable keeps a branch for a direction past 7, which the
		// mask never gives: the cell itself.)
		CellStruct const at = MapCoords + Unsorted::AdjacentCell[(i + first) & 7]; // +0x24; 0x89F688
		CellClass * const neighbour = MapClass::Instance.GetCellAt(at); // 0x87F7E8; 0x5657A0
		if (neighbour != nullptr && neighbour->CanTiberiumGerminate(tiberium)) { // 0x4838E0
			return neighbour->IncreaseTiberium(type, 3); // 0x487190
		}
	}
	return false;
}

#include "super/lightningstorm.h"
#include "super/nukeflash.h"
#include "super/psydom.h"

namespace {

// A 16-bit word read signed, scaled by a 16.16 factor (imul; sar 16).
short ScaleWord(unsigned short word, unsigned factor)
{
	int const product = static_cast<int>(static_cast<unsigned>(static_cast<int>(static_cast<short>(word))) * factor);
	return static_cast<short>(product >> 16);
}

// Held to 0..2000, read signed.
unsigned short Clamp2000(short value)
{
	if (value >= 2000) {
		value = 2000;
	}
	return static_cast<unsigned short>(value < 1 ? 0 : value);
}

} // namespace

// gamemd 0x484680 CellClass::UpdateCellLighting()
void CellClass::UpdateCellLighting()
{
	ScenarioClass const * const scenario = ScenarioClass::Instance; // 0xA8B230
	int const ambient = static_cast<int>(static_cast<unsigned>(scenario->AmbientCurrent) * 1000u) / 100; // +0x352C
	unsigned short const base = static_cast<unsigned short>(ambient + Ambient); // a word sum; +0x108
	Intensity_Normal = base; // +0x10A
	Color1_Blue = base;      // +0x10E
	LightingStruct const * lighting;
	if (LightningStorm::IsActive()) { // 0x53A100
		lighting = &scenario->IonLighting; // +0x354C
		if constexpr (Library::Points) {
			// LIBRARY Alpha5 NewLightningStorm (1.08): a clone's own lighting.
			if (LightingStruct const * const clone = Library::Alpha5::Storm_Lighting()) {
				lighting = clone;
			}
		}
	} else if (PsyDom::Active()) { // 0x53B400
		lighting = &scenario->DominatorLighting; // +0x3580
		if constexpr (Library::Points) {
			// LIBRARY Alpha2 NewDominator (1.05): a clone's own lighting.
			if (LightingStruct const * const clone = Library::Alpha2::Dominator_Lighting()) {
				lighting = clone;
			}
		}
	} else if (NukeFlash::IsFadingIn()) { // 0x53A110
		lighting = &scenario->NukeLighting; // +0x3564
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 Light.* (Ares 0.2): the nuke's own lighting.
			if (LightingStruct const * const own = Library::Gamma2::Super_Lighting(0)) {
				lighting = own;
			}
		}
	} else {
		lighting = &scenario->NormalLighting; // +0x3534
	}
	unsigned const height = static_cast<unsigned>(static_cast<int>(Level)); // +0x11B, signed
	unsigned const step = static_cast<unsigned>(lighting->Level); // +0x10
	unsigned const ground = static_cast<unsigned>(lighting->Ground); // +0x0C
	Intensity_Normal = static_cast<unsigned short>(Intensity_Normal + step * height - ground);
	Color1_Blue = static_cast<unsigned short>(Color1_Blue + step * (height + 4) - ground);
	short const terrain = ScaleWord(Intensity_Normal, Intensity); // +0x104
	short const raised = ScaleWord(Color1_Blue, Intensity);
	Intensity_Normal = Clamp2000(static_cast<short>(Intensity_Normal));
	Intensity_Terrain = Clamp2000(terrain); // +0x10C
	Color1_Blue = Clamp2000(raised);
}

// gamemd 0x4848B0 CellClass::GetCliffDirection(CoordStruct const *) const (?)
int CellClass::GetCliffDirection(CoordStruct const * from) const
{
	MapClass const & map = MapClass::Instance; // 0x87F7E8
	Point2D const leptons{from->X, from->Y};
	CellStruct const origin = map.GetTargetCell(leptons)->MapCoords; // 0x565730; +0x24
	int const dx = MapCoords.X - origin.X;
	int const dy = MapCoords.Y - origin.Y;
	// The nine words at 0x81CD4C; the code indexes from the middle one
	// (0x81CD5C) with 3 dy + dx, unchecked: a step of more than a cell
	// reads the words around them, kept here as one block (.data the game
	// never writes): the eight neighbour steps at 0x81CCE8, the ore frames
	// at 0x81CD28, the directions, then CellClass's run-time type
	// descriptor at 0x81CD70 (its vtable 0x7F9594, a zero word and
	// ".?AVCellClass@@"). Past the block the read goes on into what
	// follows (C++ cannot reproduce it).
	static int const words[40] = {
		-1, -1, 0, -1, 1, -1, -1, 0, 1, 0, -1, 1, 0, 1, 1, 1, // 0x81CCE8
		0, 1, 3, 4, 6, 7, 8, 10, 11,                         // 0x81CD28
		7, 0, 1, 6, -1, 2, 5, 4, 3,                          // 0x81CD4C
		0x007F9594, 0, 0x56413F2E, 0x6C6C6543, 0x73616C43, 0x00404073, // 0x81CD70
	};
	int const * const directions = &words[29]; // 0x81CD5C
	int const index = dy * 3 + dx;
	int direction = 0;
	if constexpr (Fixes::Enabled) {
		// FIX CellCliffDirectionBound: the executable reads the direction
		// table with 3 dy + dx unchecked, past it for a step of more than
		// a cell (the words next to it: other tables, then a type
		// descriptor); this answers -1 (no turn) then.
		direction = index >= -4 && index <= 4 ? directions[index] : -1;
	} else {
		direction = directions[index]; // unbounded
	}
	if (dx == 0 || dy == 0) {
		return direction;
	}
	CellStruct first;
	CellStruct second;
	if (dx == dy) {
		first = CellStruct{static_cast<short>(origin.X + dx), origin.Y};
		second = CellStruct{origin.X, static_cast<short>(origin.Y + dy)};
	} else {
		// The offsets swapped: the two cells on the far sides.
		first = CellStruct{static_cast<short>(origin.X + dy), origin.Y};
		second = CellStruct{origin.X, static_cast<short>(origin.Y + dx)};
	}
	// The cell holding `from` is looked up again for each comparison.
	int const firstLimit = static_cast<signed char>(map.GetTargetCell(leptons)->Level) + 2; // +0x11B
	bool const firstHigh = static_cast<signed char>(map.GetCellAt(first)->Level) >= firstLimit; // 0x5657A0
	int const secondLimit = static_cast<signed char>(map.GetTargetCell(leptons)->Level) + 2;
	bool const secondHigh = static_cast<signed char>(map.GetCellAt(second)->Level) >= secondLimit;
	if (firstHigh) {
		return secondHigh ? direction : (direction - 1) & 7;
	}
	return secondHigh ? direction + 1 : direction;
}

// gamemd 0x485080 CellClass::GetContentTopHeight() const (?)
int CellClass::GetContentTopHeight() const
{
	int height = GetFloorHeight(Point2D{0x80, 0x80}); // 0x47B3A0: the centre
	if (Game::IsActive) { // 0xA8E9A0
		for (ObjectClass * object = FirstObject; object != nullptr; object = object->NextObject) { // +0xE4, +0x30
			if (object->WhatAmI() == AbstractType::Building) { // slot 11
				CoordStruct extent;
				return height + static_cast<BuildingClass *>(object)->Type->Dimension2(&extent)->Z; // +0x520; slot 31
			}
		}
	}
	if (FindTechnoNearestTo(Point2D{0, 0}, false, nullptr) != nullptr) { // 0x47C3D0
		height += 85;
	}
	return height;
}

// gamemd 0x481130 CellClass::IsSpotFree(int, bool) const (?)
bool CellClass::IsSpotFree(int spot, bool alt) const
{
	if (spot == 0 || spot == 1) {
		return false;
	}
	// The bit is made in a byte (the shift count taken modulo 32 first).
	unsigned char const bit = static_cast<unsigned char>(1u << (spot & 0x1F));
	unsigned const flags = alt ? AltOccupationFlags : OccupationFlags; // +0x128, +0x124
	return (static_cast<unsigned char>(flags) & bit) == 0;
}

#include "platform/com.h"

#include <cstdint>

// gamemd 0x483C10 CellClass::Save(IStream *, int)
long OPENYR_SYSTEM_CALL CellClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) < 0) {
		return result;
	}
	if (FoggedObjects != nullptr) { // +0x28
		int count = FoggedObjects->Count; // +0x10
		result = stream->Write(&count, 4, nullptr); // slot +0x10
		if (static_cast<int>(result) < 0) {
			return result;
		}
		// The count as it was written (the stack copy).
		for (int i = 0; i < count; ++i) {
			// Each pointer as the four bytes a saved game holds (the low
			// 32 bits of the address).
			std::uint32_t const id = static_cast<std::uint32_t>(
				reinterpret_cast<std::uintptr_t>(FoggedObjects->Items[i])); // +0x04
			if (static_cast<int>(stream->Write(&id, 4, nullptr)) < 0) {
				break;
			}
		}
	}
	return 0;
}

// gamemd 0x489270 CellClass::ChainReaction(CellStruct const *)
void CellClass::ChainReaction(CellStruct const * cell)
{
	(void)cell; // a bare `ret` in the executable
}
