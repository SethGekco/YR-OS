#pragma once

#include "abstract/abstractclass.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class BuildingClass;
class BuildingTypeClass;
class FoggedObjectClass;
class LightConvertClass;
class RadSiteClass;
class FootClass;
class HouseClass;
class ObjectClass;
class PixelFXClass;
class TagClass;
class TiberiumClass;
class TubeClass;
enum class MovementZone : int;

// Ground kinds (YRpp LandType), in the order of the executable's name table
// at 0x81DA28 ("Clear", "Road", ...); None is what a name lookup fails with.
enum class LandType : int
{
	None = -1,
	Clear = 0,
	Road = 1,
	Water = 2,
	Rock = 3,
	Wall = 4,
	Tiberium = 5,
	Beach = 6,
	Rough = 7,
	Ice = 8,
	Railroad = 9,
	Tunnel = 10,
	Weeds = 11,
};

// The eight neighbours of a cell (YRpp FacingType), clockwise from north.
enum class FacingType : char
{
	North = 0,
	NorthEast = 1,
	East = 2,
	SouthEast = 3,
	South = 4,
	SouthWest = 5,
	West = 6,
	NorthWest = 7,
	Count = 8,
	None = -1,
};

// Bits of CellClass::Flags (YRpp CellFlags); only those the converted
// functions touch are listed.
enum class CellFlag : unsigned int
{
	CenterRevealed = 0x1, // YRpp's name: no fog covers any part of the cell
	EdgeRevealed = 0x2,   // YRpp's name: the cell has been uncovered at least once
	Explored = 0x8,
	FlagPresent = 0x10,   // YRpp's name: a house's flag stands here
	FlagToShroud = 0x20,
	IsPlot = 0x40,        // YRpp's name; cleared whenever the cell is revealed
	BridgeOwner = 0x80, // YRpp's name ("where the repair hut should be put")
	BridgeHead = 0x100,
	Unknown_200 = 0x200, // YRpp's name; FootClass slot 108 (0x4D9C60) asks it of a bridge head
	BridgeBody = 0x400,
	BridgeDir = 0x800, // YRpp's name: the bridge runs the other way (the path finder's side cells, 0x7E3730 rather than 0x7E3710)
	Veinhole = 0x8000, // YRpp's name: reached by a veinhole monster's flood (VeinholeMonsterClass::RecalculateCellVector)
	DrawDarkenIfInAir = 0x10000, // YRpp's name
	AnimAttached = 0x20000,      // YRpp's name: the tile's animation has been made
	Tube = 0x40000, // YRpp's name; what the path finder toggles on the cells others plan to cross (AStarClass::MarkPlannedPaths)
	EMPPresent = 0x80000, // YRpp's name; cleared over a pulse's circle when an EMPulseClass goes
	Fogged = 0x400000,
};

// Bits of CellClass::AltFlags (YRpp AltCellFlags).
enum class AltCellFlag : unsigned int
{
	ContainsBuilding = 0x2,
	Unknown_4 = 0x4, // YRpp's name: the cells of DisplayClass's foundation copy
	Mapped = 0x8,
	NoFog = 0x10,
};

namespace Unsorted {

// The cell offset of each FacingType (YRpp Unsorted::AdjacentCell), filled by
// the static initializer at 0x49F2F0 into the table at 0x89F688.
extern CellStruct const AdjacentCell[8];

// The same in leptons (YRpp Unsorted::AdjacentCoord, Point2D[8]), filled by
// the static initializer at 0x49F3A0 into the table at 0x89F6D8; the
// generated src/game/initialvalues.h lists the words one by one.
extern Point2D const AdjacentCoord[8];

} // namespace Unsorted

// (?) `cell` moved one step toward `direction` (only its low three bits
// count): AdjacentCell added word by word. Stores and answers `result`
// (in ECX; `cell` in EDX, `direction` on the stack). Named by behavior.
CellStruct * Adjacent_Cell(CellStruct * result, CellStruct const * cell, int direction);

// One map cell. Only the fields the converted functions touch are declared
// (names and original offsets from YRpp CellClass.h; the AbstractClass base
// takes the first 0x24 bytes). A member's default here is the value the
// executable's constructor gives it; the members without one get theirs in
// the constructor's list.
class CellClass : public AbstractClass
{
public:
	// The starting values of every cell (see the definition): no tile
	// (0xFFFF), no overlay, smudge, wall or infantry owner (-1), shrouded
	// and fogged (-2), one shroud count, full light (0x10000 and 1000 in
	// the six colour words), and a unique id.
	CellClass();

	// Slot 8 (+0x20): deletes the fogged objects' list (and the +0xFC
	// object), forgets the first object, and lets go of the palette unless
	// the cell is at (0, 0); see the definition.
	~CellClass() override;

	// (?) What the executable's no-init constructor (0x47B360) does:
	// AbstractClass's (0x4101C0), then LightConvert (+0x34) and Passability
	// (+0x4C) cleared and the four vtable words.
	// The C++ object is made by its own constructor first.
	void ConstructNoInit();

	// Slot 11 (+0x2C).
	// gamemd 0x487E60 CellClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Cell; }

	// Slot 3 (+0x0C) of the IRTTITypeInfo interface vtable at +0x04: the
	// kind itself (11), not through WhatAmI as AbstractClass's entry does.
	// gamemd 0x487E50 CellClass::What_Am_I() const
	AbstractType OPENYR_SYSTEM_CALL What_Am_I() const override { return AbstractType::Cell; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x148).
	// gamemd 0x487E70 CellClass::Size() const
	int Size() const override { return 0x148; }

	// Slot 5 (+0x14), IPersistStream::Load: AbstractClass's part
	// (Internal_Load: the saved address, then the image through
	// Unpack_Image), answered as it is when it fails. Then, as the no-init
	// constructor leaves it, LightConvert and Passability 0. A cell that
	// had fogged objects (FoggedObjects not 0 in the image) gets a new
	// empty list (growth 10) and reads their count (a failed read answers
	// its error) and each saved pointer, added as the list takes it and
	// handed to the swizzle manager; a failed pointer read answers 0 at
	// once (quirk kept: the rest below is skipped). PixelFX 0; the map's
	// cell at MapCoords is deleted (slot 8) and replaced by this one; the
	// bridge owner cell, +0x30, the tag, the jumpjet, both object lists,
	// the radiation site and the rubble handed to the swizzle manager;
	// overlay 0xB3 or 0xF2 becomes none (-1, OverlayData 0). Answers 0.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// The save image (AbstractClass::Pack_Image): AbstractClass's part,
	// then every field above at its offset (pointers as their four-byte
	// ids, RadLevel as its eight bytes); +0x144 is padding.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 6 (+0x18), IPersistStream::Save: AbstractClass's part
	// (Internal_Save), then, with fogged objects, their count and each
	// one's pointer (four bytes, the saved address); a failed count write
	// answers its error, a failed pointer write ends the list early but
	// still answers 0.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 18 (+0x48): the centre of the cell on the ground. The height is
	// asked for with the whole lepton coordinates where GetCellCoords passes
	// (0x80, 0x80); GetFloorHeight looks at the low bytes only, so the two
	// agree.
	CoordStruct * GetCoords(CoordStruct * result) const override;

	// Slot 20 (+0x50): a cell is "on the floor" unless its tile is water.
	// The executable's slot is Tile_Is_NotWater (0x4867E0) itself; without
	// this override a cell asked through AbstractClass answered false
	// (AbstractClass's), and TechnoClass::InRange left out the ground's
	// height for a cell target (12-09, the match tool).
	bool IsOnFloor() const override { return Tile_Is_NotWater(); }

	// Slot 22 (+0x58): the centre of the cell, raised by the bridge height
	// (Unsorted::BridgeHeight) when the cell is a bridge head.
	CoordStruct * GetCenterCoords(CoordStruct * result) const override;

	CellStruct MapCoords{};                     // +0x24
	DynamicVectorClass<FoggedObjectClass *> * FoggedObjects = nullptr; // +0x28  what the fog hides here; null until something is
	CellClass * BridgeOwnerCell = nullptr;      // +0x2C
	AbstractClass * unknown_30 = nullptr;       // +0x30  YRpp: unknown_30; some object the cell points at (PointerGotInvalid clears it)
	LightConvertClass * LightConvert = nullptr; // +0x34  the palette-under-light the cell is drawn through
	int IsoTileTypeIndex;                       // +0x38  0xFFFF for none
	TagClass * AttachedTag = nullptr;           // +0x3C
	BuildingTypeClass * Rubble = nullptr;       // +0x40  the building type whose rubble lies here (YRpp: Rubble)
	int OverlayTypeIndex = -1;                  // +0x44  -1 for none
	int SmudgeTypeIndex = -1;                   // +0x48  the smudge type lying here (SmudgeTypeClass ArrayIndex), -1 for none
	int Passability = 0;                        // +0x4C  YRpp PassabilityType: 0 passable .. 6 impassable
	int WallOwnerIndex = -1;                    // +0x50  the house owning the wall here (ArrayIndex)
	int InfantryOwnerIndex = -1;                // +0x54  the house of the infantry here; -1 when none occupies the three outer positions
	int AltInfantryOwnerIndex = -1;             // +0x58  the same on the bridge
	int VisibleFrame;                           // +0x5C  (?) YRpp: unknown_5C; the frame TacticalClass::RegisterCellAsVisible last looked at the cell
	int unknown_60 = -1;                        // +0x60  YRpp's name
	int RedrawFrame = -1;                       // +0x64  YRpp's name
	RectangleStruct InViewportRect{0, 0, 0, 0}; // +0x68  YRpp's name
	unsigned CloakedByHouses = 0;               // +0x78  one bit per house ArrayIndex: under that house's cloak generator
	unsigned short SensorsOfHouses[0x18] = {};  // +0x7C  one counter per house (24 slots)
	unsigned short DisguiseSensorsOfHouses[0x18] = {}; // +0xAC  the same for disguise detectors
	unsigned BaseSpacerOfHouses = 0;            // +0xDC  one bit per house ArrayIndex: a base-spacing cell of that house
	FootClass * Jumpjet = nullptr;              // +0xE0  the jumpjet occupying this cell
	ObjectClass * FirstObject = nullptr;        // +0xE4  head of the objects standing here (ObjectClass::NextObject links them)
	ObjectClass * AltObject = nullptr;          // +0xE8  the same for the objects on the bridge over this cell
	LandType Land = LandType::Clear;            // +0xEC  YRpp: LandType
	double RadLevel = 0.0;                      // +0xF0
	RadSiteClass * RadSite = nullptr;           // +0xF8
	PixelFXClass * PixelFX = nullptr;           // +0xFC  YRpp's name; TacticalClass::DrawPixelEffects makes it, the destructor deletes it (the constructor and the loading code clear it)
	int OccupyHeightsCoveringMe = 0;            // +0x100 buildings up the screen tall enough to hide what stands here (MapClass::AddContentAt counts them)
	unsigned Intensity;                         // +0x104 YRpp's name; the tint scale as 16.16 (InitLightConvert)
	unsigned short Ambient = 0;                 // +0x108 YRpp's name; the light sources' share
	unsigned short Intensity_Normal;            // +0x10A YRpp's name; a brightness of the cell's lighting
	unsigned short Intensity_Terrain;           // +0x10C YRpp's name
	unsigned short Color1_Blue;                 // +0x10E YRpp's name; the brightness four levels up, scaled
	unsigned short Color2_Red;                  // +0x110 YRpp's names: the light's colour
	unsigned short Color2_Green;                // +0x112
	unsigned short Color2_Blue;                 // +0x114
	short TubeIndex = -1;                       // +0x116
	char unknown_118 = -1;                      // +0x118 YRpp's name
	bool IsIceGrowthAllowed = false;            // +0x119 YRpp's name
	char SubTileIndex = 0;                      // +0x11A  YRpp Height: the cell's number within its tile (the tile's cell it shows)
	char Level = 0;                             // +0x11B
	unsigned char SlopeIndex = 0;               // +0x11C  0 flat, 1..20 the ramp kind (see GetFloorHeight)
	char unknown_11D = 0;                       // +0x11D  YRpp's name; (?) how many 15-pixel steps the tile's picture is taller than 30 pixels (RecalcAttributes)
	unsigned char OverlayData = 0;              // +0x11E  the overlay's frame: for ore, how much lies here less one; for a wall, the damage stage in the high four bits and the joins in the low four
	unsigned char SmudgeData = 0;               // +0x11F  which cell of the smudge type's picture lies here
	char Visibility;                            // +0x120  the shroud picture: -2 covered completely, -1 clear, else the edge frame (TacticalClass::GetOcclusion without fog)
	char Foggedness;                            // +0x121  the same for the fog
	unsigned char BlockedNeighbours = 0;        // +0x122  how many of the eight cells around hold a terrain object (TerrainClass::Unlimbo counts them)
	unsigned OccupationFlags = 0;               // +0x124  one bit per occupied sub-cell position; 0x80 is a building's, 0x40 an object's, 0x20 a vehicle's
	unsigned AltOccupationFlags = 0;            // +0x128  the same for what stands on the bridge over this cell
	unsigned AltFlags = 0;                      // +0x12C AltCellFlag bits
	int ShroudCounter;                          // +0x130 gap generators covering this cell; -1 when none ever did
	int GapsCoveringThisCell = 0;               // +0x134 the ceiling the counter is held to
	bool VisibilityChanged = false;             // +0x138
	int unknown_13C = 0;                        // +0x13C YRpp's name; (?) gap generators of the player's side covering this cell (TechnoClass::CreateGap)
	unsigned Flags = 0;                         // +0x140 CellFlag bits

	// The building standing on this cell, or null. The result is a
	// BuildingClass (WhatAmI() == Building); typed ObjectClass until that
	// class exists (MERGE).
	ObjectClass * GetBuilding() const;

	// The first object of the given kind standing here (on the bridge
	// with `alt`), or null; the same typed results for terrain, units,
	// infantry and aircraft (MERGE: TerrainClass, UnitClass, ...).
	ObjectClass * FindObjectOfType(AbstractType type, bool alt) const;
	ObjectClass * GetTerrain(bool alt) const;
	ObjectClass * GetUnit(bool alt) const;
	ObjectClass * GetInfantry(bool alt) const;
	ObjectClass * GetAircraft(bool alt) const;

	// The cell next to this one in a direction (MapClass::InvalidCell off
	// the map). A direction of 8 or more gives the cell itself.
	CellClass * GetNeighbourCell(FacingType facing) const;

	// The techno standing here (on the bridge with `alt`) nearest to a
	// sub-cell point, measured between the low byte of each coordinate and
	// seven times the point's; `exclude` is skipped. Null when none. The
	// result is a TechnoClass (MERGE: typed ObjectClass).
	ObjectClass * FindTechnoNearestTo(Point2D const & point, bool alt, ObjectClass const * exclude) const;

	// The tunnel tube this cell is an end of, or null.
	TubeClass * GetTunnel() const;

	// Reveals every object standing here (not those on the bridge).
	void RevealCellObjects();

	// Links `object` into the chain of this cell (the bridge's with `alt`):
	// a building goes to the end of a chain that is not empty, anything
	// else to the front (not when it already is the second link). The
	// player at this computer then discovers it (DiscoveredBy) when the
	// cell is neither shrouded nor fogged, and outside a campaign always;
	// and unless it is infantry or moving its occupation bits are set, a
	// building's at this cell's centre, anything else's under its own
	// position.
	void AddContent(ObjectClass * object, bool alt);

	// Unlinks `object` from the chain of this cell (the bridge's with
	// `alt`) and, unless it is infantry or moving, clears its occupation
	// bits: a building's at this cell's centre, anything else's under its
	// own position.
	void RemoveContent(ObjectClass * object, bool alt);

	// Asks the objects standing here (on the bridge with `alt`) to scatter
	// from `coords` (ObjectClass::Scatter, slot 93, with `ignoreMission`
	// and `ignoreDestination`). The chain is copied first, then each object
	// is asked when any one is: forced (`ignoreDestination`), a techno on
	// the cell is elite (looked for only when not forced),
	// RulesClass::PlayerScatter is set, or the object is a techno with the
	// scatter ability (TechnoClass::HasAbility(3)) or whose owner's
	// IQLevel2 reaches RulesClass::IQScatter.
	void ScatterContent(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination, bool alt);

	// Whether the objects of house `houseIndex` on this cell are drawn
	// cloaked for the player at this computer: the cell is under that
	// house's cloak and it is the player's own house or the player has no
	// sensor here. Never outside a game (no current player).
	bool DrawObjectsCloaked(int houseIndex) const;

	// Whether a wall overlay of index `overlayIndex` placed next to this
	// cell joins up with what stands here: the same overlay, or a gate or
	// wall tower building facing the right way (`facing`: 0 north, 2 east,
	// 4 south, 6 west). With -1, whether this cell holds one of the three
	// wall overlays the executable knows by index.
	bool ConnectsToOverlay(int overlayIndex, int facing) const;

	// (?) The direction a bounce off this cell's cliff turns to (named by
	// behavior; BounceClass::Update's only use): the step from the cell
	// holding `from` to this one as a direction (the table at 0x81CD4C,
	// indexed 3 dy + dx: 0 north, 2 east, 4 south, 6 west, -1 for the same
	// cell). A diagonal step looks at two side cells, compared with the
	// level of the cell holding `from` plus 2: for dx == dy the cells
	// (from.X + dx, from.Y) and (from.X, from.Y + dy); otherwise (quirk
	// kept) (from.X + dy, from.Y) and (from.X, from.Y + dx). Only the first
	// that high turns the direction back one ((d - 1) & 7), only the second
	// forward one (d + 1, not wrapped), both or neither leave it. A step of
	// more than a cell indexes past the table into the data next to it, as
	// in the executable (FIX CellCliffDirectionBound: -1).
	int GetCliffDirection(CoordStruct const * from) const;

	// The cell's level as the projectile code compares it: Level, and four
	// more (a bridge's height in levels) when flag 0x80 is set. YRpp's
	// inline GetLevel tests BridgeHead (0x100) instead; this is the
	// executable's function, which tests 0x80 (YRpp BridgeOwner).
	// gamemd 0x487D50 CellClass::GetLevel() const (?)
	int GetLevel() const { return static_cast<signed char>(Level) + static_cast<int>((static_cast<unsigned>(Flags) >> 7) & 1) * 4; }

	// Whether the given house has a sensor covering this cell (?).
	bool IsSensedByHouse(int houseIndex) const;

	// The ground height in leptons under a point of this cell (only the
	// low byte of each coordinate, the position within the cell, counts):
	// Level * LevelHeight, plus the ramp's rise at that point for a sloped
	// cell (SlopeIndex 1..20), clamped to the ramp's range. Converted from
	// the disassembly; the pseudocode shows only the slope table's lazy
	// initialization.
	int GetFloorHeight(Point2D const & position) const;

	// (?) The height of what stands here: the floor at the cell's centre
	// plus, in a running game, the height (slot 31's Z) of the type of the
	// first building listed here; else 85 more when a techno stands here
	// (FindTechnoNearestTo the corner, off the bridge). Named by behavior.
	int GetContentTopHeight() const;

	// (?) Whether sub-cell spot `spot` is free: false for spots 0 and 1;
	// else its bit (1 << spot, as a byte) clear in OccupationFlags, or in
	// AltOccupationFlags with `alt`. Named by behavior.
	bool IsSpotFree(int spot, bool alt) const;

	// The per-house marks (YRpp's inline helpers; the executable has them
	// out of line): the cloak-generator bit of house `index` set and
	// cleared (the shift count is the index's low five bits), and the two
	// counters of that house's sensor arrays and disguise detectors
	// covering the cell, one up and one down.
	//
	// The counters are 24 words each and the index is not checked, so an
	// index of 24 or more counts in whatever follows (the sensors' in the
	// disguise counters, those in the fields after them), as in the
	// executable; FIX CellSensorsAddBound and its kin in the bodies do
	// nothing for such an index.
	// Whether the house with ArrayIndex `index` has a cloak generator over
	// the cell: its bit (five bits of the index) in CloakedByHouses.
	// YRpp's inline helper of that name.
	bool CloakGen_InclHouse(unsigned index) const;
	void CloakGen_AddHouse(unsigned index);
	void CloakGen_RemHouse(unsigned index);
	void Sensors_AddOfHouse(unsigned index);
	void Sensors_RemOfHouse(unsigned index);
	void DisguiseSensors_AddOfHouse(unsigned index);
	void DisguiseSensors_RemOfHouse(unsigned index);

	// (?) Whether something may dig through the ground here: yes for a
	// cell outside the usable map; otherwise not on a tile whose set
	// forbids it (AllowBurrowing; a tile index outside the array is not
	// asked), not on a ramp, not under a bridge head or bridge body, and,
	// during a game, not where a building or a terrain object stands on
	// the ground chain. Named by behavior.
	bool CanBurrowHere() const;

	// The object a click or a shot at `coords` means on this cell: the
	// first aircraft standing here, else the nearest techno to the point
	// (on the bridge with `alt`), else the first terrain object, else
	// null. The aircraft and terrain searches look at the ground chain
	// whatever `alt` says, and only during a game.
	ObjectClass * GetSomeObject(CoordStruct const & coords, bool alt) const;

	// The centre of the cell on the ground: the floor height in the middle
	// of the cell (ramps counted).
	CoordStruct * GetCellCoords(CoordStruct * result) const;

	// (?) Each unit, infantry and aircraft standing here (FirstObject's
	// chain, slot 11) told that what senses its cell changed (slot 264,
	// TechnoClass::Sensed). No caller in the executable. Named by
	// behavior.
	void SenseTechnosHere();

	// (?) During a game (Game::IsActive) the first building standing here
	// (FirstObject's chain, slot 11) when its type is a Gate; null
	// otherwise. No caller in the executable. Named by behavior.
	BuildingClass * GetGate() const;

	// (?) Whether the cell is a bridge head (Flags bit 0x100). No caller in
	// the executable (TeleportLocomotionClass::Clear_Landing names its
	// address). Named by behavior.
	bool IsBridgeHead() const;

	// (?) One more use counted on `convert` (RefCount), as the lighting
	// code does in line; ECX is not read. No caller in the executable.
	// Named by behavior.
	static void ReferenceLightConvert(LightConvertClass * convert);

	// (?) One use less counted on `convert` (RefCount), only during a game
	// (Game::IsActive); ECX is not read. No caller in the executable.
	// Named by behavior.
	static void DereferenceLightConvert(LightConvertClass * convert);

	// (?) The objects standing here (FirstObject's chain; the first ten
	// gathered first, the rest not visited) each put on the ground (slot
	// 115, height 0); a unit's or an aircraft's locomotor (+0x674) is then
	// handed the cell's ramp (SlopeIndex, ILocomotion slot 31,
	// Force_New_Slope). A missing locomotor raises E_POINTER (0x7DC720);
	// FIX CellReslopeNoLocomotor skips that object. No caller in the
	// executable. Named by behavior.
	void ReslopeObjects();

	// (?) The cell's picture on the screen: 60 wide, with its left edge 30
	// left of the cell centre's client position, its top at that
	// position's Y plus the view's top (DSurface::ViewBounds.Y) less 15
	// per level; 30 high, grown upward by the rise of the tile's extra
	// picture when the cell of the tile file has one. A cell without a
	// tile (index 0xFFFF) or with one out of range has the plain 60 by 30.
	// Named by behavior.
	RectangleStruct * GetTileRect(RectangleStruct * result) const;

	// (?) Where the cell's overlay is drawn from the cell's client
	// position: OverlayClass::GetDrawOffset for the overlay, 30 right, and
	// down by the view's top (DSurface::ViewBounds.Y) less 15 per level;
	// overlay 0xEF is drawn 15 higher, an overlay on a bridge owner cell 16
	// higher and, with a frame of 9 to 17, another 15. The callers ask
	// only with an overlay (the index is not checked). Named by behavior.
	Point2D * GetOverlayDrawOffset(Point2D * result) const;

	// The overlay's shadow at `location` (the cell's client position)
	// within `bounds` on DSurface::Temp, through the cell's light: the
	// shadow frames are the second half of the shape (a crate's is the
	// first of them); rubble draws its damaged look's frame. See the
	// definition.
	void DrawOverlayShadow(Point2D const & location, RectangleStruct const & bounds);

	// The overlay itself at `location` within `bounds` on DSurface::Temp.
	// Overlays 0xA7 and 0xB2 are not drawn. A bridge owner cell's piece is
	// drawn at most once a frame for the same bounds; ore through the
	// theater palette with the ore's own picture for the cell (its slope
	// ones on a ramp, cut by the ramp's depth shape); walls in the player's
	// colours; veins (overlay 0x7E) through the theater palette; anything
	// else through the cell's light (crates frame 0, rubble its picture).
	// See the definition.
	void DrawOverlay(Point2D const & location, RectangleStruct const & bounds);

	// (?) The cell's tile on DSurface::Temp at `where` (its corner, 15 up
	// a level, moved down by the view's top) within `clip`, then its
	// smudge; nothing when `skip`. A cell without a light gets the plain
	// one first (InitLightConvert(null, 0x10000, 0, 1000, 1000, 1000)).
	// The tile is the cell's (cell SubTileIndex of it), or the clear tile
	// (ClearTile, cell 0) when it has none; its variant: for the clear
	// tile GetTileVariant's; for the cell's own tile 0 when its chain has
	// one tile, bit 13 of Flags when the tile's cell picture has flag 4
	// (GetCellFlag4), else GetTileVariant's. TilesDrawn counts one; the
	// tile is drawn when it has a picture (slot 39): DrawCell with the
	// cell's light, level and Intensity_Terrain. A smudge (SmudgeTypeIndex
	// not -1) is drawn by its type (slot 40) at the tile's point, 30 right,
	// relative to `clip`'s corner, with SmudgeData and the level in
	// leptons. The indexes are not checked. Named by behavior;
	// TacticalClass::DrawTilesIn and DrawTilesAround draw with it.
	void DrawTile(Point2D const * where, RectangleStruct const * clip, bool skip);

	// (?) The cliff shadow of the cell's tile (IsometricTileTypeClass::
	// DrawCliffShadow) when the tile (the cell's or the clear tile, as
	// DrawTile picks it) is a ShadowCaster: on DSurface::Temp at `where`
	// 15 up a level, within `clip`, depth adjust 0x3A less 15 a level. A
	// tile whose chain has more than one tile is first asked GetCellFlag4
	// of the cell (the answer dropped). Named by behavior;
	// TacticalClass::DrawTileExtrasIn calls it.
	void DrawTileExtra(Point2D const * where, RectangleStruct const * clip);

	// (?) The first tile type's cell 0 drawn as a blank tile (DrawCell's
	// blank flag) on DSurface::Temp at `where` as it is, within `clip`,
	// through the first LightConvertClass, at the cell's level and
	// Intensity_Terrain. Both first places are read unchecked, as in the
	// executable (past an empty vector); FIX CellBlankTileEmptyVectors in
	// the body draws nothing then. Named by behavior;
	// TacticalClass::ClearDirtyAreas calls it for the visible cells.
	void DrawBlankTile(Point2D const * where, RectangleStruct const * clip);

	// (?) How many tiles DrawTile has drawn (0xA83ECC; nothing else reads
	// it). Named by behavior.
	static int TilesDrawn;

	// The rectangle the cell's overlay picture covers on the screen (all
	// zero without an overlay or without a picture): ore takes the picture
	// of the ore's overlay type chosen by the cell's position (and ramp),
	// rubble the building type's rubble picture, anything else the overlay
	// type's own. YRpp's name.
	RectangleStruct * GetContainingRect(RectangleStruct * result);

	// The same for the overlay's shadow: the frame half the picture's
	// frame count further on. YRpp's name.
	RectangleStruct * ShapeRect(RectangleStruct * result);

	// Marks what the cell shows as needing a redraw: the union of the
	// tile's, the overlay's and the overlay shadow's rectangles goes to
	// the tactical view as a dirty area, and the radar is told the cell
	// changed.
	void MarkForRedraw();

	// Whether the player at this computer has the centre of this cell
	// under shroud / under fog (MapClass::IsLocationShrouded and
	// IsLocationFogged at GetCellCoords).
	bool IsShrouded() const;
	bool IsFogged() const;

	// The ore here: which TiberiumClass the overlay belongs to (-1 for
	// none), that kind's UI name (null for none; YRpp notes nobody sets
	// it), and what the ore here is worth: the kind's Value times
	// OverlayData + 1.
	int GetContainedTiberiumIndex() const;
	WideChar const * GetUIName() const;
	int GetContainedTiberiumValue() const;

	// Something of house `houseIndex` moved onto (positive `delta`) or off
	// this cell: every house that is neither that house nor allied with it
	// adjusts its threat estimate for the block of cells this one is in
	// (HouseClass::AdjustThreatPosed).
	void UpdateThreat(unsigned houseIndex, int delta);

	// Whether ore may spread onto this cell: inside the usable map, not a
	// bridge, no visible living building and no ore-spawning tree on it
	// (both looked at only during a game), ground that may be built on, no
	// overlay, flat, and a tile that allows ore. The kind of ore asked
	// about is not looked at.
	bool CanTiberiumGerminate(TiberiumClass const * tiberium) const;

	// On a cell with a wall overlay: WallOwnerIndex becomes the house of
	// the nearest building that is alive, on the map and of a country
	// with WallOwner=yes (the first of equally near ones), -1 when there
	// is none. A cell without a wall is left alone.
	void SetWallOwner();

	// Replaces the attached tag: the old one loses an instance, `tag`
	// gains one and this cell's position joins TaggedCells.
	void ReplaceTag(TagClass * tag);

	// (?) An object is going away: the cell forgets it where it is the
	// attached tag (the tag loses an instance and the cell leaves
	// TaggedCells), the bridge owner cell, the +0x30 pointer or, for a
	// fogged object, an entry of FoggedObjects. Named by behavior; slot 5
	// (Load, 0x4839F0) is a different function.
	void PointerGotInvalid(AbstractClass * pointer);

	// Where an infantry heading for `coords` may stand in this cell (on the
	// bridge with `alt`): the cell's corner (of `coords`, or of the cell's
	// own position with `useCellCoords`) plus the offset of a free
	// sub-position, at the map's height under `coords`; (0, 0, 0) when
	// there is none. With `ignoreContents` the sub-position nearest to
	// `coords` is given whatever stands there. See the definition for the
	// search order.
	CoordStruct * FindInfantrySubposition(CoordStruct * result, CoordStruct const & coords, bool ignoreContents, bool alt, bool useCellCoords);
	// The offset of each infantry sub-position from a cell's corner: the
	// centre, then the north-west, north-east, south-west and south-east
	// quarters' centres (Z 0). InfantryClass::ReadINI reads it too.
	static CoordStruct const SubpositionOffset[5]; // 0x89E9F0

	// Whether something moving as `speedType` (YRpp SpeedType; 4, Winged,
	// always may) can enter this cell: the path-finder zone must be `zone`
	// (-1: any) for `movementZone`, the level `level` (-1: any) must be the
	// ground's or the bridge's, nothing may occupy it (infantry positions
	// are not looked at with `ignoreInfantry`, vehicles and buildings not
	// with `ignoreVehicles`), a wall must be one that movement zone goes
	// through, and off a bridge the ground must not be impassable for the
	// speed type.
	bool IsClearToMove(int speedType, bool ignoreInfantry, bool ignoreVehicles, int zone, MovementZone movementZone, int level, bool isBridge) const;

	// Whether a building of `type` owned by `house` (or, with a null type,
	// anything moving as `speedType`) may be put on this cell. `speedType`
	// -1 asks about buildable ground (water for a naval type). Always yes
	// while a scenario is being set up.
	bool CanThisExistHere(int speedType, BuildingTypeClass const * type, HouseClass const * house) const;

	// (?) The placement grid's square on this cell (wave 18 lower,
	// cell/cellplacement.cpp): nothing for a cell that is neither in the
	// placed building's foundation (AltFlags ContainsBuilding) nor in its
	// copy's (Unknown_4). For the placed building (ContainsBuilding, with
	// DisplayClass's CurrentBuildingType a building type) the square is
	// legal: on a shrouded cell (MapClass::IsLocationShrouded of the cell's
	// centre at GetZPos's height) when the placement is near the base
	// (PlacementNearBase) and the type has a ToTile; elsewhere, for an
	// upgrade (PowersUpBuilding not empty), when the first aircraft here
	// (GetAircraft), else the techno nearest the corner
	// (FindTechnoNearestTo), else the terrain object (GetTerrain) is a
	// building that takes the upgrade for the player (CanTakeUpgrade);
	// for any other type when the placement is near the base and the cell
	// may hold it (CanThisExistHere with the type's SpeedType for the
	// player), except a ToTile type on a road. PlaceShape is drawn
	// at `where` plus 30 right and 1 + 15 per level up (DSurface::Temp,
	// PALETTE_PAL, within `bounds`, flags 0x20600, 0x10600 for `alpha`,
	// the depth 2 + 15 per level less, 10 more on a slope, brightness
	// 1000): frame 1 for the copy's cells, 0 for a legal square, the
	// slope index + 2 otherwise. Answers whether the square is legal. Named
	// by behavior; TacticalClass::DrawPlacement calls it for each legal cell
	// of the foundations.
	bool DrawPlacement(Point2D const * where, RectangleStruct const * bounds, bool alpha);

	// Makes `jumpjet` the occupant of this cell: true when the slot was
	// free or already its own (the jumpjet is told the cell it occupies);
	// null frees the slot, telling the old occupant it occupies no cell.
	bool TryAssignJumpjet(FootClass * jumpjet);

	// (?) The positions of every cell with a tag attached, the
	// DynamicVectorClass at 0x880944; named by behavior.
	static DynamicVectorClass<CellStruct> TaggedCells;

	// (?) Which occupation bit an infantry position in a cell takes: 0
	// within 60 leptons of the cell's centre (and in its north-western
	// quarter), 2 in the north-eastern, 3 the south-western, 4 the
	// south-eastern quarter (one more than the quarter's bits). A free
	// function of the cell file in the executable (the position in ECX);
	// named by behavior. AnimClass and InfantryClass clear that bit.
	static int OccupationBitOfPosition(CoordStruct const & coords);

	// YRpp ChainReaction: the chain reaction of tiberium at a cell (the
	// cell's MapCoords in ECX, as YRpp passes them). An empty function in
	// this executable (a bare `ret`); TerrainClass::ReceiveDamage and
	// WaveClass::DamageArea call it.
	static void ChainReaction(CellStruct const * cell);

	// Gap generator bookkeeping: one more / one less generator covers the
	// cell; Unshroud reveals it to the player. See the definitions for the
	// flags each one sets.
	void IncreaseShroudCounter();
	void ReduceShroudCounter();
	void Unshroud();

	// Destroys every fogged object listed on this cell (taking each one off
	// the lists of the other cells its foundation covers first) and then
	// the list itself.
	void ClearFoggedObjects();

	// The fog lifts here: this cell and the six cells down the screen from
	// it (one step south-east each) whose level puts them in the same
	// screen column stop being fogged and lose their fogged objects. See
	// the definition for the level test.
	void CleanFog();

	// During a game with fog of war the fog falls here: this cell and the
	// seven cells down the screen from it (one step south-east each) whose
	// level puts them in the same screen column, unless fogged already,
	// become fogged; each takes a new list of fogged objects (kept only
	// when something went into it), every building whose cells are all
	// fogged freezes into it, and every vehicle, aircraft and infantry
	// standing there is deselected (slot 84). See the definition.
	void FogCell();

	// Radiation on the cell; a decrease stops at zero.
	void RadLevel_Increase(double amount);
	void RadLevel_Decrease(double amount);

	// More than one unit of radiation.
	bool IsRadiated() const;

	// The level as an integer, capped at RulesClass::Instance->RadLevelMax.
	int GetRadLevel() const;

	// (?) Registers the cell's diamond on the screen as a dirty area: the
	// 60 x 30 pixel rectangle around the cell's centre at ground height 0,
	// raised 15 pixels per level (and 15 more), offset by the view's top on
	// the screen. Named by behavior.
	void MarkDiamondDirty() const;

	// (?) Works out Passability from the cell's overlay, ground and
	// occupants: 7 outside the map's usable area; with an overlay 1
	// (crushable), 2 (wall), 6 (its ground kind has no speed for the third
	// speed type, or a rock) and rubble ends the search with 0; then water
	// 4, beach 3, ground hardly passable to the third speed type (at most
	// 0.01) 6; then the occupants: a firestorm wall of a house whose
	// firestorm is on 6, the first terrain object 2 when it takes all
	// three sub-cell bits of the theater (the snow bits in snow) and 5
	// otherwise; else 0. A laser fence post writes 6 and the search goes
	// on, so the 6 never survives (quirk kept). Named by behavior.
	void RecalcPassability();

	// Fits the cell's tile to its four neighbours (north, east, south,
	// west) and answers whether the tile changed. Four kinds of ground
	// blend into what lies around them through a set of 16 transition
	// tiles (LAT): a cell holding the plain tile or one of its transitions
	// gets the plain tile when all four neighbours are of the kind, else
	// transition number (one bit per neighbour that is not) of the set.
	// The kinds, tried in this order on the tile as the previous step
	// left it: rough (RoughTile / ClearToRoughLat), sand (SandTile /
	// ClearToSandLat), green (GreenTile / ClearToGreenLat; shore pieces
	// and the water bridge count as green neighbours) and pavement
	// (PaveTile / ClearToPaveLat; MiscPaveTile, Medians and PavedRoads
	// count as paved neighbours). The last three are skipped when the
	// theater has no such transition set (-1); the rough step is not
	// (quirk kept). Then a ramp tile (RampBase or RampSmooth set) follows
	// SlopeIndex: slopes 1 to 4 take a RampSmooth tile chosen by which of
	// the two neighbours across the slope are flat, or else RampBase +
	// SlopeIndex - 1 (for a flat cell that is the tile before RampBase,
	// kept). A new tile whose file is not loaded is loaded.
	bool SetupLAT();

	// (?) What the ore here is worth, and its picture set to match: the
	// ore's Value times one more than the frame that the count of the
	// eight neighbours holding the same ore selects (0, 1, 3, 4, 6, 7, 8,
	// 10, 11 for none to eight, taken modulo the ore's NumFrames), which
	// becomes OverlayData. 0 without ore. Named by behavior.
	//
	// With `randomize` the overlay is first replaced by a number drawn
	// from the scenario's generator between the address of the ore's
	// first overlay type and that of its last (700 bytes apart each, as
	// in the executable): an address stored as an overlay index. Kept as
	// it is (with the host's address cut to 32 bits); no caller passes
	// true.
	int AdjustTiberium(bool randomize);

	// (?) Which of a tile's look-alike variants this cell shows, from its
	// position alone: with more than four to choose from, entry (x & 7,
	// y & 7) of an 8 x 8 table of numbers 0 to 7 that is drawn from the
	// game-wide generator on first use (each entry redrawn up to 64 times
	// to differ from its eight neighbours so far, wrapping at the table's
	// ends); otherwise entry (x & 3, y & 3) of a fixed 4 x 4 table of 0 to
	// 3. For a cell that is not the first of its tile (the byte at +0x11A,
	// the cell's index within the tile, is not 0) the position is that
	// of the tile's first cell divided by the tile's size in cells, so
	// every cell of one tile agrees; 0 when tile `tileIndex` has no file.
	// Named by behavior.
	int GetTileVariant(int tileIndex, int variants) const;

	// The 8 x 8 table of GetTileVariant (0x89E620) and whether it has
	// been drawn (0x89E7C7).
	static int VariantTable[64];
	static bool VariantTableBuilt;

	// (?) Whether the ore here may spread to a neighbour: only with the
	// scenario's TiberiumSpreads flag, on a cell holding ore (an overlay
	// that OverlayClass::GetTiberiumType knows) of which more lies than
	// half the ore's type index (OverlayData against the index of the ore
	// in TiberiumClass::Array, halved toward zero: quirk kept), on flat
	// ground, of an ore whose SpreadPercentage is at least 0.00001, and
	// with nothing standing on the cell. Named by behavior; TiberiumClass
	// 0x722AF0 and 0x7228B0 ask it.
	bool CanTiberiumSpread() const;

	// (?) The growth twin of CanTiberiumSpread: only with the scenario's
	// TiberiumGrowthEnabled, on a cell holding ore, on flat ground, with
	// less ore than the ore type's last frame shows (OverlayData below
	// NumFrames - 1) and of an ore whose GrowthPercentage is at least
	// 0.00001. Named by behavior; TiberiumClass 0x7233A0 asks it.
	bool CanTiberiumGrow() const;

	// (?) CanTiberiumGrow's checks inlined, then one more ore here
	// (IncreaseTiberium of the cell's ore, amount 1, whose answer this
	// is). Named by behavior; TiberiumClass 0x722F00 asks it.
	bool GrowTiberium();

	// (?) Plants a house's flag: without a flag here already and with the
	// cell clear to move into (IsClearToMove for speed 1, nobody ignored,
	// zone and level -1, bridges allowed), CellFlag::FlagPresent is set,
	// WallOwnerIndex holds `houseIndex` and the answer is true; false
	// otherwise. RemoveFlag's twin; HouseClass::DroppedFlag asks it with
	// the house type's index.
	bool PlaceFlag(int houseIndex);

	// (?) Whether something up the screen covers what stands here
	// (OccupyHeightsCoveringMe other than 0), except that during a game a
	// cell holding a building and covered once only (by that building)
	// is not covered. Named by behavior; 0x6F9E50 asks it.
	bool IsCoveredByBuilding() const;

	// (?) Whether a tunnel is at or near this cell: this cell; the next
	// one south-east (AdjacentCell 3) or the one after it; or that first
	// cell's neighbours south (4) and east (2). A missing cell answers
	// false (GetCellAt never answers null). Named by behavior; 0x51F800
	// asks it.
	bool IsNearTunnel() const;

	// (?) The cell's shroud and fog into the alpha buffer (ABuffer) at
	// view point `point`, inside `clip`: Visibility becomes the shroud
	// picture (TacticalClass::GetOcclusion without fog) and is drawn
	// through BlitShroud; Foggedness becomes the fog picture and, in a
	// fog-of-war scenario while the player is not defeated, is drawn
	// through BlitFog. Picture -2 draws frame 15, -1 frame 0, any other
	// its own frame. Named by behavior; TacticalClass 0x6D3660 and
	// 0x6D71E0 ask it.
	void DrawShroudAndFog(Point2D const & point, RectangleStruct const & clip);

	// (?) Frame `frame` of the shroud picture written into the alpha
	// buffer with its top left frame corner at view point `point`, inside
	// `clip`: every pixel but 0xFE replaces the buffer's word. The
	// picture is SHROUD.SHP, or FOG.SHP in a fog-of-war scenario (both
	// fetched on the first call and kept). The executable calls it with
	// the cell in ECX and never reads it; static here. Quirk kept: when
	// the drawn rows end below the ring's tail the rows are written
	// without wrapping and at least one row of at least one pixel is
	// written even when the clip leaves none; a missing picture or a frame
	// without pixels faults (FIX ShroudNoPicture and ShroudNoPixels draw
	// nothing).
	static void BlitShroud(Point2D const & point, RectangleStruct const & clip, int frame);

	// (?) The fog's twin of BlitShroud, always with FOG.SHP (fetched on
	// the first call and kept, apart from BlitShroud's): every pixel up to
	// 0x7F is added to the buffer's word as a darkening, the word
	// becoming the pixel where it held 0x7F (nothing yet) and else word +
	// pixel - 0x7F, 0 when that is not above 0. No row or pixel is
	// written when the clip leaves none.
	static void BlitFog(Point2D const & point, RectangleStruct const & clip, int frame);

	// The pictures BlitShroud and BlitFog fetch once (MixFileClass::
	// Retrieve) and the flags that they were fetched; tests set them.
	static struct SHPStruct * ShroudShape;    // 0x89E794  SHROUD.SHP
	static struct SHPStruct * ShroudFogShape; // 0x89E790  FOG.SHP for BlitShroud
	static bool ShroudShapesFetched;          // 0x89E7C5
	static struct SHPStruct * FogShape;       // 0x89E760  FOG.SHP for BlitFog
	static bool FogShapeFetched;              // 0x89E7C6

	// Works the cell's ground kind, ramp, passability and the path
	// finder's level entries out afresh from its overlay and tile; `level`
	// other than -1 also becomes the cell's Level (only on the path that
	// reads the tile). See the definition for the steps: an overlay that
	// decides the land by itself, a tile that is gone, the tile's land
	// with ore on top, a tunnel tile's tube, the tile's animation and the
	// cells a shadow-casting tile darkens, and [General]
	// CliffBackImpassability. Nothing happens for MapClass::InvalidCell.
	// YRpp's name.
	void RecalcAttributes(int level);

	// Takes up to `amount` units of the ore lying here: with more ore than
	// that OverlayData drops by `amount`; otherwise the overlay goes, the
	// cell is worked out afresh (RecalcAttributes), the radar is told, the
	// cell leaves every ore's spread bytes and the eight neighbours that
	// are on the map and not queued are queued for spreading. Before
	// either, a cell holding exactly 12 units is offered for growing
	// (TiberiumClass::RegisterForGrowth, which refuses a cell that still
	// holds 12: quirk kept). The overlay's old screen rectangle is
	// redrawn. Answers how much was
	// taken: `amount`, or, when the ore went, the old OverlayData (one
	// less than what lay here: quirk kept); 0 without ore or for an
	// `amount` below 1. YRpp's name.
	int ReduceTiberium(int amount);

	// Adds ore of TiberiumClass `tiberiumIndex` (unchecked) to this cell;
	// nothing (false) for an `amount` of the ore's NumFrames or more. Where
	// the ore can germinate (CanTiberiumGerminate) a new overlay of it is
	// made (not when out of memory): on a flat cell one of its first 12
	// overlay types at random (the executable's choice for a slope, Image's
	// index + 2 * SlopeIndex + NumImages - 2 plus 0 or 1, is never reached:
	// CanTiberiumGerminate refuses a sloped cell); the
	// cell is offered for growing and OverlayData becomes `amount`, and the
	// radar is told. Otherwise, only with growth on in the scenario, on a
	// flat cell already holding that ore with room for more (OverlayData
	// below NumFrames - 1) and a GrowthPercentage of 1e-5 or more:
	// OverlayData grows by `amount` (a byte sum), capped at NumFrames - 1,
	// and the cell is offered for spreading; anything else answers false.
	// Either way the old and new picture are redrawn (the union of the
	// tile, containing and shape rectangles) and the answer is true. YRpp's
	// name.
	bool IncreaseTiberium(int tiberiumIndex, int amount);

	// The ore here spreads to a neighbour: one of the eight around it,
	// tried from a random one (0..7) round the compass, that can germinate
	// it (CanTiberiumGerminate) gets 3 of it (IncreaseTiberium, whose
	// answer this is); false when none can. Unless `forced`, only with
	// TiberiumSpreads on in the scenario, ore on this cell, OverlayData
	// above half the ore's TiberiumClass index (quirk kept: the index, not
	// an amount), a flat cell (SlopeIndex 0), the ore's SpreadPercentage at
	// least 1e-5 and nothing standing here. Forced, a cell without ore
	// spreads ore 0.
	bool SpreadTiberium(bool forced);

	// The cell's brightness from the scenario's light: Intensity_Normal is
	// the ambient light (AmbientCurrent * 1000 / 100) plus Ambient, plus
	// the lighting's Level times the cell's height less its Ground;
	// Color1_Blue the same four levels higher. The lighting is the
	// lightning storm's while one is active, else the psychic dominator's,
	// else the nuke flash's while it fades in, else the normal one.
	// Intensity_Terrain is Intensity_Normal scaled by Intensity (16.16),
	// Color1_Blue scaled the same; all three are then held to 0..2000. The
	// sums are 16-bit words, read signed.
	void UpdateCellLighting();

	// (?) A wall next to this cell changed: for the north, east, south and
	// west neighbours and then this cell itself, the cell is redrawn and,
	// when it holds a wall overlay, its four join bits (the low four bits
	// of OverlayData: north 1, east 2, south 4, west 8) are worked out
	// again from its own neighbours (ConnectsToOverlay). Five overlay
	// kinds the executable knows by index disappear at certain stages (2
	// and 0x1A at 0x20 or 0x30; 0 and 0x16 at 0x10 or 0x20; 1 at 0x20; 3
	// at 0x10), which is announced as the cell's "pointer" having expired;
	// then the cell is worked out afresh and, when its passability
	// changed, so are the path finder's zones. `skipSelf` only keeps a
	// computation without effect from being made for this cell. Named by
	// behavior.
	void UpdateWallConnections(bool skipSelf);

	// Damages the wall overlay here by `damage` (YRpp: ReduceWall): no
	// wall, or a damage other than -1 that is below the wall type's
	// Strength and, outside scenario setup, not above a number drawn
	// between 0 and that Strength, does nothing (false). Else the wall
	// moves on one damage stage; a wall of more than two stages that
	// reaches its last one passes 200 points of damage on to each of its
	// four orthogonal neighbours of the same kind still at their first
	// stage. Unless `damage` is -1, a wall that has not reached its last
	// stage with no joins left stays (false). Otherwise it goes: the cell
	// is worked out afresh, zones recalculated, the four orthogonal
	// neighbours told (UpdateWallConnections), the removal announced and
	// the eight neighbours' BlockedNeighbours counted down. True then.
	bool DamageWall(int damage);

	// (?) When something stands on the bridge over this cell (the low
	// byte of AltOccupationFlags): every FootClass in the 5 x 5 cells
	// around (not this cell's own), first those on the bridge lists, then
	// those on the ground lists, whose locomotor says it is moving to this
	// cell's centre at bridge height (Is_Moving_Here, slot 40, with the
	// centre's floor height plus Unsorted::BridgeHeight) takes its whole
	// health as damage from [CombatDamage] C4Warhead, defenses ignored and
	// passengers kept in (ReceiveDamage, slot 91). Named by behavior; the
	// bridge code (0x587180) calls it.
	void KillFeetMovingHere();

	// YRpp's name: the light the cell is drawn under. A cell at (0, 0) or
	// (-1, -1) is lit plainly: `scale` 0x10000, `lights` 0, the six others
	// 1000. Otherwise:
	//  - `ambient` starts as the scenario's current ambient light times
	//    ten, (`red`, `green`, `blue`) as its tint times ten;
	//  - every LightSourceClass that is switched on, whose DetailLevel is
	//    not above the game's and whose reach covers the cell's centre
	//    adds, in thousandths falling linearly from all at the source to
	//    none at its reach, its intensity to `lights` and its tint to the
	//    three colours;
	//  - `ambient` takes `lights` on top; `terrain` starts from the same
	//    sum; then the ground and level terms of the lighting in force
	//    (the lightning storm's, else the psychic dominator's, else the
	//    nuclear flash's while it fades in, else the normal one) are added:
	//    Level x the cell's level less Ground for `ambient`, and the same
	//    four levels higher for `terrain`;
	//  - `ambient` is capped at 2000 and copied to `normal`; the colours
	//    are normalized (Lighting::NormalizeTint, which also gives `scale`
	//    and rescales `normal`); `terrain` is multiplied by `scale`
	//    (16.16) and capped at 2000; `ambient`, `normal` and `terrain` are
	//    held at 0 or above.
	// Quirk kept: under the dominator the first term uses the nuclear
	// flash's Level. A light source with a reach of 0 divides by zero for
	// a cell right at it, as in the executable (FIX CellLightZeroReach in
	// the body adds nothing for it).
	// The parameter names are by behavior (YRpp: arg0, pIntensity,
	// pAmbient, a5, a6, tintR, tintG, tintB).
	void ProcessColourComponents(int * scale, int * lights, int * ambient, int * normal, int * terrain, int * red,
		int * green, int * blue);

	// (?) The LightConvertClass the cell would be drawn through now, into
	// `result`, and the five numbers of ProcessColourComponents: the plain
	// one (LightConvertClass::InitLightConvert(1000, 1000, 1000)) for a
	// cell at (0, 0) or (-1, -1); else the cell's own LightConvert when
	// its colour is still the light's (after ScenarioClass::
	// ScenarioLighting), else the one InitLightConvert answers for the
	// light. The cell is not changed. Named by behavior.
	void GetLightConvert(LightConvertClass ** result, int * scale, int * lights, int * ambient, int * normal,
		int * terrain);

	// YRpp's name: gives the cell its LightConvert and lighting numbers.
	// With `convert` the cell takes that object (the old one loses a
	// reference while the game is active, the new one gains one) and its
	// colour, and the five numbers as given. Without, a cell at (0, 0) or
	// (-1, -1) takes the plain object and plain numbers; any other cell
	// works the numbers out (ProcessColourComponents, the arguments are
	// only storage then), drops a LightConvert whose colour no longer
	// fits (its reference too, while the game is active) and asks
	// LightConvertClass::InitLightConvert for one when it has none. The
	// numbers go to Intensity (`scale`), Ambient (`lights`),
	// Intensity_Normal (`ambient`), Intensity_Terrain (`normal`),
	// Color1_Blue (`terrain`) and Color2_Red / Green / Blue (the light's
	// colour), each but the first cut to 16 bits.
	void InitLightConvert(LightConvertClass * convert, int scale, int lights, int ambient, int normal, int terrain);

	// YRpp's name: the bridge over this cell goes up (nothing in Armageddon
	// mode). Every object on the ground here takes its own health in
	// damage from the C4 warhead (ignoring defenses, no crew escapes: the
	// health field itself is handed over as the amount); every object on
	// the bridge is dropped (ObjectClass slot 59); the cell is noted in the
	// map's vector at +0xD4. Then, when the rules list BridgeExplosions,
	// 95 times in 100: at the cell's centre at bridge height, moved up to
	// 25 leptons either way in X and Y, every second time one of the
	// MetallicDebris animations, and always one of the BridgeExplosions
	// with a delay of 1 to 5. All numbers come from the scenario's
	// generator, in that order.
	void BlowUpBridge();

	// (?) Marks a bridge section standing (`intact`) or down across this
	// cell, the two cells after it along `direction` (0, 2 or 6 as the
	// callers give it), the cell behind it and, for direction 6, the cell
	// east of that one:
	//  - the cell flags: BridgeOwner (0x80) on this cell only; BridgeHead
	//    (0x100), 0x200 (not on the third cell), 0x1000 (not on the cell
	//    behind, but also on a fourth cell along the direction) and
	//    DrawDarkenIfInAir (0x10000) while standing; BridgeBody (0x400)
	//    while down; 0x800 for direction 0;
	//  - BridgeOwnerCell of the other cells: this cell while standing,
	//    null while down;
	//  - the overlay frame: 9 for a standing section in a direction other
	//    than 0, else 0; a section that is down also blows up
	//    (BlowUpBridge) cell by cell;
	//  - each changed cell is queued for the radar.
	// The executable holds the function twice: 0x47E040 for the overlay
	// types 0x18 / 0x19, 0x47E470 for the others (0xED / 0xEE, the wooden
	// bridge). Named by behavior.
	void LayBridge(int direction, bool intact);
	void LayWoodBridge(int direction, bool intact);
	// Not a game function: the one body of the two.
	void LayBridgeSpan(int direction, bool intact);

	// (?) What the cell does to its contents when the bridge over it is
	// gone: every object on the cell that cannot be here (slot 107 asked
	// about this very cell, on the bridge, answers 7), every aircraft and,
	// with `jumpjets`, every techno of a JumpJet type takes its whole
	// health in damage from the C4 warhead (ignoring defenses, no crew
	// escapes). Then every foot on the 5 x 5 cells around (this one left
	// out) whose locomotor is moving to the centre of this cell at ground
	// height, and which cannot be here either, gets the same. Named by
	// behavior.
	void KillStranded(bool jumpjets);

	// (?) The cell's colour for the radar and the map preview: two 16-bit
	// pixels, the first in the high word. `*flag` is always cleared.
	//  - Unless `terrainOnly`: a building standing here whose type is
	//    neither Invisible nor InvisibleInGame and which is not hidden
	//    (slot 26, VisualCharacter(0, null), is not 5) gives its owner's
	//    colour twice: the entry `unknown_314` of the palette of the
	//    owner's colour scheme (ColorScheme::Array[ColorSchemeIndex]->
	//    LightConvert, as a byte or a word by its BytesPerPixel).
	//  - Else a bridge head (CellFlag::BridgeHead) gives twice the colour
	//    of frame 0 of overlay type 0x18 (OverlayTypeClass::GetFrameColor,
	//    packed for the screen), or that type's RadarColor when that is
	//    black.
	//  - Else the two colours the cell's tile has for the cell's piece
	//    (the byte at +0x11A) at the cell's level (IsometricTileTypeClass::
	//    GetCellColors): of the clear tile for a cell without a tile, of
	//    the tile's variant otherwise (for a tile with more than one:
	//    bit 13 of the flags when the piece has flag 4, else
	//    GetTileVariant).
	// The tile has 13 levels: for the levels 13 and 14 the executable
	// reads behind them (FIX CellColourLevelBound, see GetColour: level 12
	// for them, level 0 below 0), and for a piece the tile lacks it reads
	// through a null block (FIX CellColourNoBlock, see GetColour: black).
	// The building's owner, its scheme and the tile index are not checked.
	// Named by behavior.
	unsigned GetColour(bool * flag, bool terrainOnly);

	// (?) The cell's two radar colours, of its left and its right half,
	// into `left` and `right` (the radar's cell picture asks them; both
	// are always the same colour):
	//  - a terrain object (a tree) on the cell: (200, 200, 160);
	//  - a bridge head: frame 0 of overlay type 0x18
	//    (OverlayTypeClass::GetFrameColor);
	//  - an overlay other than 0xEF: for one that is no ore, its frame
	//    colour at frame 1 for the low bridges (0x4A..0x63, 0xCD..0xE6),
	//    else at the cell's OverlayData; for ore with a CellAnim, that
	//    animation's picture's colour at OverlayData (SHPStruct::GetColor);
	//    for other ore that OverlayClass::GetTiberiumType knows,
	//    (170, 170, 130). Quirk kept: the test meant to leave out the
	//    overlays 0x64, 0x65, 0xE7 and 0xE8 compares 0x64 / 0x65 with -1,
	//    0xE7 and 0xE8 and so never leaves anything out.
	//  - otherwise the ground: the first colour of the cell's piece in the
	//    tile file of the cell's tile (the clear tile for none; its variant
	//    as GetColour picks it; the file read on demand), scaled by the
	//    theater's RadarTerrainBrightness (ScaleColor) and halved; a piece
	//    the file lacks is (60, 60, 60).
	// A tile index (or ClearTile) outside IsometricTileTypeClass::Array, a
	// tile with no file after the demand load and a piece outside the
	// file's cells are read unchecked, as in the executable (through bad
	// pointers); FIX CellRadarColorBadTile in the body gives (60, 60, 60)
	// for them as for a missing piece. The overlay index and
	// ScenarioClass::Instance are not checked. Named by behavior.
	void GetRadarColors(ColorStruct * left, ColorStruct * right);

	// (?) Whether a building may stand on the cell as far as the ground
	// goes: never on a ramp; not where a building stands already (the
	// objects on the ground are looked through only while the game is
	// active); otherwise what the cell's land says (GroundType Buildable).
	// The land index is not checked. Named by behavior.
	bool IsGroundBuildable() const;

	// (?) One bit per orthogonal neighbour (bit 0 north, 1 east, 2 south,
	// 3 west) that carries veins: the vein overlay (type 0x7E) from frame
	// 0x30 on, or another overlay whose type is IsVeins; on a ramp only
	// the latter kind's type counts. Named by behavior.
	unsigned GetVeinNeighbours() const;

	// (?) Which of the eight neighbours are base-spacing cells of the house
	// with index `houseIndex`: one bit per FacingType, or -1 when this cell
	// is not one itself (BaseSpacerOfHouses; the index is taken modulo
	// 32). 0xFF is a cell inside such an area. Named by behavior.
	unsigned GetBaseSpacerNeighbours(int houseIndex) const;

	// (?) The veins here go: the frame is cleared, and the cell loses the
	// overlay when it is a ramp or none of its orthogonal neighbours holds
	// veins, else it shows the edge picture for those neighbours (3 x
	// GetVeinNeighbours plus a random 0..2). Each flat orthogonal
	// neighbour showing a vein edge (overlay 0x7E below frame 0x30) is
	// then worked out the same way against its own neighbours, redrawn,
	// queued for the radar and its attributes worked out afresh; so is
	// this cell at the end. The numbers come from the scenario's
	// generator. Named by behavior (the reverse of GrowVeins).
	void RemoveVeins();

	// (?) What happens to the veins on this cell when something is built
	// across it: a veinhole monster reaching the cell
	// (VeinholeMonsterClass::GetVeinholeMonsterAt) gives it up (RemoveFrom,
	// 0x74EF10); otherwise the cell's veins go (RemoveVeins, on the map's
	// cell at these coordinates). Always answers 0. Named by behavior.
	int ReduceVeins();

	// (?) Whether veins may be put here: a flat cell or one of the four
	// plain ramps (slope below 5), not water, rock, ice or beach, holding
	// no overlay or a veins overlay, and none of the four orthogonal
	// neighbours is a veinless steep ramp next to this flat cell, lies on
	// such land or holds an overlay that is not veins. Named by behavior.
	bool CanVeinsGrowHere() const;

	// YRpp's name: when the cell is a flat centre of veins (overlay 0x7E
	// from frame 0x30 on) whose tile animation flag is clear, every techno
	// standing on it lower than 6 leptons whose type is not ImmuneToVeins
	// and which lacks ability 8 gets a VeinAttack animation at the cell's
	// corner (ground height at the centre), and the flag is set.
	void ActivateVeins();

	// (?) Puts veins here when CanVeinsGrowHere: the cell becomes overlay
	// 0x7E. A flat cell draws one of the three centre pictures (0x30..0x32)
	// and gives each orthogonal neighbour that is not a vein centre or
	// another veins overlay its edge picture: a flat one frame
	// 3 x GetVeinNeighbours plus a random 0..2 (unless it shows that mask
	// already), a ramp 0x33 + 2 x slope plus a random 0..1; then
	// ActivateVeins. A ramp gets its own ramp picture the same way. The
	// changed cells are redrawn, queued for the radar and (this cell and
	// the flat neighbours) worked out afresh (RecalcAttributes). The
	// numbers come from the scenario's generator. Named by behavior.
	void GrowVeins();

	// The radiation site covering the cell (YRpp SetRadSite / GetRadSite).
	void SetRadSite(RadSiteClass * site);
	RadSiteClass * GetRadSite() const;

	// Whether house `index` has a disguise detector counting on this cell
	// (YRpp DisguiseSensors_InclHouse): its counter is above 0 (a signed
	// word). The index is not checked against the 24 counters in the
	// executable; one outside them answers false here.
	bool DisguiseSensors_InclHouse(unsigned index) const;

	// (?) Whether the cell's land is LandType::Tiberium. Named by behavior.
	bool IsTiberiumLand() const;

	// (?) Takes a house's flag off the cell: with CellFlag::FlagPresent set,
	// the flag is cleared, WallOwnerIndex (which holds the flag's house
	// while it stands) becomes -1, and the answer is true; false without a
	// flag. Named by behavior.
	bool RemoveFlag();

	// (YRpp CollectCrate) The crate on the cell, picked up by `foot`. True
	// (the object goes on) without a collector, without a crate overlay,
	// or for a MultiplayPassive house in a multiplayer game. A crate
	// overlay with CrateTrigger springs the collector's tag (event 0x31)
	// and marks the scenario's crate as taken; a collector the trigger
	// killed answers false. The powerup is the OverlayData below 19, else
	// a weighted draw (Powerups::Weights, the scenario's generator). In a
	// campaign a crate with OverlayData 0 gives SoloCrateMoney and the
	// rules' powerup for its overlay (SilverCrate, WoodCrate, WaterCrate);
	// in a multiplayer game a house with no buildings, more than 1,500
	// credits and no BaseUnit gets one when bases are on, and powerups the
	// collector cannot use (or water cannot give) become money. The crate
	// is removed (and, with crates on, another one placed) and the powerup
	// runs; the unit powerup answers false when it put a unit down (the
	// unit, not the collector, has the cell). Then the powerup's animation
	// (Powerups::Anims) plays 200 leptons above the cell and the answer is
	// true.
	bool CollectCrate(FootClass * foot);

	// Stores the X and Y of a lepton position as the cell's map position
	// without conversion (?). Named by YRpp.
	void SetMapCoords(CoordStruct const & coords);

	// (?) Whether `foot` may enter the tunnel at this cell: always (mov
	// al, 1; ret 4). The vehicle and soldier cursor code asks it after
	// Tile_Is_Tunnel. Named by behavior.
	// gamemd 0x484F10 CellClass::CanEnterTunnel(FootClass const *) const (?)
	bool CanEnterTunnel(FootClass const * foot) const
	{
		(void)foot;
		return true;
	}

	// (?) Whether a vehicle here stands in a tunnel or at a tunnel's
	// mouth: this cell is a tunnel (Tile_Is_Tunnel, inlined); or, going
	// north (AdjacentCell 0), the first cell is a tunnel and the second is
	// not, or the second is and the third is not; or the same going west
	// (direction 6). A missing cell ends that line (GetCellAt never
	// answers null, so it does not happen). Named by behavior.
	bool IsAtTunnelMouth() const;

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
	bool Tile_Is_DestroyableCliff() const;
	bool Tile_Is_DirtRoad() const;
	bool Tile_Is_PavedRoadSlope() const;
	bool Tile_Is_NotWater() const;
};
