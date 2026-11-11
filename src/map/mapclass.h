#pragma once

#include "cell/cellclass.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class AbstractClass;
class AnimTypeClass;
class HouseClass;
class ObjectClass;
class TagClass;
class WarheadTypeClass;

// A link between two path-finding zones (YRpp MapClass.h,
// ZoneConnectionClass), 0x10 bytes: the cells on either side.
struct ZoneConnectionClass
{
	CellStruct FromMapCoords;  // +0x00
	CellStruct ToMapCoords;    // +0x04
	bool unknown_bool_08;      // +0x08  YRpp's name
	CellClass * Cell;          // +0x0C
};

// Equality for DynamicVectorClass<ZoneConnectionClass>::FindItemIndex
// (YRpp defines it as a member); every field must match.
inline bool operator==(ZoneConnectionClass const & left, ZoneConnectionClass const & right)
{
	return left.FromMapCoords == right.FromMapCoords && left.ToMapCoords == right.ToMapCoords
		&& left.unknown_bool_08 == right.unknown_bool_08 && left.Cell == right.Cell;
}

// How a unit type moves, for the path finder's zones (YRpp
// GeneralDefinitions.h, MovementZone): the index into MapClass::
// MovementZones.
enum class MovementZone : int
{
	None = -1,
	Normal = 0,
	Crusher = 1,
	Destroyer = 2,
	AmphibiousDestroyer = 3,
	AmphibiousCrusher = 4,
	Amphibious = 5,
	Subterrannean = 6,
	Infantry = 7,
	InfantryDestroyer = 8,
	Fly = 9,
	Water = 10,
	WaterBeach = 11,
	CrusherAll = 12,
};

// One entry of MapClass::LevelAndPassability (YRpp MapClass.h), 4 bytes.
struct CellLevelPassabilityStruct
{
	char CellPassability;          // +0x00
	char CellLevel;                // +0x01
	unsigned short ZoneArrayIndex; // +0x02  index into each MovementZones array
};

// The map: its cells and bounds. Only the fields the converted functions
// touch are declared (names and original offsets from YRpp MapClass.h).
//
// Cells are indexed y * 512 + x. MapRect.Width is the map's size in cells
// along a diagonal; VisibleRect is the playable area inside it.
class MapClass
{
public:
	// (?) YRpp GScreenClass::Bitfield ("default is 2"): the redraw mode
	// RedrawSidebar records while it is not 2. The map object begins with
	// the GScreenClass part in the executable.
	int RedrawBitfield = 2;                      // +0x0C
	// The zone number of every passability zone, one array per
	// MovementZone (YRpp declares void *[13]; the code reads 16-bit
	// entries).
	unsigned short * MovementZones[13] = {};     // +0x18
	DynamicVectorClass<ZoneConnectionClass> ZoneConnections;  // +0x50
	CellLevelPassabilityStruct * LevelAndPassability = nullptr;  // +0x68  one entry per cell, see GetLevelAndPassabilityIndex
	int ValidMapCellCount = 0;                   // +0x6C  entries of the per-cell level/passability array
	// YRpp's names. The path finder (0x42C1C0) allocates, for each of
	// three levels, three tables of as many words as the count here.
	int unknown_74 = 0;                          // +0x74
	int unknown_78 = 0;                          // +0x78
	int unknown_7C = 0;                          // +0x7C
	RectangleStruct MapRect{};                   // +0xEC
	RectangleStruct VisibleRect{};               // +0xFC
	int CellIterator_NextX = 0;                  // +0x10C
	int CellIterator_NextY = 0;                  // +0x110
	int CellIterator_CurrentY = 0;               // +0x114  YRpp's name; the code uses it as the number of cells left on the current diagonal
	CellClass ** CellIterator_NextCell = nullptr; // +0x118  points into Cells.Items
	int ZoneIterator_X = 0;                      // +0x11C
	int ZoneIterator_Y = 0;                      // +0x120
	// The smallest and largest cell coordinates of the map (YRpp: "the
	// minimum and maximum cell struct values"). Right (+0x12C) and Bottom
	// (+0x130) are the two values AircraftTrackerClass divides by 20 for
	// its 20 x 20 grid (0x412AC0, 0x412B40 read 0x87F914 and 0x87F918);
	// YRpp's MaxWidth and MaxHeight are other fields (+0x14C, +0x150, not
	// declared: nothing converted reads them).
	LTRBStruct MapCoordBounds{};                 // +0x124
	// The map's cells (YRpp: Cells), indexed y * 512 + x. CellItems and
	// CellCapacity are its Items and Capacity, kept as references for the
	// code and the tests written before the vector was declared.
	VectorClass<CellClass *> Cells;              // +0x138
	CellClass **& CellItems = Cells.Items;       // +0x13C
	int & CellCapacity = Cells.Capacity;         // +0x140
	int MaxNumCells = 0;                         // +0x154  how many entries AllocateCells makes
	unsigned char Redraws = 0;                   // +0x1158 YRpp declares BOOL; the executable counts it up a byte at a time
	// +0x115C: DynamicVectorClass<CellStruct>, the cells that have a tag
	// attached. It is declared as the static CellClass::TaggedCells (the
	// address 0x880944 is Instance + 0x115C); the functions here use that.

	// Asks for the screen to be redrawn: the tactical view is flagged as
	// redrawing (when it exists); a non-zero `mode` is recorded as the
	// redraw mode unless it is already 2, and one more redraw counted.
	void RedrawSidebar(int mode);

	// (?) The shroud code's own copy of Unsorted::LevelHeight (0xAC13C8):
	// the static initializer at 0x5617E0 computes it by the same formula
	// (104). Named after that variable.
	static int LevelHeight; // 0xABDE88

	// The one map. In the game this object is the most derived of the
	// GScreen/Display/Radar/... hierarchy; here it is DisplayClass::Instance
	// (display/displayclass.h, which defines the reference) seen as its
	// MapClass part.
	static MapClass & Instance; // 0x87F7E8

	// Returned for positions off the map; its MapCoords are set to the
	// position asked for.
	static CellClass InvalidCell; // 0xABDC50

	// Slot 22 of the map object's vtable (0x565AA0; a plain member here):
	// the Cells vector is made anew in place (what it held is not freed),
	// given room for MaxNumCells entries (slot 2), and every entry is
	// cleared.
	void AllocateCells();

	// The cell at a map position, or InvalidCell.
	CellClass * GetCellAt(CellStruct const & cell) const;

	// The cell under a lepton position (X and Y of a CoordStruct), or
	// InvalidCell. YRpp's name; it is GetCellAt for coordinates.
	CellClass * GetTargetCell(Point2D const & leptons) const;

	// Walks every cell of the map diagonal by diagonal: Reset, then Next
	// until the map is exhausted.
	void CellIteratorReset();
	CellClass * CellIteratorNext();

	// The ground height in leptons under a lepton position: the floor
	// height (CellClass::GetFloorHeight) of the cell under it, InvalidCell's
	// (its level) off the map. Looks the cell up on the global map, not
	// `this`.
	int GetZPos(CoordStruct const & coords) const;

	// Whether the position lies inside the playable area (VisibleRect).
	// With `checkLevel` the cell's height raises it on the map's far edge.
	bool IsWithinUsableArea(CellStruct const & cell, bool checkLevel) const;

	// The same test on a cell object (its own coordinates and level).
	bool IsWithinUsableArea(CellClass const * cell, bool checkLevel) const;

	// The same test on a lepton position, with the level check.
	bool IsWithinUsableArea(CoordStruct const & coords) const;

	// Whether all four corner cells of a cell rectangle (X, Y, Width,
	// Height in cells) are within the usable area. YRpp's name.
	bool InLocalRadar(RectangleStruct const * cells, bool checkLevel) const;

	// Always false in this build (the fog of war is compiled out).
	bool IsLocationFogged(CoordStruct const & coords) const;

	// Whether the position lies inside the map's diamond.
	bool CoordinatesLegal(CellStruct const & cell) const;

	// The house's threat estimate for the 4x4 block the cell lies in (its
	// map coordinates; InvalidCell's for a position off the map).
	unsigned GetThreatPosed(CellStruct const & cell, HouseClass * house) const;

	// (?) The flat index into HouseClass::ThreatPosedEstimates of the 4x4
	// block a cell lies in (row + 1, column + 1 of the 130-wide array); a
	// free function of this file in the executable. Named by behavior.
	static int GetThreatPosedIndex(CellStruct const & cell);

	// Whether the cell under a position is still shrouded for the player:
	// the cell is moved up the map by half the position's height in
	// levels (one more, and its south-eastern neighbour is tested too,
	// when the height is an odd number of levels); shrouded unless the
	// cell is Mapped.
	bool IsLocationShrouded(CoordStruct const & coords) const;

	// (?) CoordinatesLegal for a lepton position (the cell under it).
	bool CoordinatesLegal(CoordStruct const & coords) const;

	// (?) The index of a cell in the per-cell level/passability array:
	// (MapRect.Width + 1 + MapRect.Height) * y + x. GetLevelAndPassability-
	// Index clamps it to 0 .. ValidMapCellCount - 1. Named by behavior
	// after YRpp's LevelAndPassability.
	int GetLevelAndPassabilityIndexUnchecked(CellStruct const & cell) const;
	int GetLevelAndPassabilityIndex(CellStruct const & cell) const;

	// (?) The index of the first zone connection from `start` on that has
	// no cell yet and whose straight segment (same X or same Y at both
	// ends) covers `cell` along it within `tolerance` across it; -1 when
	// none. Named by behavior.
	int FindZoneConnection(CellStruct const & cell, int tolerance, int start) const;

	// (?) The cell a position in the visible area's diamond coordinates
	// (column, row relative to VisibleRect) stands for. Named by behavior.
	Point2D * GetCellFromVisibleCoords(Point2D * result, Point2D const * visible) const;

	// (?) Whether a cell object exists at the position (no bounds check in
	// the original; here a position off the 512 x 512 layout answers
	// false).
	bool IsCellAllocated(CellStruct const & cell) const;

	// (?) Starts the zone iterator at the top of the visible area.
	void ZoneIteratorReset();

	// Puts an object into / takes it out of every cell of its foundation
	// (ObjectClass::GetFoundationData without the bib, at most 32 entries)
	// laid at `cell`: CellClass::AddContent / RemoveContent with the
	// object's OnBridge flag, then CellClass::RecalcAttributes(-1), for
	// each foundation cell that exists. Nothing happens for a null object,
	// a type without AllowCellContent or an object outside the ground
	// layer. A building of a CanHideThings type also counts itself in (out
	// of) CellClass::OccupyHeightsCoveringMe of the cells its height hides:
	// OccupyHeight - 1 cells (at least one) up the screen from each
	// foundation cell, each cell once, and the type's RemoveOccupy /
	// AddOccupy cells (see the functions for the asymmetry). YRpp types the
	// object TechnoClass *; only ObjectClass members are read and
	// TerrainClass::Mark passes a terrain object, so it is an ObjectClass
	// here.
	//
	// MERGE: the lower range's members these two use are reached through
	// `requires` checks in mapclass.cpp, so each takes effect by itself as
	// soon as its header declares it under YRpp's name: CellClass::
	// AddContent(ObjectClass *, bool) 0x47E8A0, CellClass::
	// RecalcAttributes(int) 0x47D2B0, CellClass::OccupyHeightsCoveringMe
	// (+0x100, int), BuildingTypeClass::OccupyHeight (+0xEF8, int),
	// CanHideThings (+0x1766, bool), RemoveOccupy (+0x1624, Point2D[8]),
	// AddOccupy (+0x1664, Point2D[8]). Until then that step is skipped.
	void AddContentAt(CellStruct const * cell, ObjectClass * object);
	void RemoveContentAt(CellStruct const * cell, ObjectClass * object);

	// The zone number, for units moving by `movementZone`, of the zone a
	// cell lies in: MovementZones[movementZone] at the cell's
	// ZoneArrayIndex (the cell's entry of LevelAndPassability, its index
	// clamped as in GetLevelAndPassabilityIndex). With `isBridge` and a
	// bridge-head cell, the zone is that of one end of the bridge's zone
	// connection (FindZoneConnection, tolerance 1) instead: the From end,
	// or the To end when the connection's unknown_bool_08 is clear and the
	// first cell past the bridge head (walking east for an east-west
	// connection, south otherwise) is a bridge tile whose land is not
	// rock; -1 when no connection covers the cell. The cells are looked up
	// on the global map, the tables on `this`.
	int GetMovementZoneType(CellStruct const & cell, MovementZone movementZone, bool isBridge) const;

	// (?) Whether something moving by `movementZone` can get from the
	// cell `from` to the cell `to`: both lie in the same zone
	// (GetMovementZoneType, each with its own bridge flag). No zone (-1)
	// always can. So can a start outside the usable area but on the map
	// (IsWithinUsableArea / the CoordinatesLegal test, both on the global
	// map), and, with `mayLeave`, a way from inside the usable area to a
	// cell outside it but on the map. Named by behavior.
	bool AreCellsInSameZone(CellStruct const * from, CellStruct const * to, int movementZone,
		bool fromOnBridge, bool toOnBridge, bool mayLeave) const;

	// A position `distance` leptons from `coords` in a random direction
	// (one of 256, from the scenario's random numbers), at the same
	// height; `coords` itself when that falls outside the 512 x 512 cell
	// grid. With `center` the result is moved to the middle of its cell.
	static CoordStruct * GetRandomCoordsNear(CoordStruct & result, CoordStruct const & coords, int distance,
		bool center);

	// Looks at `cell` and the six cells below it on the screen (one more in
	// X and in Y each step, 16-bit sums): step k (0 to 6) counts when the
	// Level of its cell is 2k - 1 to 2k + 1, ground tall enough to be drawn
	// over `cell`. For each that counts, the radar is refreshed there when
	// `refreshRadar` (named by behavior) and the techno nearest the cell's
	// corner hears DiscoveredBy(house). A step off the map looks at
	// InvalidCell, which gets the step's coordinates. The map object itself
	// is not read: the cells and the radar are MapClass::Instance's.
	void RevealCheck(CellClass * cell, HouseClass * house, bool refreshRadar);

	// Uncovers the cells within `radius` cells (at most 10) of `coords`
	// for `house`, walking Unsorted::CellSpreadTable. The centre is not
	// the cell under `coords` but the one drawn there: raised ground
	// moves it down the screen by one cell for every 30 pixels of rise.
	// Parameters after the house (YRpp gives them no names but the fifth,
	// "RevealByHeight", which the function never reads):
	//   outerRingsOnly (?)  with [General] RevealByHeight off and a radius
	//                       above 2, only the cells of the outer three
	//                       rings are visited (a revealer that moved);
	//   fogOnly (?)         lift the fog (MapCellFoggedness) from mapped
	//                       cells instead of the shroud (RevealFogShroud);
	//   heightCheck (?)     with [General] RevealByHeight on, a cell is
	//                       skipped when the ground one step toward the
	//                       centre is more than three levels above
	//                       `coords`;
	//   increase            handed to RevealFogShroud.
	// Nothing happens unless the centre is on the map, the radius is not
	// 0, and the house is the player at this computer or reveals for it:
	// one whose RadarVisibleTo lists the player, or an ally of the player
	// when [General] AllyReveal is on (the calls then name the player).
	// Without a house only a game without a player reveals.
	void RevealArea2(CoordStruct const * coords, int radius, HouseClass * house, bool outerRingsOnly,
		bool unused, bool fogOnly, bool heightCheck, bool increase);

	// Recomputes the shroud picture (TacticalClass::GetOcclusion without
	// fog) of the cells around `coords` and notes each cell whose picture
	// changed as visible (CellClass::Visibility, VisibilityChanged,
	// TacticalClass::RegisterCellAsVisible). The centre is the cell drawn
	// at `coords`, as in RevealArea2. `radius` is clamped to 3..11; the
	// cells are the entries of Unsorted::CellSpreadTable up to that
	// spread, without the first NumCells[inner - 1] of them when `inner`
	// (YRpp calls it Height) is above 0 (at most 8; negative reads as 0).
	// Nothing happens with `skipReveal`. The cells come from this map; a
	// position off it is InvalidCell.
	void RevealArea3(CoordStruct const * coords, int inner, int radius, bool skipReveal);

	// Deselects every selected object (ObjectClass::CurrentObjects, each
	// through its Deselect), forgets the last selection command and
	// deselects the beacons. Static as in YRpp.
	static void UnselectAll();

	// The explosion a hit of `damage` by `warhead` shows at `coords`, on
	// ground of kind `land`; null for no damage, no warhead or an empty
	// list. In order:
	//  - a Conventional warhead on water, where the cell is no bridge head
	//    and `coords` is less than two levels above the floor: the splash
	//    of RulesClass::SplashList, one step per 35 points of damage up to
	//    the last entry;
	//  - RulesClass::LightningWarhead: RulesClass::WeatherConBoltExplosion;
	//  - an EMEffect warhead: a random entry of its AnimList (the scenario's
	//    generator);
	//  - any other: the AnimList entry one step per 25 points of damage, up
	//    to the last.
	// A __fastcall free function in the executable (damage in ECX, warhead
	// in EDX); static as in YRpp.
	static AnimTypeClass * SelectDamageAnimation(int damage, WarheadTypeClass * warhead, LandType land, CoordStruct const & coords);

	// (?) Whether the cell at `cell` (InvalidCell off the map) has been
	// mapped for the player: bit 3 of its AltFlags (AltCellFlag::Mapped).
	// Slot 3 of the map hierarchy's vtable in the executable (one body for
	// every class); a plain member here. Named by behavior.
	bool IsCellMapped(CellStruct cell) const;

	// (?) Whether every cell of the block `width` by `height` cells whose
	// corner is `origin` (16-bit sums; InvalidCell off the map) can be
	// entered by something moving as `speedType`: CellClass::IsClearToMove
	// with nothing ignored and the zone, movement zone, level and bridge
	// flag given; with `noOverlay` a cell with an overlay fails at once.
	// An empty block answers true. The cells are the global map's. Named
	// by behavior.
	bool IsBlockClearToMove(CellStruct const * origin, int width, int height, int speedType, int zone,
		MovementZone movementZone, int level, bool isBridge, bool noOverlay) const;

	// The combat light of a hit: a new spotlight (SpotlightClass) at
	// `coords` whose DisableFlags take `disableFlags` (YRpp SpotlightFlags).
	// Only when the detail level (GameOptionsClass::DetailLevel) is not 0
	// and the frame rate holds (FPSCounter::CurrentFrameRate at least
	// Detail::GetMinFrameRate()), or any of the low four bits of
	// `disableFlags` is set; and only with `force` or for a warhead that
	// is Bright. Its size: a warhead with a CombatLightSize above 0 gives
	// 63 times that size (the size capped at 1), truncated; otherwise a
	// quarter of the damage (damage * 64 / 256, an arithmetic shift),
	// kept within 21..63. A __fastcall free function in the executable
	// (damage in ECX, warhead in EDX); static as in YRpp. The original
	// reads a null warhead's CombatLightSize when forced; here that
	// warhead has none.
	static void FlashbangWarheadAt(int damage, WarheadTypeClass const * warhead, CoordStruct coords, bool force,
		unsigned disableFlags);

	// The next selectable object after `current` in the ground, air and
	// top layers (in that order), wrapping to the first one; the first one
	// for a null `current`; null when nothing can be selected. Only
	// technos count: an object must answer IsSelectable and, as a techno,
	// CanBeSelectedNow.
	ObjectClass * NextObject(ObjectClass * current) const;

	// The first active firestorm wall section not owned by `house` on the
	// straight line from `start` to `end` (the cell of `end` itself is not
	// looked at): the centre of its cell for a line along a row or column
	// of cells, otherwise the point where the line enters the cell (on a
	// cell boundary; see the function for which). Height 0. The zero
	// position when there is none or both ends are the same.
	CoordStruct * FindFirstFirestorm(CoordStruct * result, CoordStruct const & start, CoordStruct const & end,
		HouseClass const * house) const;

	// The damage `damage` does through `warhead` to armor `armor` (an index
	// into the warhead's Verses) `distance` leptons from the blast: 0 for no
	// damage, no warhead or an inert scenario (ScenarioFlag::Inert); a
	// negative damage (healing) is returned whole within 8 leptons and is 0
	// from there on. Else the damage falls off linearly from the full value
	// at the centre to PercentAtMax of it at CellSpread cells (256 leptons
	// each), is clamped at 0, multiplied by the armor's Verses and capped at
	// RulesClass::MaxDamage, every step with the x87's truncation. Beyond
	// the spread the line keeps falling (down to the clamp). The cap is
	// applied when the upper range's header declares MaxDamage (MERGE).
	static int GetTotalDamage(int damage, WarheadTypeClass const * warhead, int armor, int distance);

	// Whether every cell of the rectangle `cells` (in cells) can take a new
	// building of house `houseIndex`: no terrain object, not a base-spacing
	// cell of that house (no house for -1; the index is taken modulo 32),
	// no overlay, passable (Passability 0), flat, no building; and the
	// rectangle's four corners are usable map (InLocalRadar with the level
	// check). The cells are looked up on the global map.
	bool IsAreaFree(RectangleStruct const * cells, int houseIndex) const;

	// Whether `visitor` may walk on at `cell` (YRpp: false when it should
	// wait for a gate to open). Each gate building on the cell other than
	// the visitor is asked: one of a house allied with the visitor is told
	// to open (BuildingClass::MakeTraversable) and its answer returned; one
	// that is open already answers true; a closed gate of anybody else is
	// passed over. True when no gate decides.
	bool MakeTraversable(ObjectClass const * visitor, CellStruct const & cell) const;

	// The tags that listen to the whole map (a tag whose type's flags have
	// bit 4 is listed). The generated vector at 0x8B41A8, under a name
	// chosen by behavior.
	static DynamicVectorClass<TagClass *> & MapTags; // 0x8B41A8

	// (?) Where the walk over MapTags (0x4D85D0) stands; the tag destructor
	// pulls it back as it does LogicClass::LogicTagIndex. Named by behavior.
	static int MapTagIndex; // 0xA83DBC

	// MapClass vtable slot 25 (YRpp's name; this model has no virtuals in
	// the map classes): a tag that is going away is taken off every cell
	// that has it and out of MapTags. Any other kind of object changes
	// nothing. `removed` is not read.
	void PointerGotInvalid(AbstractClass * object, bool removed);
};

// Size of the per-cell "surface" array the path finder keeps for the map
// in MapClass::Instance (YRpp: PriorityQueueClassNode::SurfaceDataCount).
int SurfaceDataCount();

// Index of a cell in that array (YRpp: PriorityQueueClassNode::ToSurfaceIndex).
int ToSurfaceIndex(CellStruct const & cell);
