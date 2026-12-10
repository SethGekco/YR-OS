#pragma once

#include "cell/cellclass.h"
#include "crate/crate.h"
#include "map/gscreenclass.h"
#include "runtime/hashtable.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class AbstractClass;
class AnimTypeClass;
class BuildingTypeClass;
class HouseClass;
class FootClass;
class ObjectClass;
class Pipe;
class Straw;
class TagClass;
class TechnoClass;
class WarheadTypeClass;

// A link between two path-finding zones (YRpp MapClass.h,
// ZoneConnectionClass), 0x10 bytes: the cells on either side.
struct ZoneConnectionClass
{
	// Both cells 0,0, the flag clear, and -1 in the word at +0x0C (not a
	// null pointer: FindZoneConnection passes over such an entry).
	ZoneConnectionClass();
	// In line in the executable (no marker); keeps brace initialization
	// working.
	ZoneConnectionClass(CellStruct const & from, CellStruct const & to, bool flag, CellClass * cell)
		: FromMapCoords(from), ToMapCoords(to), unknown_bool_08(flag), Cell(cell) {}

	CellStruct FromMapCoords;  // +0x00
	CellStruct ToMapCoords;    // +0x04
	bool unknown_bool_08;      // +0x08  YRpp's name
	CellClass * Cell;          // +0x0C  YRpp's name and type; the constructor stores -1 here
};

// Equality as the executable's vector members have it (0x5896A0, 0x5894D0,
// 0x589300): the two cells; the flag and the last word are not compared.
// (YRpp's operator compares all four fields.)
inline bool operator==(ZoneConnectionClass const & left, ZoneConnectionClass const & right)
{
	return left.FromMapCoords.X == right.FromMapCoords.X && left.FromMapCoords.Y == right.FromMapCoords.Y
		&& left.ToMapCoords.X == right.ToMapCoords.X && left.ToMapCoords.Y == right.ToMapCoords.Y;
}

// The vector members the executable has of its own for this element type:
// SetCapacity builds every new element with the constructor above. Defined
// in map/mapzones.cpp.
template<>
bool VectorClass<ZoneConnectionClass>::SetCapacity(int capacity, ZoneConnectionClass * items);
template<>
bool DynamicVectorClass<ZoneConnectionClass>::SetCapacity(int capacity, ZoneConnectionClass * items);
// And the (capacity, items) constructor builds every element with it, in
// the caller's buffer as well (0x58ADB0; defined in map/mapzones.cpp).
template<>
VectorClass<ZoneConnectionClass>::VectorClass(int capacity, ZoneConnectionClass * items);

// What stands in a cell's way (YRpp GeneralDefinitions.h, PassabilityType):
// the value of CellLevelPassabilityStruct::CellPassability and the column of
// MapClass::MovementAdjustArray.
enum class PassabilityType : unsigned
{
	Passable = 0,
	Crushable = 1,
	Destroyable = 2, // tree or wall
	Beach = 3,
	Water = 4,
	HasFreeSpots = 5,
	Impassable = 6,
	OutsideMap = 7,
};

// One neighbour of a subzone (YRpp MapClass.h), 8 bytes: the neighbour's
// number and a flag. The executable builds every element of a vector of
// these as {0, 0} (0x58AC70, 0x589190) and compares two by the number
// alone (0x5892D0, 0x40B140, 0x40B2A0).
struct SubzoneConnectionStruct
{
	SubzoneConnectionStruct() = default;
	SubzoneConnectionStruct(unsigned subzone, unsigned char outside)
		: unknown_dword_0(subzone)
		, unknown_byte_4(outside)
	{
	}
	// A copy constructor of its own, member by member: VectorClass's GetItem
	// (0x40B120) copies the word and the byte through one address, where
	// the language's copy would move both words.
	SubzoneConnectionStruct(SubzoneConnectionStruct const & other)
		: unknown_dword_0(other.unknown_dword_0)
		, unknown_byte_4(other.unknown_byte_4)
	{
	}
	SubzoneConnectionStruct & operator=(SubzoneConnectionStruct const &) = default;

	unsigned unknown_dword_0 = 0;     // +0x00  the neighbouring subzone
	unsigned char unknown_byte_4 = 0; // +0x04  set when the two meet outside the block being rebuilt (0x5824A0)
};
static_assert(sizeof(SubzoneConnectionStruct) == 8);

inline bool operator==(SubzoneConnectionStruct const & left, SubzoneConnectionStruct const & right)
{
	return left.unknown_dword_0 == right.unknown_dword_0;
}

// The vector members the executable has of its own for this element type
// (the template's bodies do not build the elements); defined in
// mapclass.cpp.
template<>
VectorClass<SubzoneConnectionStruct>::VectorClass(int capacity, SubzoneConnectionStruct * items);
template<>
VectorClass<SubzoneConnectionStruct> & VectorClass<SubzoneConnectionStruct>::operator=(
	VectorClass<SubzoneConnectionStruct> const & other);
template<>
bool DynamicVectorClass<SubzoneConnectionStruct>::SetCapacity(int capacity, SubzoneConnectionStruct * items);
template<>
bool VectorClass<SubzoneConnectionStruct>::SetCapacity(int capacity, SubzoneConnectionStruct * items);

// The buckets of the subzone tables (HashTable<unsigned,
// SubzoneConnectionStruct>): their SetCapacity builds the value of every
// new entry as {0, 0}. Defined in mapclass.cpp's companion mapzones.cpp.
template<>
bool VectorClass<HashObject<unsigned, SubzoneConnectionStruct>>::SetCapacity(int capacity,
	HashObject<unsigned, SubzoneConnectionStruct> * items);
template<>
bool DynamicVectorClass<HashObject<unsigned, SubzoneConnectionStruct>>::SetCapacity(int capacity,
	HashObject<unsigned, SubzoneConnectionStruct> * items);
// The (capacity, items) constructor builds the value of every entry as
// {0, 0} and leaves the key as it is, in the caller's buffer as well
// (0x58B070; defined in map/mapzones.cpp).
template<>
VectorClass<HashObject<unsigned, SubzoneConnectionStruct>>::VectorClass(int capacity,
	HashObject<unsigned, SubzoneConnectionStruct> * items);

// One subzone of a level of the path finder's hierarchy (YRpp MapClass.h),
// 0x24 bytes: its neighbours and three numbers. Two are equal when the word
// and the first dword are (0x589C10, 0x5899E0, 0x5896F0; YRpp's operator
// differs).
struct SubzoneTrackingStruct
{
	// No neighbours (no storage, a step of 10), all three numbers 0.
	SubzoneTrackingStruct();
	// What 0x588E10 (VectorClass::GetItem) has in line: a copy with storage
	// of its own.
	SubzoneTrackingStruct(SubzoneTrackingStruct const & other) = default;
	// The neighbours through the vector's own assignment (0x58ABD0), then
	// the three numbers.
	SubzoneTrackingStruct & operator=(SubzoneTrackingStruct const & other);
	// The element's destructor, behind the array's vector deleting
	// destructor (0x40B070): the connections' vector destroyed (its
	// storage freed when it is the vector's own). Defined in
	// map/mapzones.cpp.
	~SubzoneTrackingStruct();

	// Two members the executable has of DynamicVectorClass<
	// SubzoneConnectionStruct> that the template (another range's header)
	// declares defaulted or not at all, written out here as functions on
	// the vector:
	// its constructor (capacity, buffer): VectorClass's (0x58AC70), then
	// no items and a step of 10. Builds the vector in the storage `self`
	// points at.
	static void ConstructConnections(DynamicVectorClass<SubzoneConnectionStruct> * self, int capacity,
		SubzoneConnectionStruct * items);
	// and its assignment: VectorClass's (0x58AD10, in line), then the
	// count and the step, which are copied on a self-assignment too.
	static DynamicVectorClass<SubzoneConnectionStruct> & AssignConnections(
		DynamicVectorClass<SubzoneConnectionStruct> & to, DynamicVectorClass<SubzoneConnectionStruct> const & from);

	DynamicVectorClass<SubzoneConnectionStruct> SubzoneConnections; // +0x00
	unsigned short unknown_word_18 = 0; // +0x18  the subzone of the level above that holds this one
	unsigned unknown_dword_1C = 0;      // +0x1C  the PassabilityType of its cells
	unsigned unknown_dword_20 = 0;      // +0x20  MapClass::GetThreatPosedIndex of the cell it was started from
};

inline bool operator==(SubzoneTrackingStruct const & left, SubzoneTrackingStruct const & right)
{
	return left.unknown_word_18 == right.unknown_word_18 && left.unknown_dword_1C == right.unknown_dword_1C;
}

// The vector members the executable has of its own for this element type:
// they build and destroy the elements (an array new with its count in
// front, here new[] and delete[]); defined in map/mapzones.cpp. The (capacity, items) constructor below builds its
// elements; the template's other constructors build none.
template<>
VectorClass<SubzoneTrackingStruct>::~VectorClass();
template<>
bool VectorClass<SubzoneTrackingStruct>::SetCapacity(int capacity, SubzoneTrackingStruct * items);
template<>
void VectorClass<SubzoneTrackingStruct>::Clear();
template<>
bool DynamicVectorClass<SubzoneTrackingStruct>::SetCapacity(int capacity, SubzoneTrackingStruct * items);
template<>
void DynamicVectorClass<SubzoneTrackingStruct>::Clear();
// The (capacity, items) constructor (0x58AE60): no storage for a capacity
// of 0; otherwise the elements built (SubzoneTrackingStruct's constructor,
// in line) in new[] storage of its own, or in the caller's buffer, which
// stays the caller's. Defined in map/mapzones.cpp.
template<>
VectorClass<SubzoneTrackingStruct>::VectorClass(int capacity, SubzoneTrackingStruct * items);

// The path finder's own view of a cell (YRpp MapClass.h), 10 bytes: one
// entry per CellLevelPassabilityStruct, in the same order.
struct LevelAndPassabilityStruct2
{
	short word_0[4];          // +0x00  [0..2] the cell's subzone at each of the three levels; [3] its zone (ZoneArrayIndex)
	unsigned char CellLevel;  // +0x08
	char field_9;             // +0x09
};
static_assert(sizeof(LevelAndPassabilityStruct2) == 10);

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

// What MapClass::DamageArea answers (YRpp DamageAreaResult).
enum class DamageAreaResult : int
{
	Hit = 0,
	Missed = 1,
	Nullified = 2,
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
class MapClass : public GScreenClass
{
public:
	// The map object begins with the GScreenClass part (map/gscreenclass.h:
	// ScreenShakeX +0x04, ScreenShakeY +0x08, RedrawBitfield +0x0C).
	// YRpp's name (a DWORD there): nothing converted reads it; the loading
	// constructor (ConstructNoInit) clears its low byte.
	unsigned unknown_10 = 0;                     // +0x10
	// YRpp's name. Which zones touch: one entry per pair, its key and its
	// value both (lower zone << 16 | higher zone), in the bucket
	// ZoneConnectionBucket names (256 buckets). Update_Pathfinding_1
	// rebuilds it.
	HashTable<unsigned, unsigned> * unknown_pointer_14 = nullptr;  // +0x14
	// The zone number of every passability zone, one array per
	// MovementZone (YRpp declares void *[13]; the code reads 16-bit
	// entries).
	unsigned short * MovementZones[13] = {};     // +0x18
	int somecount_4C = 0;                        // +0x4C  YRpp's name: the zones Update_Pathfinding_1 numbered, plus one (zone 0 is no zone)
	DynamicVectorClass<ZoneConnectionClass> ZoneConnections;  // +0x50
	CellLevelPassabilityStruct * LevelAndPassability = nullptr;  // +0x68  one entry per cell, see GetLevelAndPassabilityIndex
	int ValidMapCellCount = 0;                   // +0x6C  entries of the per-cell level/passability array
	LevelAndPassabilityStruct2 * LevelAndPassabilityStruct2pointer_70 = nullptr;  // +0x70  YRpp's name; one entry per cell, as LevelAndPassability
	// YRpp's names: the subzones of each of the three levels, plus one
	// (RebuildSubzones). The path finder (0x42C1C0) allocates, for each
	// level, three tables of as many words as the count here.
	int unknown_74 = 0;                          // +0x74
	int unknown_78 = 0;                          // +0x78
	int unknown_7C = 0;                          // +0x7C
	// YRpp's names. Per level: which subzones touch (the key and the
	// value's number both (subzone << 16 | subzone), 256 buckets as
	// unknown_pointer_14), and every subzone with its neighbours, indexed
	// by its number.
	HashTable<unsigned, SubzoneConnectionStruct> * unknown_80[3] = {};  // +0x80
	DynamicVectorClass<SubzoneTrackingStruct> SubzoneTracking[3];       // +0x8C
	// YRpp's name: the cells of bridges that were blown up
	// (CellClass::BlowUpBridge appends them; the bridge repair and
	// destruction code walks them).
	DynamicVectorClass<CellStruct> CellStructs1; // +0xD4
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
	// YRpp's MaxWidth and MaxHeight are other fields (+0x14C, +0x150).
	LTRBStruct MapCoordBounds{};                 // +0x124
	// (?) Cleared by InitCells; nothing else converted reads or writes it.
	int unknown_134 = 0;                         // +0x134
	// The map's cells (YRpp: Cells), indexed y * 512 + x. CellItems and
	// CellCapacity are its Items and Capacity, kept as references for the
	// code and the tests written before the vector was declared.
	VectorClass<CellClass *> Cells;              // +0x138
	CellClass **& CellItems = Cells.Items;       // +0x13C
	int & CellCapacity = Cells.Capacity;         // +0x140
	// (?) The lowest cell level on the map, worked out by LowestCellLevel
	// when this is 13 or more; Init_Clear sets 13, "not known".
	int LowestLevel = 13;                        // +0x148
	int MaxWidth = 0;                            // +0x14C  YRpp's name; One_Time sets 0x200
	int MaxHeight = 0;                           // +0x150  YRpp's name; One_Time sets 0x200
	int MaxNumCells = 0;                         // +0x154  how many entries AllocateCells makes
	Crate Crates[0x100];                         // +0x158  the powerup crates of the map (YRpp's name)
	unsigned char Redraws = 0;                   // +0x1158 YRpp declares BOOL; the executable counts it up a byte at a time
	// +0x115C: DynamicVectorClass<CellStruct>, the cells that have a tag
	// attached. It is declared as the static CellClass::TaggedCells (the
	// address 0x880944 is Instance + 0x115C); the functions here use that.

	// The map's constructor (0x565090, map/mapdestructor.cpp):
	// GScreenClass's constructor first (0x4F4220: the shake offsets 0, the
	// redraw mode 2), the vectors empty (ZoneConnections, the three
	// SubzoneTracking, CellStructs1, Cells and the tagged cells), every
	// crate's Location the cell 0,0 (the timers not written) and
	// LowestLevel 13.
	MapClass();

	// The map's destructor (map/mapdestructor.cpp): the veinhole monsters
	// and their growth data deleted, the tiberium spread and growth logic
	// freed; the per-cell level/passability array (+0x68), the zone
	// connection table (+0x14, its buckets first), the second per-cell
	// array (+0x70) and the three subzone tables (+0x80, each with its
	// buckets) freed; the tagged cells' vector (CellClass::TaggedCells,
	// +0x115C here a static) destroyed; then the members in reverse order
	// (Cells, CellStructs1, the three SubzoneTracking vectors with their
	// elements, ZoneConnections). MovementZones are not freed.
	~MapClass();

	// Asks for the screen to be redrawn: the tactical view is flagged as
	// redrawing (when it exists); a non-zero `mode` is recorded as the
	// redraw mode unless it is already 2, and one more redraw counted.
	void RedrawSidebar(int mode);

	// (?) One more redraw counted (Redraws, a byte, wraps). Named by
	// behavior; RedrawSidebar holds the same increment inline.
	void CountRedraw();

	// The GScreenClass part's own slots (map/mapgscreen.cpp). The map
	// hierarchy has no virtuals in this tree: these are plain members, and
	// where a layer above overrides a slot (MapClass's One_Time 0x565800
	// and Init_Clear 0x5659F0, DisplayClass's Init_IO and Update) the
	// override calls the GScreen body first, as the executable does.
	//
	// Slot 0 (IUnknown::QueryInterface; every layer's vtable holds the
	// same entry): for IUnknown ({00000000-0000-0000-C000-000000000046},
	// 0x7F7C90) or IGameMap ({96F02EC7-6FE8-11D1-B6FD-00A024DDAFD1},
	// 0x7EA6E8) `*out` is this object, with one more reference (slot 1),
	// and the answer 0 (S_OK); any other id answers 0x80004002
	// (E_NOINTERFACE) and leaves `*out` as it was; a null `out` answers
	// 0x80004003 (E_POINTER). The three IUnknown slots are __stdcall as
	// in the executable (OPENYR_SYSTEM_CALL), `this` on the stack.
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out);
	// Slots 1 and 2 (AddRef, Release): the map is never counted or freed
	// through them; both answer 1. (The executable's two stubs, shared by
	// eight other vtables.)
	unsigned long OPENYR_SYSTEM_CALL AddRef();
	unsigned long OPENYR_SYSTEM_CALL Release();
	// Slot 5 (One_Time) and slot 8 (Init_IO): the screen's button list
	// (DisplayClass::Buttons) is forgotten (not freed).
	void GScreenOneTime();
	void GScreenInitIO();
	// Slot 7 (Init_Clear): RedrawBitfield back to 2 (a full redraw).
	void GScreenInitClear();
	// Slot 6 (YRpp GScreenClass::Init; no layer overrides it): the map
	// object's slot 7 (MouseClass's Init_Clear, MouseInitClear) and slot 8
	// (ScrollClass's Init_IO). The executable's entry takes one argument,
	// the theater (`ret 4`; DisplayClass::LoadFromINI passes it), and does
	// not read it.
	void GScreenInit(int theater);
	// Slot 10 (YRpp GScreenClass::Update(keyCode, mouseCoords); slot 9
	// hands it the input it read): on even frames (Unsorted::CurrentFrame
	// bit 0 clear) each screen shake offset swings back past zero one
	// step smaller (5 becomes -4, -4 becomes 3, ... 1 becomes 0); zero
	// stays. `key` and `mouse` are not read.
	void GScreenUpdate(int const & key, Point2D const & mouse);

	// MapClass's slot 7 (Init_Clear, 0x5659F0): the game's idle work
	// (Game::CallBack) between the steps: the depth buffer filled with
	// 0xFFFF and the alpha buffer with 0x7F (ZBuffer::Instance,
	// ABuffer::Instance, unchecked: FIX MapClearNoBuffers, see
	// Init_Clear), the GScreen part's Init_Clear; then every crate
	// is put nowhere (the zero cell at 0xABD480) and its running timer
	// stopped with the time it had left; LowestLevel back to 13 ("not
	// known") and the redraw count to 0.
	void Init_Clear();

	// (?) Every cell of the map (the cell iterator, reset first) that was
	// never uncovered (CellFlag::EdgeRevealed clear) is fogged
	// (CellClass::FogCell). Named by behavior.
	void FogUnrevealedCells();

	// GScreenClass slot 15 (YRpp GScreenClass::Render; the GScreen layer
	// is MapClass's part here): the screen drawn for this frame. The
	// surface 0x887314 (DSurface::Temp) is DSurface::Composite while it
	// runs and is put back after. The mouse's kept picture goes back onto
	// the composite surface (WWMouseClass slot 16); RedrawBitfield is read
	// and cleared. Unless the chrono screen effect is on, the tactical
	// view draws its three passes (TacticalClass::Render with the
	// composite surface, whether any redraw was asked, and the pass 0 to
	// 2), the map object's slot 16 (TabClass::Draw, whether the redraw was
	// full) between the second and the third. A pending cursor picture
	// (SidebarCursorPending, outside Armageddon mode) goes back onto
	// DSurface::Sidebar. Then the buttons (GadgetClass slot 11, not
	// forced), the message list, the game's tool tip (ToolTipManager slot
	// 3, not on the sidebar), the multiplayer debug text with
	// Unsorted::EnableMPDebug, the cursor drawn on the composite surface
	// (WWMouseClass slot 15) and the map object's slot 17 (vt_entry_44).
	// The mouse is read unchecked.
	void Render();

	// GScreenClass slot 17 (+0x44; YRpp vt_entry_44), every layer's entry:
	// DisplayClass::vt_entry_44 (unless the chrono effect is drawing its
	// snapshot, DSurface::Composite shown on the screen).
	void vt_entry_44();

	// (?) The byte at 0xB0B519: when set, Render puts the mouse's second
	// kept picture back onto the sidebar surface and clears it. Nothing
	// in the executable sets it. Named by behavior.
	static bool SidebarCursorPending;

	// (?) The shroud code's own copy of Unsorted::LevelHeight (0xAC13C8):
	// the static initializer at 0x5617E0 computes it by the same formula
	// (104). Named after that variable.
	static int LevelHeight; // 0xABDE88

	// The one map: MouseClass::Instance (map/mouseclass.h, which defines
	// the reference), the most derived of the GScreen/Display/Radar/...
	// hierarchy, seen as its MapClass part.
	static MapClass & Instance; // 0x87F7E8

	// Returned for positions off the map; its MapCoords are set to the
	// position asked for.
	static CellClass InvalidCell; // 0xABDC50

	// Slot 22 of the map object's vtable (0x565AA0; a plain member here):
	// the Cells vector is made anew in place (what it held is not freed),
	// given room for MaxNumCells entries (slot 2), and every entry is
	// cleared.
	void AllocateCells();

	// (?) Slot 23 (0x565B00; a plain member here): every cell first has
	// its bridge owner cell (+0x2C) and +0x30 pointer cleared, then every
	// cell is deleted (its deleting destructor, slot 8) and its entry
	// cleared; Game::AlwaysFalse is asked and its answer dropped; a vector
	// with room for fewer than 0x40000 cells is given that room (slot 2)
	// and all its entries cleared. The capacity is read again each time
	// round. Named by behavior.
	void DestructCells();

	// (?) Slot 24 (0x565BC0; a plain member here): unknown_134 cleared,
	// then every cell of the vector (entries under 0x40000 that are within
	// its capacity and not null) constructed afresh in place
	// (CellClass::CellClass on the old storage). Named by behavior.
	void InitCells();

	// The loading constructor's part of MapClass (0x565190, YRpp
	// MapClass(NoInitClass)), run over the object a saved image was read
	// into (MouseClass::Load): the low byte of unknown_10 cleared, the zone connection
	// table pointer (+0x14), the 13 MovementZones arrays and the three
	// subzone tables (+0x80) forgotten (null; not freed), the vectors
	// ZoneConnections, SubzoneTracking, CellStructs1 and CellClass::
	// TaggedCells (+0x115C) made anew empty (no storage, a step of 10; the
	// subzone trackers cleared again, slot 3), every crate's Location the
	// zero cell (its timer kept). Cells keeps its words (AllocateCells makes
	// it anew). The executable drops the vectors' storage without freeing
	// it; it is freed here.
	void ConstructNoInit();

	// Slot 28 (+0x70; YRpp MapClass::CreateEmptyMap(mapRect, reuse,
	// nLevel, bUnk2)): the map's cells made for `rect` (X and Y zeroed),
	// every cell of the diamond made or made anew in place with `level`;
	// with `reuse` unset the old cells' content, the waypoints, tubes,
	// base nodes and objects are moved onto the new map and what falls
	// off it is deleted; with `unknown` the path finder's tables are made
	// (the steps at the definition, map/mapnoinit.cpp).
	void CreateEmptyMap(RectangleStruct const & rect, bool reuse, char level, bool unknown);

	// The constructor (0x47BBF0) run again over a live cell, without its
	// destructor, as InitCells and the IsoMapPack readers do. The
	// executable's constructor keeps the upper bits of AltFlags (all but
	// the low five), Flags (the top nine) and the two occupation words (all
	// but the low byte); a C++ constructor clears them, so they are carried
	// over by hand. Not a function of the executable.
	static void Reconstruct_Cell(CellClass * cell);

	// The map's tiles as the scenario's [IsoMapPack5] holds them (the
	// caller, 0x4AD7E0, puts the bytes through Base64 into the INI): an
	// LZOPipe packing 0x2000-byte blocks is put before `sink`, and for each
	// cell of the vector but the first (index 0 is passed over) that is
	// not null, lies inside the map's diamond (CoordinatesLegal, in line:
	// X + Y above MapRect.Width, X - Y and Y - X below it, X + Y at most
	// Width + 2 * Height), is not
	// at 0,0 nor InvalidCell, and has a tile or a Level above 0 (signed),
	// 11 bytes: MapCoords (4), IsoTileTypeIndex (4), SubTileIndex,
	// Level and IsIceGrowthAllowed (1 each). Then the zero cell (4 bytes)
	// ends the list, and the pipe is flushed (through its vtable). Answers
	// the bytes the pipe reported: every Put, the end mark and the flush.
	// Named by behavior.
	int Write_IsoMapPack5(Pipe * sink) const;

	// (?) The writers of the older formats, which no caller in the
	// executable reaches (the scenario writer uses Write_IsoMapPack5):
	// [IsoMapPack] through an LCWPipe (0x2000-byte blocks) put before
	// `sink`: for every entry of the cell vector (null ones as InvalidCell)
	// the low two bytes of IsoTileTypeIndex, then every SubTileIndex, then
	// every Level; nothing ends it and the pipe is never flushed (its
	// destructor does not: what is short of a full block is lost; the
	// game's 0x40000 cells fill whole blocks). The answer is the bytes
	// every Put reported.
	// [IsoMapPack2] (an LCWPipe), [IsoMapPack3] (`sink` itself, through
	// its vtable) and [IsoMapPack4] (an LZOPipe): the cells
	// Write_IsoMapPack5 writes, 10 bytes each (MapCoords, IsoTileTypeIndex
	// (4), SubTileIndex, Level), then the zero cell; [IsoMapPack2] writes
	// the zero cell 100 times more and flushes the pipe (through its
	// vtable) without counting the flush; [IsoMapPack4] flushes it and
	// counts it; [IsoMapPack3] has nothing to flush. Each answers the
	// bytes reported. Named by behavior.
	int Write_IsoMapPack(Pipe * sink) const;
	int Write_IsoMapPack2(Pipe * sink) const;
	int Write_IsoMapPack3(Pipe * sink) const;
	int Write_IsoMapPack4(Pipe * sink) const;

	// (?) [IsoMapPack] (the first format; the caller 0x4ACE70 gives a
	// straw over the decoded section): an LCWStraw unpacking 0x2000-byte
	// blocks reads from `source`. The 128 x 128 cells from 0,0 (X the
	// faster, as GetCellAt finds them: InvalidCell, given the position,
	// for those the map lacks, and written like any other) are read three
	// times over: each tile index as 2 bytes (0xFFFF first, so the upper
	// half is 0 and a short read keeps what is not read), adjusted
	// (IsometricTileTypeClass::Adjust_Tile_Index); then each SubTileIndex;
	// then each Level. InvalidCell is then constructed afresh. Always
	// true. Named by behavior.
	bool Read_IsoMapPack(Straw * source);

	// (?) [IsoMapPack2] through an LCWStraw, [IsoMapPack4] through an
	// LZOStraw (both unpacking 0x2000-byte blocks), [IsoMapPack3] from
	// `source` itself (read through its vtable): until a 4-byte position
	// reads as the zero cell (the position is cleared before each read,
	// so a source that runs dry ends the list), the cell there (GetCellAt)
	// gets its tile index (4 bytes over 0xFFFF, adjusted), SubTileIndex
	// and Level; for a position the map lacks the 6 bytes are read and
	// dropped. InvalidCell is then constructed afresh. Always true. Named
	// by behavior.
	bool Read_IsoMapPack2(Straw * source);
	bool Read_IsoMapPack3(Straw * source);
	bool Read_IsoMapPack4(Straw * source);

	// (?) [IsoMapPack5], what Write_IsoMapPack5 writes: as
	// Read_IsoMapPack4, through an LZOStraw, each entry also giving
	// IsIceGrowthAllowed (7 bytes dropped for a position the map lacks).
	// Named by behavior.
	bool Read_IsoMapPack5(Straw * source);

	// The cell at a map position, or InvalidCell.
	CellClass * GetCellAt(CellStruct const & cell) const;

	// The cell under a lepton position (X and Y of a CoordStruct), or
	// InvalidCell. YRpp's name; it is GetCellAt for coordinates.
	CellClass * GetTargetCell(Point2D const & leptons) const;

	// (?) Whether the spot of `coords` (CellClass::OccupationBitOfPosition,
	// 0x4810A0, which takes the position in ECX and pops nothing) is free in
	// the cell under `coords` (GetTargetCell on Instance, 0x565730;
	// CellClass::IsSpotFree, 0x481130), among the bridge's occupiers when
	// `alt`. Two arguments (ret 8): `alt` is pushed first and stays on the
	// stack as IsSpotFree's second argument. A __stdcall (ECX is not read).
	// No caller in the executable. Named by behavior.
	static bool IsSpotFreeAt(CoordStruct const & coords, bool alt);

	// Walks every cell of the map diagonal by diagonal: Reset, then Next
	// until the map is exhausted.
	void CellIteratorReset();
	CellClass * CellIteratorNext();

	// The ground height in leptons under a lepton position: the floor
	// height (CellClass::GetFloorHeight) of the cell under it, InvalidCell's
	// (its level) off the map. Looks the cell up on the global map, not
	// `this`.
	int GetZPos(CoordStruct const & coords) const;

	// YRpp's name: the destroyable cliff in `cell` collapses (a railgun
	// shot, TechnoClass::FireRailgun, at [General] CollapseChance).
	void DestroyCliff(CellClass * cell);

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

	// (?) The same walk as IsLocationShrouded with another question:
	// whether the cell under the position (and, at an odd number of
	// levels, its south-eastern neighbour as well) is covered by a gap
	// generator the player sees through (CellClass::unknown_13C above 0);
	// the radar draws such a pixel at half brightness. Named by behavior.
	bool IsLocationGapCovered(CoordStruct const & coords) const;

	// (?) CoordinatesLegal for a lepton position (the cell under it).
	bool CoordinatesLegal(CoordStruct const & coords) const;

	// (?) The index of a cell in the per-cell level/passability array:
	// (MapRect.Width + 1 + MapRect.Height) * y + x. GetLevelAndPassability-
	// Index clamps it to 0 .. ValidMapCellCount - 1. Named by behavior
	// after YRpp's LevelAndPassability.
	int GetLevelAndPassabilityIndexUnchecked(CellStruct const & cell) const;
	int GetLevelAndPassabilityIndex(CellStruct const & cell) const;

	// (?) The zone index (ZoneArrayIndex) of the cell's level/passability
	// entry, the index clamped as in GetLevelAndPassabilityIndex (with no
	// entries, the one before the array). No caller in the executable.
	// Named by behavior.
	unsigned short GetZoneArrayIndex(CellStruct const & cell) const;

	// (?) The middle cell of the 4x4 block at `index` of
	// HouseClass::ThreatPosedEstimates (GetThreatPosedIndex's inverse):
	// (index % 130) * 4 - 2 across, (index / 130) * 4 - 2 down, as
	// shorts. No caller in the executable. Named by behavior.
	static CellStruct * ThreatPosedIndexToCell(CellStruct * result, int index);

	// (?) Whether a house's zones hold `cell`: false for the zero cell and
	// a cell outside the diamond (CoordinatesLegal in line); else each
	// house in turn that is not defeated and has a base centre
	// (GetBaseCenterCoords not the zero coordinates) is asked Which_Zone,
	// its answer stored in `*zone`; the first that is not -1 also stores
	// the house's type's ArrayIndex (+0xB8) in `*houseType` and answers
	// true. No caller in the executable. Named by behavior.
	bool FindHouseZone(CellStruct const & cell, int * houseType, int * zone) const;

	// (?) The object nearest `coords` among those standing in the cell
	// under it and its eight neighbours (in the order 0,0, -1,0, 1,0,
	// 0,-1, 0,1, -1,1, 1,1, 1,-1, -1,-1; a neighbour outside the diamond
	// passed over, one the vector lacks read as InvalidCell): a building
	// by the distance from `coords` to the middle of that cell (passed
	// over beyond 0xB5 leptons), anything else by the distance to its own
	// coordinates (slot 18); a cloaked techno (CloakState 2) the player
	// does not own is passed over; the first of equal distances kept.
	// Null when the nearest lies beyond 0xB5. No caller in the
	// executable. Named by behavior.
	ObjectClass * NearestObject(CoordStruct const & coords) const;

	// (?) The index of the first zone connection from `start` on that has
	// no cell yet and whose straight segment (same X or same Y at both
	// ends) covers `cell` along it within `tolerance` across it; -1 when
	// none. Named by behavior.
	int FindZoneConnection(CellStruct const & cell, int tolerance, int start) const;

	// (?) The cell a position in the visible area's diamond coordinates
	// (column, row relative to VisibleRect) stands for. Named by behavior.
	Point2D * GetCellFromVisibleCoords(Point2D * result, Point2D const * visible) const;

	// (?) The other way round: the visible-area diamond coordinates of a
	// cell, column ((X - Y, plus 1 when MapRect.Width is odd) >> 1, plus
	// Width / 2 truncated, less VisibleRect.X) and row (X + Y - Width -
	// VisibleRect.Y). The second takes and gives cells (the sums cut to
	// shorts). Named by behavior.
	Point2D * GetVisibleCoordsFromCell(Point2D * result, Point2D const * cell) const;
	CellStruct * GetVisibleCoordsFromCell(CellStruct * result, CellStruct const * cell) const;

	// (?) GetCellFromVisibleCoords and GetVisibleCoordsFromCell without the
	// visible area: the diamond coordinates relative to the map's own
	// rectangle (only MapRect.Width is read). The CellStruct forms work in
	// ints and cut the results to shorts; 0x5655C0 is the CellStruct form
	// of GetCellFromVisibleCoords (VisibleRect added). Named by behavior.
	Point2D * GetCellFromRectCoords(Point2D * result, Point2D const * coords) const;
	Point2D * GetRectCoordsFromCell(Point2D * result, Point2D const * cell) const;
	CellStruct * GetCellFromRectCoords(CellStruct * result, CellStruct const * coords) const;
	CellStruct * GetCellFromVisibleCoords(CellStruct * result, CellStruct const * visible) const;
	CellStruct * GetRectCoordsFromCell(CellStruct * result, CellStruct const * cell) const;

	// (?) IsWithinUsableArea's test against `rect` (in VisibleRect's
	// terms) instead of VisibleRect; with `checkLevel` the cell's level
	// (one more on a slope near the top edge) is taken into account, the
	// cell read from the global map. Named by behavior.
	bool IsWithinRect(RectangleStruct const & rect, CellStruct const & cell, bool checkLevel) const;

	// (?) Whether isometric tile `tile` is a cliff piece that stands in the
	// way on `side`: any tile of the cliff set (40 tiles) or of the cliff
	// ramps (20); of the four tiles of each waterfall set, the middle two
	// always, the first and last unless `side` is one the set leaves open
	// (east 0 and 4, west 1 and 3, south 0 and 1, north 2 and 3). A
	// fastcall without `this`. Named by behavior.
	static bool IsCliffTile(int tile, int side);

	// (?) Whether isometric tile `tile` is one of the 42 shore pieces
	// (IsometricTileTypeClass::ShorePieces on). A fastcall without `this`
	// (dead: no caller reaches it). Named by behavior.
	static bool IsShoreTile(int tile);

	// (?) Whether every cell of `rect` (X, Y, Width, Height in cells; off
	// the map InvalidCell, which gets the position) is Water or Beach
	// (Passability +0x4C 4 or 3). True for an empty rectangle. Named by
	// behavior.
	static bool IsAllWater(RectangleStruct const & rect);

	// (?) Adds to `spots` the cells, ring by ring around `center` (radius
	// 1 to `radius`; up to `most` cells, the ring being finished), in zone
	// `zone` of `movementZone` (no bridge) whose `width` x `height` block
	// is all Water or Beach. In a ring, for each i from -r to r: (X + r,
	// Y + i) and (X - r, Y + i), then, but at the corners, (X + i, Y + r)
	// and (X + i, Y - r). Named by behavior (src/map/mapwaterspots.cpp).
	void FindWaterSpots(CellStruct const * center, int radius, int most, MovementZone movementZone, int zone,
		DynamicVectorClass<CellStruct> * spots, int width, int height) const;

	// (?) Whether any cell of the square of `radius` cells around `center`
	// (the global map's; off the map InvalidCell, which gets the position)
	// has an object (FirstObject +0xE4). Named by behavior.
	static bool AnyObjectNear(CellStruct const & center, int radius);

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
	// The lower range's members these two use: CellClass::AddContent(
	// ObjectClass *, bool) 0x47E8A0, CellClass::RecalcAttributes(int)
	// 0x47D2B0, CellClass::OccupyHeightsCoveringMe (+0x100, int),
	// BuildingTypeClass::OccupyHeight (+0xEF8, int), CanHideThings
	// (+0x1766, bool), RemoveOccupy (+0x1624, Point2D[8]), AddOccupy
	// (+0x1664, Point2D[8]).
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

	// (?) The position one step in `direction` (0..7, the lepton offsets
	// of Unsorted::AdjacentCoord) from `coords`, as high over the ground
	// as `coords` is: the ground height there (GetZPos) plus `coords`'s
	// height over the ground under it (GetZPos of `coords`, asked first).
	// Named by behavior (a __fastcall helper, `result` in ecx).
	static CoordStruct * AdjacentCoordsAtHeight(CoordStruct & result, CoordStruct const & coords, int direction);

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

	// RevealArea2's walk with another reveal: with fogOnly the same fog
	// lifting (DisplayClass::MapCellFoggedness of a mapped cell not
	// revealed all over); otherwise a cell not yet mapped, free of fog and
	// revealed all over is uncovered, unless noUnshroud (?), through
	// RadarClass::RevealFogShroud (increase false) with throughRadar (?),
	// else by CellClass::Unshroud. After the walk (not after the early
	// returns) RevealArea3 recomputes the shroud pictures within radius + 3
	// of the moved centre. YRpp types the fourth parameter CellStruct; the
	// executable reads only its low byte (outerRingsOnly, as in
	// RevealArea2) and reuses the slot for a flag.
	// (?) RevealArea1 with throughRadar set, for the seven arguments after
	// two the wrapper takes and drops (`ret 0x24`, no caller). Named by
	// behavior.
	void RevealArea1_Through_Radar(int unused1, int unused2, CoordStruct const * coords, int radius,
		HouseClass * house, bool outerRingsOnly, bool noUnshroud, bool fogOnly, bool heightCheck);

	void RevealArea1(CoordStruct const * coords, int radius, HouseClass * house, bool outerRingsOnly,
		bool noUnshroud, bool fogOnly, bool heightCheck, bool throughRadar);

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

	// Centres the view (TacticalClass::SetTacticalPosition) on the selected
	// objects (ObjectClass::CurrentObjects, their Location read directly):
	// their average position, divided per axis with the sums wrapping and
	// the quotients truncated. With three or more the one farthest from
	// that average (Math::Length, strictly farther than the ones before, so
	// the first of equals) is left out and the others' sum divided by
	// count - 1; when none is farther than 0 the left-out position is
	// (0, 0, 0) and nothing is taken off the sum (quirk kept). Nothing
	// selected: nothing. `this` is not read.
	void CenterMap();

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
	// (damage in ECX, warhead in EDX); static as in YRpp. The executable
	// reads a null warhead's CombatLightSize when forced (a fault; FIX
	// CombatLightNoWarhead gives it none).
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

	// The damage of an explosion at `coords` dealt to everything around
	// (YRpp's name and signature; a __fastcall free function in the
	// executable with the coordinates in ECX and the damage in EDX).
	// Missed for no damage, an Inert scenario or no warhead. The reach is
	// CellSpread x 256 leptons.
	//  - An explosion above the ground lists the aircraft within
	//    CellSpread cells (AircraftTrackerClass) that are in reach.
	//  - On a bridge cell a blast more than half a bridge height above the
	//    ground strikes what is on the bridge (the cells' AltObject lists).
	//  - Every cell within CellSpread + 0.99 cells (the spread table): ore
	//    that reacts loses a tenth of the damage (with `affectsTiberium`;
	//    an overlay that is Tiberium needs a Tiberium warhead); a wall is
	//    damaged by a Wall warhead, or a Wood one for armor 6, and goes at
	//    once for a WallAbsoluteDestroyer; then the cell's objects are
	//    listed with their distance: not the source (unless its type has
	//    DamageSelf, or for the crush warhead), not the rules' harvesters
	//    under HarvesterImmune. A building's distance is that of the cell
	//    reached (0 in the blast's own cell unless the blast is more than
	//    two levels above it).
	//  - A blast of at most half a cell that finds an iron-curtained (not
	//    force-shielded) techno within 0x55 leptons, in its own cell or in
	//    the air, is Nullified: only the iron-curtained take it.
	//  - Everything listed that is alive, on the map and in reach receives
	//    the damage (slot 91) with its distance; an aircraft in the air
	//    counts as half as far; InvisibleInGame buildings are passed over.
	//  - A Rocker warhead rocks the technos within three cells (slot 246).
	//  - With DestroyableBridges a Wall warhead damages the bridge at the
	//    cell (DamageBridgeAt for the high ones, DamageWoodBridge /
	//    DamageConcreteBridge for the low ones) when the hit counts: always
	//    for the ion cannon's warhead, else when a number drawn from 1 to
	//    BridgeStrength is below the damage.
	//  - A barrel overlay (Explodes) goes off with its own blast, and the
	//    warhead's Particle system is started.
	// Hit when anything received damage, else Missed.
	static DamageAreaResult DamageArea(CoordStruct const & coords, int damage, TechnoClass * source,
		WarheadTypeClass * warhead, bool affectsTiberium, HouseClass * sourceHouse);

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

	// The cost class of each PassabilityType (column) for each MovementZone
	// (row): 1 where that kind of mover passes, 2 or 3 where it does not
	// (YRpp's name; the table at 0x82A594, copied from the executable's
	// data).
	static int const MovementAdjustArray[13][8]; // 0x82A594

	// (?) The zone the flood fill last linked the zone being filled with,
	// so that a run of cells along one neighbour searches the table once.
	// Update_Pathfinding_1 and RebuildSubzones clear it before each fill.
	// Named by behavior.
	static unsigned LastConnectedZone; // 0xABDE8C

	// (?) The bucket of unknown_pointer_14 (and of unknown_80) that holds
	// the pair of zones `first` and `second`: the low four bits of each.
	// In line everywhere in the executable. Named by behavior.
	static unsigned ZoneConnectionBucket(unsigned first, unsigned second)
	{
		return (first & 0xF) << 4 | (second & 0xF);
	}

	// (?) Gives the cells of one zone the number `zone` (its low 16 bits),
	// starting at the entry `start` of LevelAndPassability, whose
	// ZoneArrayIndex must be 0: a scan-line flood fill over entries of
	// start's CellPassability. Along the row it runs left while each level
	// is within 1 of the one before, then right from `start` again while
	// each level is within 3 (so written in the executable); the rows
	// above and below are then walked from one entry left of the run to
	// one right of it, and every unnumbered entry of the same kind whose
	// level is within 1 of its neighbour in the run (the one diagonally
	// right of it, except at the right end) is filled in turn. An entry
	// that already has another number, at a level within 1 (any level for
	// kind 6, Impassable), is recorded as touching: an entry (other << 16
	// | zone) of unknown_pointer_14 unless it is there already;
	// LastConnectedZone then skips that neighbour until another one comes
	// up. Answers the number of cells of this row's run plus those of the
	// rows filled from it; `runLength` receives how far the run reaches
	// right of `start`. The row length is this map's MapRect.Width +
	// Height + 1. An entry outside the array (which the original reads,
	// and would write) counts as one of no kind and no zone. Named by
	// behavior.
	int FloodZone(CellLevelPassabilityStruct * start, unsigned zone, int * runLength);

	// Numbers the zones anew: empties unknown_pointer_14 and frees
	// MovementZones, clears every ZoneArrayIndex, then flood-fills
	// (FloodZone) each entry that is not OutsideMap and has no number yet,
	// counting from 1; somecount_4C is the next unused number. Each
	// ZoneConnections entry whose unknown_bool_08 is set links the zones
	// of its two ends. Then, for each of the 13 MovementZones, a table of
	// somecount_4C words is made: 1 for a zone whose kind that mover
	// cannot pass (MovementAdjustArray other than 1), otherwise a group
	// number from 2 up shared by the passable zones that are linked
	// through other passable zones; entry 0 is 0xFFFF. Answers the number
	// of the zone with the most cells of the fills' own counts (0xFFFFFFFF
	// with no zone); YRpp declares no result.
	unsigned Update_Pathfinding_1();

	// The ground of the cells listed changed (YRpp's name): going from the
	// last to the first, every cell inside the usable area has its
	// bottom-level subzone number cleared and is worked out afresh
	// (CellClass::RecalcAttributes(-1)); then, again from the last, the
	// subzones are recalculated (RecalculateSubZones) around every such
	// cell whose number is still 0: a recalculation numbers the cells
	// around it too, so neighbours are done once.
	void Update_Pathfinding_2(DynamicVectorClass<CellStruct> const & cells);

	// (?) Update_Pathfinding_2 for every cell of a rectangle of cells
	// (X, Y, Width, Height in cells), listed column by column. Named by
	// behavior.
	void Update_Pathfinding_In(RectangleStruct const & cells);

	// Called when what stands at `cell` has gone (YRpp: "when the wall HAS
	// been removed"). Nothing happens for an OutsideMap entry. Otherwise
	// the eight neighbours are looked at, north first and clockwise: at
	// the first Passable one the walk stops, and the entry takes that
	// neighbour's zone when it is Passable itself and the neighbours' zone
	// groups (MovementZones[0], OutsideMap neighbours left out) change
	// fewer than four times around the ring, counted from group 0xFFFF's
	// zone 0. In every other case the zones are numbered anew
	// (Update_Pathfinding_1). The entry is this map's; the neighbours' row
	// length is the global map's. The executable reads the neighbours
	// unchecked (an entry at the array's edge reads the memory around it;
	// FIX ResetZonesRingBound counts such a neighbour as OutsideMap) and
	// the zone groups through a null MovementZones[0] (a fault; FIX
	// ResetZonesNoGroups numbers the zones anew).
	void ResetZones(CellStruct const & cell);

	// Called when what stands at `cell` has changed but not gone. As
	// ResetZones, except that the neighbour looked for is the first whose
	// CellPassability is the entry's own, and the entry need not be
	// Passable to take its zone.
	void RecalculateZones(CellStruct const & cell);

	// (?) Adds `object` to bucket `bucket` of `table` unless an entry with
	// its key is there. Answers false only when the key was there: a
	// bucket that is full and cannot grow drops the entry and still
	// answers true. A __thiscall of the table in the executable. Named by
	// behavior.
	static bool AddSubzoneConnection(HashTable<unsigned, SubzoneConnectionStruct> * table, int bucket,
		HashObject<unsigned, SubzoneConnectionStruct> const * object);

	// (?) Gives the cells of one subzone of level `level` (0 to 2) the
	// number `subzone`: FloodZone's scan-line fill over
	// LevelAndPassabilityStruct2pointer_70, with these differences. The
	// entries filled are those whose zone (word_0[3]) is start's and whose
	// word_0[level] is 0; `bounds` (X, Y, Width, Height in cells) keeps the
	// fill inside one block: the run stops at its left and right edges and
	// rows outside it are not entered; both walks along the row allow one
	// level of difference, and the entries of the rows above and below
	// are compared with the one straight below (above) them, the first
	// and the last with the one diagonally inside. `position` is start's
	// cell. An entry that has another number (above 0 at the two ends of
	// the run, any other than 0 in the rows) at a level within 1 is
	// recorded as touching in unknown_80[level] (key and number (other <<
	// 16 | subzone)) when both it and the cell beside it in the run's row
	// are within the usable area (IsWithinUsableArea with the level
	// check); in the rows above and below, an entry outside the block's
	// columns gets unknown_byte_4 set. The last neighbour linked is kept
	// in a local of each call, not in LastConnectedZone. Answers how far
	// the run reaches right of `start`. Named by behavior.
	int FloodSubzone(LevelAndPassabilityStruct2 * start, int level, unsigned subzone, RectangleStruct const * bounds,
		CellStruct const * position);

	// (?) Floods the subzone of `cell` on path-finder level `level` as
	// `foot` could move through it: from cell to neighbour (all eight
	// facings) within the subzone, passing over a neighbour `foot` finds
	// occupied (slot 107) whose ground its MovementZone passes (adjust
	// class 1). The other non-zero subzones met at the edge are noted.
	// True when the check after the flood finds part of the block not
	// reached (see the quirk in the body); otherwise false, with every
	// neighbour of the subzone (SubzoneTracking) that the flood did not
	// meet added to `neighbours`. Named by behavior.
	bool FloodSubzone(CellClass * cell, int level, DynamicVectorClass<unsigned short> & neighbours, FootClass * foot);

	// (?) FloodSubzone's scratch: the cells of the block reached, by
	// [x & mask][y & mask] (the block of level n is 2 << n cells square),
	// and the cells still to spread from (room for 248 up to the grid; a
	// flood pushes a cell only once it is marked, so 64 at most). Named
	// by behavior.
	static unsigned char FloodSubzoneReached[8][8]; // 0xABDE48
	static CellClass * FloodSubzoneStack[63];      // 0xABDA68 (0xFC bytes: ShoreOffsets is at 0xABDB64)

	// (?) The threat `house` meets stepping from subzone `from` to subzone
	// `to` of path-finder level `level`: 0 at level 0 (and any other); at
	// level 1 the estimate of the block the target subzone was started
	// from (ThreatPosedEstimates at its unknown_dword_20); at level 2 the
	// mean of two estimates read around both subzones' blocks, towards
	// each other (see the body). The map (ECX) is not read. Named by
	// behavior.
	int ZoneThreat(HouseClass * house, int level, unsigned from, unsigned to) const;

	// (?) The corners of a 4 x 4 block of cells, in cells: {0, 0},
	// {4, 0}, {0, 4}, {4, 4} (the static initializer 0x585EE0). Named by
	// behavior.
	static CellStruct ThreatBlockCorners[4]; // 0xABD460

	// (?) For each of the eight directions from one level-2 subzone to
	// another, the two corners (ThreatBlockCorners) ZoneThreat reads
	// around the first ([0], 0x82A984) and around the second ([1],
	// 0x82A9C4); copied from the executable's data. Named by behavior.
	static int const ThreatCornerPairs[2][8][2]; // 0x82A984

	// (?) Links, at level `level`, the subzones a zone connection (a
	// bridge or a tunnel) joins: the subzones of its two ends, and those
	// of the cells on either side of each end. For a bridge the sides are
	// the cells across the bridge's direction (a table by tile, 0x82A944);
	// for a tunnel they are the cells left and right of the entrance and
	// where their own tunnels lead. Nothing happens when a side cell of a
	// tunnel has no tunnel. A connection whose first cell is neither a
	// bridge tile nor a tunnel entrance does nothing (the original reads
	// through the null tube). Named by behavior.
	void LinkSubzonesAcross(ZoneConnectionClass const * connection, int level);

	// (?) Numbers the subzones of level `level` anew over the whole map:
	// unknown_80[level] is emptied, every entry's word_0[level] cleared and
	// its zone and level copied from LevelAndPassability; subzone 0 is an
	// OutsideMap placeholder; then every entry that is not OutsideMap and
	// has no number is filled (FloodSubzone) within the block of 2 << level
	// cells a side it lies in, each new subzone recording the subzone of
	// the level above at its first cell (0 for the top level), its
	// PassabilityType and the threat index of its first cell. The zone
	// connections are linked (LinkSubzonesAcross) and every pair of
	// unknown_80[level] is entered in both subzones' neighbour lists.
	// unknown_74[level] is the next unused number. SubzoneTracking[level]
	// must be empty. Named by behavior.
	void RebuildSubzones(int level);

	// (?) Makes the path finder's view of the map anew for MapRect: the
	// per-cell tables LevelAndPassability and
	// LevelAndPassabilityStruct2pointer_70 are freed (operator delete) and
	// allocated again for ValidMapCellCount = (Width + 1 + Height) squared
	// entries, each level/passability entry made OutsideMap (7) at level 0;
	// the path finder is sized for MapRect (AStarClass::SetMapDimensions);
	// each level's SubzoneTracking grows by Width * Height * 4 / 4, / 16
	// and / 64 entries; then every cell is set up (Overpass, without
	// adjusting the ore), the zone connections rebuilt, the zones numbered
	// (Update_Pathfinding_1) and, from the top level down, each level's
	// SubzoneTracking emptied and its subzones numbered (RebuildSubzones);
	// last the path finder's per-level tables are made
	// (AStarClass::AllocateLevelTables). Called from 0x567092 and
	// 0x5670E2. Named by behavior.
	//
	// The executable leaves the new entries' other bytes (ZoneArrayIndex,
	// the second table) as the allocator gives them; they are zero here
	// (the calls after fill all of them but LevelAndPassabilityStruct2's
	// field_9). A failed allocation of the first table leaves it null; of
	// the second, null too (the executable goes on writing through it).
	void InitPathfinding();

	// MapClass's slot 5 (One_Time, 0x565800): the GScreen part's
	// One_Time; MaxWidth and MaxHeight 0x200 and MaxNumCells 0x40000; the
	// cell vector made (AllocateCells, slot 22); a zone connection table
	// (unknown_pointer_14) made when there is none: 0x100 buckets, each
	// growing by 20, the table's growth step 20 and its hash function
	// ZoneConnectionHash; then for each level its SubzoneTracking emptied
	// and a new subzone connection table of the same shape put in
	// unknown_80 (one already there is not freed); last the 13
	// MovementZones pointers cleared (not freed). When the buckets cannot
	// be had the executable writes each bucket's growth step through the
	// null block (FIX MapZoneTableNoBuckets: the table keeps none).
	void One_Time();

	// The hash function the connection tables carry (the code at
	// 0x56CB80): the key's bits 12 to 15 or-ed with its bits 0 to 3. The
	// converted code picks buckets by ZoneConnectionBucket and never calls
	// it.
	static unsigned ZoneConnectionHash(unsigned const & key);

	// (?) Frees what the zones and the ore keep (the game's shutdown,
	// 0x6BE567): the 13 MovementZones tables, the zone connection table
	// (its buckets, then itself), and for each level its SubzoneTracking
	// emptied and its subzone connection table freed the same way; all
	// become null. Then the veinhole monsters and their growth data
	// (VeinholeMonsterClass::DeleteAll, DeleteVeinholeGrowthData) and the
	// ore's spread and growth queues (TiberiumClass::FreeAllSpreadLogic,
	// FreeAllGrowthLogic). The tables must have been made with new (the
	// buckets with new[]). Named by behavior.
	void FreeZoneTables();

	// Called when the passability of `cell` changed. Nothing happens for a
	// cell outside the usable area. For each level, top first: the block
	// of 2 << level cells a side the cell lies in is taken; unknown_80 of
	// the level is emptied; every cell of the block loses its number and
	// takes its zone again; each subzone the block's cells were in leaves
	// its neighbours' lists and forgets its own (its entry stays, unused);
	// the block's usable cells that are not OutsideMap are numbered anew
	// (FloodSubzone) from the level's next number, each new subzone
	// appended with the fields RebuildSubzones gives; the open zone
	// connections with an end in the block are linked again
	// (LinkSubzonesAcross) and the level's pairs entered in the neighbour
	// lists. Last, in the 8 x 8 block of the cell, the subzones of the two
	// lower levels take the number of the subzone above them, and the path
	// finder's tables are sized anew (AStarClass::AllocateLevelTables). A
	// full rebuild of all three levels (RebuildSubzones) is written for a
	// count the code cannot reach; see the function.
	void RecalculateSubZones(CellStruct const & cell);

	// Puts a powerup crate near `cell` (YRpp's name): a free place for one
	// cell is looked for (NearByLocation: afloat when `cell` is water, on
	// foot otherwise; any zone, bridges allowed), the first crate of
	// Crates that lies nowhere is put there (Crate::Place) and, unless
	// `powerup` is 0x14, the overlay's frame set to the powerup's number.
	// False when all 256 crates are in use or the crate could not be put.
	// The place is looked for even when no crate is free.
	bool PlacePowerupCrate(CellStruct cell, int powerup);

	// (?) Puts the first crate of Crates that lies nowhere at a random
	// place: up to 1000 times a cell inside MapCoordBounds is drawn (X then
	// Y, ScenarioClass's Random), a free place near it looked for as
	// PlacePowerupCrate does, and the crate put there (Crate::Place). False
	// when no crate is free (nothing drawn) or every try failed. Named by
	// behavior.
	bool PlaceRandomCrate();

	// (?) The cell nearest `cell` inside the usable area, for a cell that
	// is outside it: past the left or right edge it is first moved along
	// its screen row by half the overshoot (rounded toward zero); then,
	// above the top edge, it steps down the screen (X and Y one more each)
	// until IsWithinUsableArea (with the level check) accepts it, and
	// below the bottom edge up the screen likewise. A cell between the top
	// and bottom edges is answered as the first step left it. The level of
	// the cell (the global map's) raises the edges as in
	// IsWithinUsableArea. Returns `result`. Named by behavior.
	CellStruct * ClampToUsableArea(CellStruct * result, CellStruct const * cell) const;

	// The nearest place to `position` where a block of `spaceSizeX` by
	// `spaceSizeY` cells is free for something moving as `speedType` in
	// zone `zone` (0xFFFF reads as -1, any) by `movementZone`
	// (IsBlockClearToMove; with `disallowOverlay` a cell with an overlay
	// fails), inside the usable area. Rings of cells around the position
	// are searched outward, up to MapRect.Width + Height rings and at most
	// 32, and at most 24 places are collected; the search stops after the
	// first ring that gave a place in sight (one no higher ground is drawn
	// over, TacticalClass::GetCoveringCell; with `alt`, the bridge level,
	// any place counts). Options (YRpp's names where it has them):
	//   sameLevel (?)       the place is within one level of the position
	//                       (bridge heads count four levels up);
	//   requireBurrowable   CellClass::CanBurrowHere;
	//   allowBridge         without it a bridge-head cell is refused;
	//   southEastOnly (?)   only the bottom row and the east column of each
	//                       ring are searched;
	//   buildable           IsAreaFree for the block.
	// Of the places found, those in sight are preferred. With `closeTo`
	// the zero cell, one is picked by the frame number; otherwise the one
	// nearest `closeTo`. The zero cell when nothing was found. Returns
	// &result.
	CellStruct * NearByLocation(CellStruct & result, CellStruct const & position, int speedType, int zone,
		MovementZone movementZone, bool alt, int spaceSizeX, int spaceSizeY, bool disallowOverlay, bool sameLevel,
		bool requireBurrowable, bool allowBridge, CellStruct const & closeTo, bool southEastOnly, bool buildable) const;

	// A cell on the edge of the map, just outside the usable area, from
	// which something moving as `speedType` can come in or go out (YRpp's
	// name; map/mapsearch.cpp). Edges are numbered as HouseClass's (0
	// north, 1 east, 2 south, 3 west; -1 reads as 0). The cell to start
	// from is `current`, else `fallback` (the zero cell 0x8A03F8 counts as
	// none). With `validate` and a start, the start's zone for
	// `movementZone` (GetMovementZoneType, bridge) is the zone the inner
	// cell must be in.
	//   With no start the edge is the one asked for, and the walk starts
	//   at a random place along it (the scenario's generator: 1 .. the
	//   edge's length, less one; the west edge draws 0 .. 2 x Height, so
	//   it may start one before the first row).
	//   With a start, the edge asked for is ignored: the start's position
	//   in the visible area's diamond coordinates (GetVisibleCoordsFromCell,
	//   already relative to VisibleRect) is measured again against
	//   VisibleRect (VisibleRect.X and twice VisibleRect.Y are taken off
	//   once more: quirk kept); when it is nearer a side (twice the column
	//   distance under the row distance) the west edge (column -1) or the
	//   east edge (column Width) is used, else the north edge (row -1) or
	//   the south edge, and the walk starts level with the start.
	// West, east and north are walked along their whole length, wrapping,
	// and the first edge cell outside the usable area (IsWithinUsableArea
	// with the level check) whose neighbour one step inward passes
	// IsEdgeCellClear is the answer. The south edge collects, for each
	// column, the first of 15 rows from 2 x Height down that passes (the
	// start cell itself standing for the inner cell), in a
	// DynamicVectorClass<CellStruct>; with no start one of them at random,
	// else the nearest to the start (Math::sqrt, truncated to a short; the
	// first of equal ones). When nothing is found the answer is the cell
	// at visible coordinates (1, Width / 2) (GetCellFromVisibleCoords),
	// except on the south edge, which answers the zero cell. Writes the
	// cell to `result` and returns it.
	CellStruct * PickCellOnEdge(CellStruct * result, int edge, CellStruct const & current, CellStruct const & fallback,
		int speedType, bool validate, MovementZone movementZone) const;

	// (?) PickCellOnEdge's test of an edge cell and the cell inside it:
	// any pair for a Winged object (speed type 4); otherwise the edge cell
	// is clear for `speedType` (CellClass::IsClearToMove, infantry and
	// vehicles ignored, any zone, movement zone 0, any level, bridges
	// counted), the inner cell likewise in zone `zone` for `movementZone`,
	// and neither has a techno in it (CellClass::FindTechnoNearestTo the
	// corner, off the bridge). Named by behavior.
	bool IsEdgeCellClear(CellStruct const & edge, CellStruct const & inner, int speedType, int zone,
		MovementZone movementZone) const;

	// ---- Low bridges (map/mapbridges.cpp) ----
	//
	// A low bridge is three cells wide and made of overlays: the wood kind
	// uses overlays 0x4A to 0x65, the concrete kind 0xCD to 0xE8 (the same
	// numbers 0x83 higher). Counted from the kind's first overlay: 0 to 8
	// are sections of a bridge along X, 9 to 17 of one along Y; 18 to 21
	// the two ends of a bridge along X (whole and damaged each), 22 to 25
	// of one along Y; 26 and 27 a destroyed section along X and Y. The
	// executable has every function below four times, per kind and per
	// direction. All names are chosen by behavior.

	// (?) What the sections either side of the section at `cell` (along
	// the bridge) are, as four bits. "Ahead" is toward higher X, or toward
	// lower Y. 1: the section ahead is one of the pictures 4, 6, 8 or the
	// damaged first end; 2: it is picture 7 or destroyed. 4: the section
	// behind is picture 5, 6, 7 or the damaged second end (answered at
	// once); 8: it is picture 8 or destroyed. __thiscall functions of the
	// cell in the executable.
	static int WoodBridgeStateX(CellStruct const * cell);
	static int WoodBridgeStateY(CellStruct const * cell);
	static int ConcreteBridgeStateX(CellStruct const * cell);
	static int ConcreteBridgeStateY(CellStruct const * cell);

	// (?) Whether `cell` is the end piece of a low bridge going in
	// `direction` (2 or 4; any other answers false), as the bridge
	// destruction walks ask it. `bridgeTile` is what those callers pass:
	// the cell's IsoTileTypeIndex (+0x38) less the first bridge tile
	// (0xAA0E28) plus 1. Direction 2: one of the two BridgeBottomRight
	// tiles or the four from BridgeMiddle1, at the cell of the tile
	// numbered 4 (CellClass +0x11A); direction 4: the BridgeBottomLeft ones
	// or the four from BridgeMiddle2, at the cell numbered 2. A
	// register-called helper (tile in ECX, direction in EDX).
	static bool IsBridgeEndCell(int bridgeTile, int direction, CellClass const * cell);

	// (?) Whether `cell` is a head piece of a low bridge, the other end
	// from IsBridgeEndCell: a BridgeTopRight tile at its cell 12, one of
	// the four from BridgeMiddle1 at cell 4, a BridgeTopLeft tile at cell
	// 8, or one of the four from BridgeMiddle2 at cell 2. `bridgeTile` is
	// as for IsBridgeEndCell.
	static bool IsBridgeStartCell(int bridgeTile, CellClass const * cell);

	// (?) The section whose middle cell is `cell` (and the cells either
	// side of it across the bridge) takes the picture that fits its
	// neighbours' state: by a table for a section (1: 5, 2: 8, 4: 4, 5: 6,
	// 6: 8, 8 and 9: 7, 10: destroyed; the other states no overlay at
	// all), the damaged picture for a whole end. Nothing for a cell
	// without an overlay of the kind, for state 0 and for a section that
	// has the picture already. The cells are redrawn and worked out afresh
	// (CellClass::RecalcAttributes); what cannot stay on them is killed
	// (CellClass::KillStranded, jumpjets too when the section is now
	// destroyed, in which case the radar is told as well).
	void AdjustWoodBridgeSectionX(CellStruct const * cell);
	void AdjustWoodBridgeSectionY(CellStruct const * cell);
	void AdjustConcreteBridgeSectionX(CellStruct const * cell);
	void AdjustConcreteBridgeSectionY(CellStruct const * cell);

	// (?) Tells the tags of the cells from `from` to `to` (the second not
	// included; a row when both have the same Y, else a column; walked
	// from the lower end) that their bridge went: event 0x1F on each
	// cell's tag and on the tags of three cells beside it (a row: the
	// cell below and the two above; a column: the cell east and the two
	// west). See the function for the ends of a column.
	void RaiseBridgeEvents(CellStruct from, CellStruct to);

	// (?) RaiseBridgeEvents for the whole bridge through `cell`: from the
	// last cell with an overlay of the kind toward lower coordinates to
	// the last toward higher ones.
	void RaiseWoodBridgeEventsX(CellStruct cell);
	void RaiseWoodBridgeEventsY(CellStruct cell);
	void RaiseConcreteBridgeEventsX(CellStruct cell);
	void RaiseConcreteBridgeEventsY(CellStruct cell);

	// (?) The section whose middle cell is `cell` takes a hit: a whole
	// first end becomes the damaged one and the section behind it adjusts;
	// a whole second end likewise with the section ahead; a section below
	// picture 6 becomes picture 6, pictures 6 to 8 are destroyed, in both
	// cases with both neighbouring sections adjusting; anything above
	// picture 8 is left alone (false). A destroyed section tells the radar
	// and the bridge's tags (Raise...BridgeEvents), has the zones numbered
	// anew (Update_Pathfinding_1) and the 3 x 3 cells around it worked out
	// again (Update_Pathfinding_In). The cells are redrawn, worked out
	// afresh and cleared of what cannot stay. True when the section was
	// destroyed. Quirk kept: the concrete Y function always kills
	// jumpjets over the cells; the other three only for a destroyed
	// section.
	bool DestroyWoodBridgeSectionX(CellStruct const * cell);
	bool DestroyWoodBridgeSectionY(CellStruct const * cell);
	bool DestroyConcreteBridgeSectionX(CellStruct const * cell);
	bool DestroyConcreteBridgeSectionY(CellStruct const * cell);

	// (?) A hit on a cell of a low bridge of the kind: the overlay there
	// says which way the bridge runs; the section's middle cell is found
	// (the cell after `cell` across the bridge when the one before has no
	// bridge; the one before when the one two before has bridge as well;
	// else `cell`) and takes the hit (Destroy...BridgeSection). False for
	// a cell without an overlay of the kind.
	bool DamageWoodBridge(CellStruct const * cell);
	bool DamageConcreteBridge(CellStruct const * cell);

	// (?) A low bridge of the kind blown up from the middle of the bridge
	// through `cell` (its section's middle cell): four sections toward
	// the bridge's longer side (higher coordinates when both are as
	// long), each, unless gone already, with an explosion over its three
	// cells across (one of the rules' BridgeExplosions, after 1 to 5
	// frames, within 25 leptons of the cell's centre), then hit
	// (Damage...Bridge) until destroyed, three hits at most; the walk ends
	// at the bridge's end. Then the zones are made afresh
	// (Update_Pathfinding_1) and the view's field_D7C set.
	void DemolishWoodBridgeX(CellStruct const * cell);
	void DemolishWoodBridgeY(CellStruct const * cell);
	void DemolishConcreteBridgeX(CellStruct const * cell);
	void DemolishConcreteBridgeY(CellStruct const * cell);
	// (?) The bridge of the kind whose overlay is at `cell`: which way it
	// runs says which of the two above, from the middle cell of the
	// section across (as DamageWoodBridge finds it). Nothing for a cell
	// without an overlay of the kind.
	void DemolishWoodBridge(CellStruct const * cell);
	void DemolishConcreteBridge(CellStruct const * cell);
	// (?) The low bridge of the kind through `cell` made whole: from its
	// first cell toward lower coordinates, each section while it has an
	// overlay of the kind: a broken or destroyed section takes one of the
	// four whole pictures (drawn from the map generator's random numbers)
	// and its three cells are worked out again (Update_Pathfinding_In,
	// after the zones are numbered anew), a damaged end the whole end.
	// What changed is redrawn, a destroyed section queued on the radar,
	// and the cells worked out afresh and cleared (KillStranded, false).
	void RestoreWoodBridgeX(CellStruct const * cell);
	void RestoreWoodBridgeY(CellStruct const * cell);
	void RestoreConcreteBridgeX(CellStruct const * cell);
	void RestoreConcreteBridgeY(CellStruct const * cell);
	// (?) The bridge of the kind whose overlay is at `cell` made whole by
	// one of the two above, from the middle cell of the section across (as
	// DemolishWoodBridge finds it). Nothing for a cell without an overlay
	// of the kind. Called by RepairWoodBridgeAt / RepairConcreteBridgeAt.
	void RestoreWoodBridge(CellStruct const * cell);
	void RestoreConcreteBridge(CellStruct const * cell);
	// YRpp's names: a bridge repair hut's bomb went off at `cell`. A low
	// bridge of the kind within two cells is demolished (the first found
	// by columns of X from the west, each from the north). Otherwise a
	// high bridge at the cell or up to three cells away (a head or body
	// cell; the eight directions from the north round): from its owner
	// cell (or two cells before the end of a body) toward the north (the
	// west for 0x800) while on the map to the tile cell that starts the
	// bridge (the kind's tile set), which takes hits (DamageBridgeAt)
	// until one counts, three at most; then back to the cell that ends the
	// bridge, and the cell before it the same; the bridges beside are
	// checked (CollapseBridgeNear, the concrete one's for both kinds) and
	// the view's field_D7C set. In any case once a high bridge is found
	// the zones are made afresh (Update_Pathfinding_1).
	void DestroyWoodBridgeAt(CellStruct const & cell);
	void DestroyConcreteBridgeAt(CellStruct const & cell);

	// (?) The high bridges (the tile kind; map/maphighbridges.cpp has the
	// tile and overlay-frame numbering). All named by behavior; "Wood" is
	// the wood bridge set, the plain name the concrete one.
	//
	// Weaken...: the piece next to `cell` in `direction` shows damage on
	// the side toward it: an owner cell's overlay frame steps on, a head
	// tile gets flag 0x2000 (SetTileFlag2000), a middle piece that is
	// whole or damaged on the other side gets this side's damage
	// (ReplaceTile). BottomRight / TopLeft are the near and far side of a
	// bridge along X, BottomLeft / TopRight of one along Y.
	void WeakenWoodBridgeBottomRight(CellStruct const * cell, int direction);
	void WeakenWoodBridgeTopLeft(CellStruct const * cell, int direction);
	void WeakenWoodBridgeBottomLeft(CellStruct const * cell, int direction);
	void WeakenWoodBridgeTopRight(CellStruct const * cell, int direction);
	void WeakenBridgeBottomRight(CellStruct const * cell, int direction);
	void WeakenBridgeTopLeft(CellStruct const * cell, int direction);
	void WeakenBridgeBottomLeft(CellStruct const * cell, int direction);
	void WeakenBridgeTopRight(CellStruct const * cell, int direction);
	// Break...: the piece next to `cell` in `direction` breaks on the
	// side toward it. An owner cell's overlay frame steps to "broken on
	// this side"; one broken on the other side already comes down (the
	// break runs on to the next piece, the span is laid down, the overlay
	// removed). A head tile gets flag 0x2000; a middle piece that is whole
	// or damaged on the other side becomes damaged on both; one damaged on
	// both is destroyed: the break runs on, the three cells across blow
	// up (CellClass::BlowUpBridge) and the tile becomes the gap.
	void BreakWoodBridgeBottomRight(CellStruct const * cell, int direction);
	void BreakWoodBridgeTopLeft(CellStruct const * cell, int direction);
	void BreakWoodBridgeBottomLeft(CellStruct const * cell, int direction);
	void BreakWoodBridgeTopRight(CellStruct const * cell, int direction);
	void BreakBridgeBottomRight(CellStruct const * cell, int direction);
	void BreakBridgeTopLeft(CellStruct const * cell, int direction);
	void BreakBridgeBottomLeft(CellStruct const * cell, int direction);
	void BreakBridgeTopRight(CellStruct const * cell, int direction);
	// Collapse...Span: from `cell` in `direction` (2 along X, 4 along Y)
	// to the centre cell of the next head or middle piece (given up after
	// 29 cells: false). With `rect` the stretch's place on the screen,
	// with a 64-pixel margin, is joined to it. The bridge events of the
	// stretch are raised once at its first cell without the owner flag
	// (RaiseBridgeEvents). A span of bridge overlay that hangs free - an
	// owner cell after a free one, then a free one again - is laid down
	// (CellClass::LayWoodBridge / LayBridge, not intact), its overlay
	// removed, and the check run again: true. False otherwise.
	bool CollapseWoodBridgeSpan(CellStruct const * cell, int direction, RectangleStruct * rect);
	bool CollapseBridgeSpan(CellStruct const * cell, int direction, RectangleStruct * rect);
	// Collapse...Near: the bridge beside `cell` (the first neighbour, from
	// the north round, with a bridge overlay or a laid-down bridge) is
	// walked from its owner cell (or from two cells before the end of a
	// laid-down body) toward the north, or the west for a bridge with flag
	// 0x800, while on the map; at the first head or middle piece met the
	// stretch from there is checked (Collapse...Span) and, when a span
	// came down, its place on the screen registered for a redraw. The wood
	// function ends the walk at this map's MapCoordBounds, the concrete
	// one at the global map's playable diamond.
	void CollapseWoodBridgeNear(CellStruct const * cell);
	void CollapseBridgeNear(CellStruct const * cell);
	// DamageHigh...: a hit on a high bridge at `cell`; whether a span of
	// bridge overlay came down. A bare middle piece (no bridge overlay on
	// the cell) is found by its tile; from the cell hit the piece's centre
	// cell is looked for (nothing for an odd tile cell along X or one
	// above 4 along Y). The first hit makes the piece damaged on both
	// sides and weakens the pieces either side (quirk kept: for a wooden
	// piece along Y through the concrete bridge's two functions); a hit
	// on a piece so damaged destroys it: its three cells blow up, the tile
	// becomes the gap, the pieces either side break, the bridges beside
	// are checked (Collapse...Near), the zone connection is taken apart
	// (DisconnectBridgeAt, then Update_Pathfinding_1) and the ten cells
	// around are worked out afresh (Update_Pathfinding_2). All this
	// answers false. Under a bridge overlay the overlay's owner cell takes
	// the hit by its frame: whole or damaged becomes damaged on both sides
	// (false); damaged on both, or broken on one, breaks the neighbours on
	// the sides still standing and the span comes down: laid down, the
	// overlay removed, the bridges beside checked, the zone connection
	// taken apart: true.
	bool DamageHighWoodBridge(CellStruct const * cell);
	bool DamageHighBridge(CellStruct const * cell);
	// A hit on whatever bridge is at `cell`; whether it changed the
	// bridge's overlay. The blown-up list (CellStructs1) is emptied; a low
	// bridge overlay (0x4A to 0x63 wood, 0xCD to 0xE6 concrete) goes to
	// DamageWoodBridge / DamageConcreteBridge; otherwise a high bridge:
	// concrete when the overlay's owner cell holds overlay 0x18 or 0x19 or
	// the tile is a middle piece of the concrete set, wood when that
	// overlay is 0xED or 0xEE or the tile is a middle piece of the wood
	// set. Then every foot moving onto a cell that blew up is killed
	// (CellClass::KillFeetMovingHere) and the list emptied again.
	bool DamageBridgeAt(CellStruct const * cell);
	// (?) Repair...Span: from `start` in `direction` (2 along X, 4 along
	// Y) to the centre cell of the head that ends the bridge (given up
	// after 29 cells: then nothing more, not even the zones). On the way
	// every middle piece's centre cell gets the whole tile again
	// (ReplaceTile) and joins the zones (ConnectBridgeAt); a gap filled
	// so also raises its three cells across by 4 and lists the ten cells
	// around. The head loses flag 0x2000 and the cell before it joins the
	// zones. Then the bridge overlay (0xED / 0xEE wood, 0x18 / 0x19
	// concrete, by direction) is laid on every cell from `start` to the
	// one before the head, but the even tile cells of a middle piece
	// along X and tile cells 0 to 4 of one along Y. With `rect`, the
	// stretch's place on the screen (each end at its own height, a 64
	// pixel margin) replaces it. Then Update_Pathfinding_1 when a
	// connection was joined that split zones, and Update_Pathfinding_2
	// for the cells listed. Named by behavior; "Wood" is the wood set,
	// the plain name the concrete one.
	void RepairWoodBridgeSpan(CellClass * start, int direction, RectangleStruct * rect);
	void RepairBridgeSpan(CellClass * start, int direction, RectangleStruct * rect);
	// YRpp's names: a bridge repair hut was entered by an engineer at
	// `cell`. A low bridge of the kind within two cells is restored
	// (RestoreWoodBridge / RestoreConcreteBridge; columns of X from the
	// west, each from the north). Otherwise a high bridge at the cell or
	// up to three cells away (a head or body cell, the eight directions
	// from the north round) is walked from its owner cell (or two cells
	// before the end of a body) toward the north (the west for 0x800)
	// while on the map (the wood function the global map's playable
	// diamond, the concrete one this map's MapCoordBounds) to the tile
	// cell that starts the bridge: a head loses flag 0x2000 and its
	// stretch is repaired (Repair...Span); a middle piece (a gap is first
	// filled as the span does it) has the bridge two cells before it
	// repaired first (this function again), then its own stretch. The
	// stretch's rectangle is registered for a redraw.
	void RepairWoodBridgeAt(CellStruct const & cell);
	void RepairConcreteBridgeAt(CellStruct const & cell);
	// (?) Repair...Around: the first tile cell that starts a high bridge of
	// the kind's set near `cell` is repaired. Squares around the cell are
	// searched, n = 1, 2, ... while n is below the larger of this map's
	// MapCoordBounds Right and Bottom: each square whole (Y, then X, from
	// -n to n - 1 cells off; quirk kept: the inner cells looked at again
	// each round, one more cell on the low side), cells outside this map's
	// MapCoordBounds or missing from its cell array passed over. A TopLeft
	// head on tile cell 8 loses flag 0x2000 and its stretch along X is
	// repaired (Repair...Span, direction 2, no rectangle); a middle piece
	// or gap along X on tile cell 5 has its stretch repaired (a gap first
	// filled with the whole piece, ReplaceTile, and the three cells across
	// from the cell to its west raised by 4); a TopRight head on tile cell
	// 0xC and a middle piece or gap along Y on tile cell 7 (the cells across
	// from the cell to its north) the same along Y (direction 4). Unlike
	// Repair...At nothing joins the zones, no bridge before it is repaired
	// and nothing is redrawn. No caller in the executable. Named by
	// behavior; "Wood" is the wood set, the plain name the concrete one.
	void RepairWoodBridgeAround(CellStruct const * cell);
	void RepairBridgeAround(CellStruct const * cell);
	// (?) Every concrete high bridge on the map repaired: each cell of this
	// map's MapCoordBounds (rows Top .. Top + Bottom - 1, each from Left
	// to Left + Right - 1, the bounds read again each step) that its cell
	// array holds is tested as RepairBridgeAround tests one (a TopLeft
	// head on tile cell 8, a middle piece or gap along X on tile cell 5,
	// a TopRight head on 0xC, one along Y on 7; a gap first filled and
	// its three cells across raised by 4) and its stretch repaired
	// (RepairBridgeSpan, no rectangle). Unlike RepairBridgeAround no head
	// loses flag 0x2000 and the walk goes on after a repair (all four
	// tests are made on every cell, the tile offset worked out once
	// before them). No caller in the executable. Named by behavior; the
	// concrete set only.
	void RepairAllBridges();

	// (?) The zone connections (ZoneConnections) are made afresh from the
	// map: one for every tunnel, from the mouth with the lower surface
	// index to the tube's exit, flagged in use, with 1 in its last word
	// (FindZoneConnection passes over those); one for every bridge, from
	// the tile cell that starts it (three tables by tile, 0x82A734 ..)
	// along its direction to the tile cell that ends it, flagged in use
	// unless a cell on the way is neither a bridge tile nor under a bridge
	// overlay. Named by behavior.
	void RebuildZoneConnections();
	// (?) The reverse of LinkSubzonesAcross for a bridge, at all three
	// levels: the subzones of the connection's two ends forget each other
	// as neighbours, and so do those of the cells on either side of each
	// end. Named by behavior.
	void UnlinkSubzonesAcross(ZoneConnectionClass const * connection);
	// (?) The zone connections through `cell` (FindZoneConnection with
	// tolerance 3; when there is none the connections are first rebuilt)
	// that are in use are taken apart (UnlinkSubzonesAcross) and flagged
	// out of use; whether there was one. Named by behavior.
	bool DisconnectBridgeAt(CellStruct const * cell);
	// (?) UnlinkSubzonesAcross the other way: at all three levels the
	// subzones of the connection's two ends become each other's
	// neighbours, and so do those of the cells on either side of each end
	// (added again even when already there). For a first cell that is no
	// bridge tile three of those side cells are left as the executable's
	// stack had them (FIX MapRelinkSidesUnset, see RelinkSubzonesAcross).
	// Named by behavior.
	void RelinkSubzonesAcross(ZoneConnectionClass const * connection);
	// (?) DisconnectBridgeAt the other way: the zone connections through
	// `cell` (FindZoneConnection with tolerance 3; when there is none the
	// connections are first rebuilt) that are out of use are flagged in
	// use and their subzones linked (RelinkSubzonesAcross). Whether the two
	// ends of one of them still lie in different zones for zone 0
	// (AreCellsInSameZone): then the zones are out of date. Named by
	// behavior.
	bool ConnectBridgeAt(CellStruct const * cell);

	// (?) Gives the cell at `cell` the tile type `tile`, and with it every
	// cell reached from there through neighbours (all eight) that have the
	// tile type the first cell had. Each cell is worked out afresh
	// (CellClass::RecalcAttributes(level)) and the radar told; the first
	// cell's place on the screen is redrawn. `oldTile` and `spreading` are
	// the function's own, for the neighbours: callers pass false.
	void ReplaceTile(CellStruct const * cell, int tile, int oldTile, int level, bool spreading);

	// (?) Sets or clears bit 0x2000 of the cell's Flags, and of every cell
	// reached from there through neighbours on the same tile type. Only
	// for a cell with a tile type (not 0xFFFF or 0xFF) whose tile cell has
	// flag 4 (IsometricTileTypeClass::GetCellFlag4); the radar hears of
	// each cell changed and the first cell's place on the screen is
	// redrawn. `spreading` is the function's own, for the neighbours.
	void SetTileFlag2000(CellStruct const * cell, bool value, bool spreading);

	// MapClass vtable slot 25 (YRpp's name; this model has no virtuals in
	// the map classes): a tag that is going away is taken off every cell
	// that has it and out of MapTags. Any other kind of object changes
	// nothing. `removed` is not read.
	void PointerGotInvalid(AbstractClass * object, bool removed);

	// (?) The shroud comes back around a position: the position is moved
	// back by its screen height (TacticalClass::AdjustForZ(Z) / -30 cells
	// in X and Y), and every cell less than `radius` + 1 cells from its
	// cell (squared distance) that no gap generator covers (ShroudCounter
	// 0) gets ShroudCounter 1 and loses its Mapped and NoFog flags. The
	// cells are the global map's. Named by behavior (the map action
	// ReshroudMapAroundWaypoint calls it, then ApplyReshroud).
	void ReshroudArea(CoordStruct const * coords, int radius);

	// (?) The opposite for the same circle: every cell in it (no test) has
	// ShroudCounter and GapsCoveringThisCell set to 0 and gains NoFog and
	// Mapped. The global map's cells; off the map InvalidCell takes the
	// writes. Named by behavior; nothing calls it directly.
	void UnshroudArea(CoordStruct const * coords, int radius);

	// (?) Map vtable slot 29 (a plain member here, as the others): the
	// visible rectangle becomes `rect` cut to MapRect (Drawing::Intersect),
	// its X and Y at least 2, its width at most MapRect.Width - X - 2 and
	// its height at most MapRect.Height - Y - 6 (the clamped X and Y). The
	// map is flagged for a redraw (mode 2, on the global map), and every
	// techno's IsInPlayfield is worked out anew (IsWithinUsableArea of its
	// cell, level checked, on `this`); one that has just come in, is owned
	// by the player at this computer, is no building and is alive and out
	// of limbo is told so through its slot 72 (See(0, 0)). The techno count
	// is read anew each time round. Named by behavior.
	void SetVisibleRect(RectangleStruct const & rect);

	// (?) The cell of `cell`'s tile nearest `target`: for a cell with a
	// tile type the tile's cells (the tile's origin is `cell` less its
	// place in the tile, the byte at +0x11A, across CellsAcross) that the
	// tile's file gives a picture and that lie in the usable area (level
	// checked, on `this`) are compared by Math::sqrt of the squared cell
	// distance; the first of the nearest wins, and none (all farther than
	// 10000) answers the zero cell. A cell without a tile type answers
	// itself. The cell is looked up on the global map. Returns `result`.
	// Named by behavior; FootClass (0x4D5690) calls it.
	CellStruct * NearestTileCell(CellStruct * result, CellStruct const & cell, CellStruct const & target) const;

	// (?) Takes the crate on `cell` away. In a multiplayer game
	// (SessionClass::GameMode not 0) the first crate of Crates lying on
	// `cell` is taken (Crate::Take, whose answer is returned); none: false.
	// In a campaign a cell (looked up on `this`) whose overlay type is a
	// Crate has its picture rectangles (GetContainingRect joined with
	// ShapeRect, Drawing::Union's rule) registered for redraw, Y relative
	// to the battlefield view, and loses the overlay (index -1, data 0):
	// true; otherwise false. Named by behavior; CellClass (0x481A00) calls
	// it.
	bool RemoveCrate(CellStruct const & cell);

	// (?) 1, nothing else (dead: no caller reaches it; no `this`). Named
	// by behavior.
	static int Always_One();

	// (?) Whether the overlay of `cell` (on the global map; InvalidCell's
	// off it) is of type 74 to 101, or of type 205 to 232: the overlay
	// index ranges the bridge builders (0x57F6A0, 0x57FBC0, 0x5800D0,
	// 0x580600) test for. Statics in effect (the cell arrives in ECX).
	// Named by behavior.
	static bool IsOverlay74To101(CellStruct const & cell);
	static bool IsOverlay205To232(CellStruct const & cell);

	// (?) Every cell of the map (the cell walk, CellIteratorReset inlined)
	// has its fog cleaned (CellClass::CleanFog). Named by behavior.
	void CleanFogEverywhere();

	// (?) Every zone connection (ZoneConnections, the count read anew each
	// time) whose flag at +0x08 is set has its subzones linked at `level`
	// (LinkSubzonesAcross). Named by behavior; DisplayClass (0x4ACE70)
	// calls it.
	void LinkAllConnections(int level);

	// (?) The lowest level of any cell, not below 0: LowestLevel as it is
	// when below 13; otherwise every cell of Cells (the capacity read once)
	// is looked at and LowestLevel held to the smaller of itself and the
	// cell's level, a level of 0 or less making it 0. Answers LowestLevel.
	// Named by behavior; DisplayClass (0x4ACE70) calls it.
	int LowestCellLevel();

	// (?) LowestLevel held to the smaller of itself and `level` (`level`
	// on a tie), a result of 0 or less making it 0: LowestCellLevel's step
	// for one cell. Named by behavior; a cell's level change (0x6B2F30)
	// calls it with the cell's new level.
	void Lower_Lowest_Level(int level);

	// (?) The movement zone a group of two kinds of mover can share, by
	// MovementAdjustArray: of the 13 zones (first to last), one that
	// passes nowhere that `a` or `b` does not pass (a column of 1 where
	// either has a 2; a 3 does not count against it), and among those the
	// first with the most columns that it, `a` and `b` all pass. None (-1)
	// when no zone has such a column. TeamTypeClass::ProcessTaskForce
	// (0x6F1FA0) folds its task force's members through it. A
	// register-called helper (a in ECX, b in EDX).
	static MovementZone SharedMovementZone(MovementZone a, MovementZone b);

	// (?) Marks the cells under the bridges: for every zone connection,
	// from the last to the first (the count read once), that has no cell
	// (+0x0C null) and a clear flag, the cells strictly between its two
	// ends are walked (from the first end one step at a time toward the
	// second, AdjacentCell 4 or 0 along Y when the X's agree, else 2 or 6
	// along X). Each walked cell that is no bridge head (CellFlag
	// BridgeHead) marks the four cells across the walk (offsets -2 to 1):
	// BridgeBody set and BridgeDir cleared for a walk along Y, both set
	// for one along X. The cells are the global map's (InvalidCell off
	// it). A connection whose ends do not line up is walked for ever, as
	// in the executable (FIX MapBridgeBodiesWalkBound: stops after 65536
	// steps). Named by behavior; 0x684C30 calls it.
	void MarkBridgeBodies();

	// (?) The whole map is shrouded again for the player: `house` (when
	// given) loses MapIsClear; for another house than the player nothing
	// more happens. Sight is taken back, every cell's shroud counter
	// raised (CellClass::IncreaseShroudCounter) and, unless it is
	// uncovered for good (-1), its Mapped / NoFog and both revealed flags
	// cleared; sight is given again, the player stops being Visionary,
	// the radar is redrawn (RadarClass::sub_657CE0) and the screen
	// (RedrawSidebar(2)). Named by behavior (map action 0x33).
	void ReshroudMap(HouseClass * house);

	// The whole map is covered again for the player: as ReshroudMap
	// (`house` loses MapIsClear; nothing more for another house than the
	// player), but every cell gets ShroudCounter 1 and GapsCoveringThisCell
	// 0 and loses Mapped / NoFog and both revealed flags, whatever its
	// counter was.
	void Reshroud(HouseClass * house);

	// The whole map is uncovered for the player: `house` (when given)
	// gets MapIsClear; for another house than the player nothing more
	// happens, nor when the player is already Visionary. Otherwise sight
	// is taken back, the player becomes Visionary and every cell gets
	// ShroudCounter 0, GapsCoveringThisCell 0, Mapped / NoFog and both
	// revealed flags; sight is given again, the radar and the screen are
	// redrawn. In a network game whose mode does not answer its slot 1, three
	// cells stay as they are: (7, MapRect.Width + 5), (13, MapRect.Width +
	// 11) and (MapRect.Height + 13, MapRect.Width + MapRect.Height - 15).
	void Reveal(HouseClass * house);

	// (?) The player forgets what he has seen: `house` (when given) loses
	// MapIsClear; for another house than the player nothing more happens.
	// Every cell of this map loses Mapped / NoFog and both revealed flags
	// (the shroud counters stay, sight is not recomputed); the ground
	// layer's objects are seen again (DisplayClass::SeeGroundObjects(false,
	// 0)), the player stops being Visionary, the radar and the screen
	// (RedrawSidebar(2)) are redrawn. Named by its compiled-out complaint
	// ("We tried to reset the shroud without an owner"); a team script step
	// (0x6EE1B0) calls it with no house.
	void ResetShroud(HouseClass * house);

	// (?) The whole map is mapped for the player once: `house` (when given)
	// gets MapIsClear; for another house than the player nothing more
	// happens, nor when the player is already Visionary. Otherwise the
	// player becomes Visionary and every cell of the global map (but the
	// three cells Reveal keeps in a network game whose mode does not answer
	// its slot 1, placed by this map's MapRect) is mapped through
	// DisplayClass::MapCellVisibility (slot 39) for the player; the radar
	// and the global map's screen (RedrawSidebar(1)) are redrawn. Named by
	// its compiled-out complaint ("We tried to clear the shroud without an
	// owner"); HouseClass::AcceptDefeat, Megawealth's slot 35 and a team
	// script step (0x6EE1D0) call it.
	void ClearShroud(HouseClass * house);

	// (?) Named by behavior: a cell under the shroud near `object` (its
	// coordinates, slot 18), for a team running for the shroud (team
	// script action 22). Rings of growing size (0 up to the map's width
	// plus height, at most 32) around its cell are walked, the top and
	// bottom rows of each ring then its sides (each spot of a row tested
	// at the top, then at the bottom; the centre twice on ring 0); a spot
	// in the usable area (with its level checked) whose centre, at the
	// floor's height, is shrouded (IsLocationShrouded) is listed, up to
	// 24. One of them at random (the scenario's randomizer), else the
	// object's own cell (InvalidCell given its coordinates when off the
	// layout).
	CellClass * ShroudedCellNear(AbstractClass * object);

	// Sets every cell up after the map was read and answers the worth of
	// all its ore: first every animation flagged DeleteOnMapCleanup is
	// deleted; then each cell loses the line-crossing marks (Flags
	// 0x100000 and 0x200000) and, in a second walk, its unknown_30, takes
	// fresh lighting (InitLightConvert with nothing given), loses
	// AnimAttached; a cell whose tag has a crosses-horizontal-line event
	// marks the cells of its row (0x100000, from MapCoordBounds.Left, Right
	// cells), else one with a crosses-vertical-line event those of its
	// column (0x200000, from Top, Bottom cells); its ore is valued (with
	// `adjustTiberium` through CellClass::AdjustTiberium, which also sets
	// the ore's picture, else GetContainedTiberiumValue), its attributes
	// recalculated, and a wall overlay gets its owner.
	int Overpass(bool adjustTiberium);

	// From `cell`, in each of the four straight directions (0, 2, 4, 6),
	// looks up to type->GuardRange / 256 cells (rounded down) on for a
	// building whose type is a FirestormWall and whose owner is `house`;
	// a cell before it where the type cannot stand (CanThisExistHere with
	// its SpeedType) ends that direction. When the wall is found, a new
	// object of `type` for `house` is unlimboed at the centre of each cell
	// between (height 0, facing 0). Static, on the global map.
	static void BuildingToFirestormWall(CellStruct const & cell, HouseClass * house, BuildingTypeClass * type);

	// The same for a wall overlay: nothing without type->ToOverlay; the far
	// end is a cell whose overlay is that one and whose WallOwnerIndex is
	// `house`'s index. Static, on the global map.
	static void BuildingToWall(CellStruct const & cell, HouseClass * house, BuildingTypeClass * type);

	// The infantry sub-position of the cell under `coords` nearest to it
	// (CellClass::FindInfantrySubposition, the cell's own coordinates not
	// used): on the bridge (`alt`) when the cell is a bridge head and
	// `coords` is at least (Level + 4) bridge heights (0x8A0740) up.
	// Writes `result` and answers it. Static (stdcall), on the global map.
	static CoordStruct * PickInfantrySublocation(CoordStruct * result, CoordStruct const & coords, bool ignoreContents);

	// (?) Makes the shroud changes visible: every cell flagged to be
	// shrouded (FlagToShroud) loses Mapped / NoFog and its revealed and
	// shroud flags; then every cell whose shroud picture
	// (TacticalClass::GetOcclusion of its centre's cell) differs from
	// Visibility takes the new one. Each changed cell is marked changed and
	// registered with the tactical view, and a cell now covered completely
	// (-2) gets the player's RevealCheck. Named by behavior.
	void ApplyReshroud();

	// (?) The next cell of the zone iterator (ZoneIteratorReset): the
	// visible area's positions diagonal by diagonal, only those within
	// the usable area (IsWithinUsableArea with the level check); null at
	// the end. Named by behavior.
	CellClass * ZoneIteratorNext();

	// (?) A check of the zone tables against the path finder, written to
	// MapCheck.txt: for every cell of the cell iterator inside the usable
	// area (IsWithinUsableArea with the level check), for each
	// MovementZone but Subterannean and Fly, where the cell is ground the
	// zone may cross (MovementAdjustArray 1 at its Passability) or a
	// bridge (Flags 0x100, unless its BridgeOwnerCell lies exactly two
	// cells on: along Y with 0x800, along X otherwise), every cell of the
	// zone iterator after it (a larger X + Y, or the same and a larger
	// X - Y): each pairing of ground and bridge ends both cells allow that
	// AreCellsInSameZone says one zone and AStarClass::AttemptPath (no
	// unit) finds no way (0x7FFFFFFF) is written as a "Failure" line with
	// the zone's name. Quirk kept: the cells come from the cell iterator
	// (the map's diamond), the others from the zone iterator (the visible
	// area), so a pair is met only when the cell iterator visits its first
	// cell.
	// Whether no line was written. No caller in the executable. Named by
	// behavior.
	bool CheckMapZones();

	// (?) Takes one step of ore from `cell` (CellClass::ReduceTiberium(1))
	// once for each of the offsets -5..5 x -5..5 whose distance (the
	// game's square root, truncated) is at most 5: see the function for
	// the quirk. Named by behavior (map action ReduceTiberiumAt).
	void ReduceTiberiumAround(CellStruct const * cell);

	// (?) Rebuilds the subzones of all three levels from the top
	// (SubzoneTracking emptied, RebuildSubzones) and has the path finder
	// remake its level tables. Named by behavior.
	void RebuildAllSubzones();

	// (?) A cell on the edge of the visible area for `cell`: of its column
	// and row inside the visible area, the one nearer the middle is moved
	// to the edge on its side (one step inside with `inside`). Returns
	// `result`. Named by behavior (the chemical missile of the map actions
	// starts there).
	CellStruct * PickEdgeCell(CellStruct * result, CellStruct const * cell, bool inside) const;

	// (?) Takes every smudge off the map (each cell of each smudge's
	// Width x Height gets SmudgeTypeIndex -1). Named by behavior (map
	// action ClearSmudges).
	void ClearAllSmudges();

	// (?) Where the path finder takes a cell on a low bridge: the bridge
	// is walked both ways along its run (East / West for a bridge along X,
	// the 0x800 flag; else South / North) to the first cells past the
	// bridge heads; such a cell counts as an end when it is a bridge tile
	// (concrete or wood) not of Rock land. Of the ends within the usable
	// area (IsWithinUsableArea with the level check) the one nearer `from`
	// (the game's square root, truncated, compared as 16-bit numbers; the
	// first end on a tie) is the answer, NoCell when neither is. A cell
	// not on a bridge head answers itself. Returns `result`. Named by
	// behavior.
	CellStruct * NearerBridgeEnd(CellStruct * result, CellStruct const * cell, CellStruct const * from) const;

	// (?) The cell a unit on `cell` leaves the bridge by. Off a bridge
	// head (or without `onBridge`) the cell itself. Else the bridge's zone
	// connection through the cell (FindZoneConnection, tolerance 2), its
	// two cells moved into the cell's lane (by the cell's offset from the
	// From cell along the other axis): for a connection with the flag, the
	// one nearer the cell (From when strictly nearer); without, the bridge
	// is walked from the cell along the From-To axis (East, or South when
	// both have the same X) to its end, and a bridge tile not of Rock land
	// there means To, else From. With no connection, NearerBridgeEnd from
	// the cell itself when it finds an end. Returns `result`. Named by
	// behavior.
	CellStruct * BridgeExitFor(CellStruct * result, CellClass * cell, bool onBridge);

	// (?) A cell at either end of the bridge under `cell` (walked as in
	// NearerBridgeEnd) whose zone word `index` (LevelAndPassabilityStruct2
	// word_0: 0..2 the subzone of a level, 3 the zone) is `zone`: the two
	// ends and the cells beside each (the facings two steps either side of
	// the first walking direction) in that order, within the usable area;
	// NoCell when none is. A cell not on a bridge head answers itself.
	// Returns `result`. Named by behavior.
	CellStruct * BridgeEndInZone(CellStruct * result, CellStruct const * cell, int index, int zone) const;

	// (?) The end of the bridge under `cell` to head for, coming from
	// `from`. The bridge's zone connection within one row of the cell
	// (FindZoneConnection, tolerance 1): with its flag, the nearer of its
	// From and To cells to `from` (From only when strictly nearer, measured
	// as in NearerBridgeEnd); without, the bridge is walked from the cell
	// along the From-To axis (East, or South when both have the same X) off
	// the bridge heads, and a bridge tile not of Rock land there means To,
	// else From. Unlike BridgeExitFor the cells are not moved into the
	// cell's lane. With no connection, NearerBridgeEnd of the cell from
	// `from`, or the cell itself when that finds no end. Returns `result`.
	// Named by behavior.
	CellStruct * BridgeEndToward(CellStruct * result, CellStruct const * cell, CellStruct const * from) const;

	// YRpp's name: whether the bridge near `cell` is broken. The 5 x 5
	// cells around it (rows from Y - 2, each from X - 2; the global map's
	// cells) are looked at and the last that is a high bridge tile (of
	// WoodBridgeSet, then BridgeSet, 16 tiles each) or a low bridge overlay
	// (wood 0x4A .. 0x65, concrete 0xCD .. 0xE8) decides; none is false.
	// - A low bridge: walked from that cell both ways along the bridge
	//   (along X for the sections, ends and gap of a bridge along X: base
	//   + 0 .. 8, + 18 .. 21, + 26; first toward -X then +X; otherwise +Y
	//   then -Y), each walk on while the cell holds an overlay of the kind:
	//   true at a destroyed section (base + 26 or + 27).
	// - A high bridge: from the tile's first cell (its SubTileIndex taken
	//   off by CellsAcross) a cell is picked by the tile's number (the
	//   table at 0x82AA04 / 0x82AA24, with a direction from 0x82AA44; only
	//   tiles 0 .. 5 have one, the others are false). From there the zone
	//   connections are followed (FindZoneConnection, tolerance 3, on this
	//   map): false when none covers the cell, true at one without
	//   unknown_bool_08 or one with neither end at the cell compared;
	//   otherwise the cell compared becomes the other end and the cell
	//   searched that end one step on in the direction.
	bool IsLinkedBridgeDestroyed(CellStruct const & cell) const;

	// Slot 27 of the map object's vtable (0x56BBE0; YRpp MapClass::
	// UpdateCrates; a plain member here): in a multiplayer game
	// (SessionClass::GameMode not 0) with the crates option
	// (Unsorted::Crates), every crate of Crates that lies somewhere (not
	// the zero cell, 0xABD480) and whose timer has run out (no time left;
	// a stopped timer with TimeLeft 0 counts) is taken off the map
	// (Crate::Take) and a crate is put at a random place (PlaceRandomCrate,
	// its answer dropped).
	void UpdateCrates();

	// The MouseClass layer of the map object (map/mapmouse.cpp). The map
	// object is a MouseClass now (map/mouseclass.h), but its fields stay
	// DisplayClass's (display/displayclass.h) and these bodies MapClass's,
	// because the other ranges' callers (scenario/scenariosave.cpp,
	// game/typeselecting.cpp) reach them through DisplayClass::Instance and
	// MapClass; they reach the layers above through the one object
	// (`this` is MouseClass::Instance in the game).
	//
	// MouseClass::Init_Clear (slot 7 of the map object's own vtable, 0x5BDF50):
	// the sidebar's Init_Clear (0x6A5030, down through the layers below),
	// then MouseCursorIsMini (+0x555C) and MouseCursorLastIndex (+0x5564)
	// cleared.
	void MouseInitClear();

	// MouseClass::One_Time (slot 5, 0x5BDF30): the layers below first
	// (through TabClass's jump 0x6D0260 to SidebarClass::One_Time 0x6A5000),
	// then the mouse shape MOUSE.SHA loaded whole (FileSystem::
	// LoadWholeFileEx) into DisplayClass::MouseShape, whether the block is
	// its own into MouseShapeOwned. A shape there before is not freed.
	void MouseOneTime();

	// MouseClass::Update (slot 10, 0x5BDDC0; YRpp GScreenClass::Update):
	// the cursor's animation step, then the scroll layer's Update (0x6922E0)
	// with `key` and `mouse`. A cursor whose entry of DisplayClass::Cursors
	// has an Interval steps once its timer (DisplayClass::CursorTimer) has
	// no time left (a stopped timer with TimeLeft 0 counts): the frame
	// (MouseCursorCurrentFrame) goes one on, modulo the entry's MiniCount
	// while MouseCursorIsMini is set (whether or not the entry has a
	// minimap form), its Count otherwise; the timer restarts on the system
	// clock with the Interval, and the mouse (WWMouseClass slot 1) is
	// given the frame's picture with the hot spot UpdateCursor works out.
	void MouseUpdate(int const & key, Point2D const & mouse);

	// MouseClass::UpdateCursorMinimapState (slot 21, 0x5BDAB0): when
	// `miniMap` differs from MouseCursorIsMini it is stored (even for a
	// cursor without a minimap form) and the mouse is given the current
	// cursor's picture again: its frame (MouseCursorFirstFrame) plus
	// MouseCursorCurrentFrame, with UpdateCursor's hot spot. The timer is
	// left alone. Nothing when the state is the same.
	void MouseUpdateCursorMinimapState(bool miniMap);

	// (?) The first frame of cursor `cursor` in the mouse shape: its
	// MiniFrame when `miniMap` and the entry has one (not -1), else its
	// Frame. The index is not checked. A __stdcall without `this`
	// (0x5BDB90; the owner-draw code at 0x731CD0 and 0x731CE0 calls it).
	// Named by behavior.
	static int MouseCursorFirstFrame(int cursor, bool miniMap);
	// (?) The picture's frame of cursor `cursor`: MouseCursorFirstFrame
	// plus MouseCursorCurrentFrame (+0x5568), the display's field read on
	// `this` (0x5BDBC0; no caller in the executable). Named by behavior.
	int MouseCursorFrame(int cursor, bool miniMap) const;
	// (?) The hot spot of cursor `cursor` over MouseShape's frame size into
	// `out` (answered): 0x3039 the middle (halved toward zero), 0xD431 the
	// far edge, else 0; the shape's size read only for those (0x5BDC00, a
	// __thiscall whose `this` is not read; no caller in the executable).
	// Named by behavior.
	static Point2D * MouseCursorHotSpot(Point2D * out, int cursor);

	// (?) The mouse shape given up (0x5BDF30's counterpart, 0x5BE940;
	// WinMain and Game::FreeGameData call it): when there is one it is
	// destroyed (SHPStruct::~SHPStruct) and freed and MouseShapeOwned
	// cleared; DisplayClass::MouseShape is null afterwards. Named by
	// behavior.
	static void FreeMouseShape();

	// (?) Whether DisplayClass::MouseShape is a block of its own (0xABF2DC;
	// LoadWholeFileEx's answer) rather than a file inside a cached archive.
	// Named by behavior.
	static bool MouseShapeOwned;

	// Wave 26 (w26a10, src/map/mapgridcells.cpp); no caller in the
	// executable reaches the functions below except LargestWaterZone.

	// (?) A cell drawn inside the global map's MapCoordBounds (0x577A50):
	// X = Left + RandomRanged(0, Right - 1), then Y = Top + RandomRanged(0,
	// Bottom - 1), both from the scenario's generator. A __thiscall whose
	// `this` is not read (the bounds are MapClass::Instance's). Named by
	// behavior.
	CellStruct * RandomCellInBounds(CellStruct * result) const;

	// (?) The cell at `cell` moved onto a grid of `step` cells laid from the
	// visible area's corner (0x578880): a step of 1 is the cell itself
	// (GetCellAt); otherwise X and Y go up to the next line of the grid
	// counted from (VisibleRect.Y + VisibleRect.X + 1, MapRect.Width -
	// VisibleRect.X + VisibleRect.Y) (the remainders taken after adding
	// step * 6000). Unless `exact`, a cell whose X + Y lies at or past two
	// thirds of VisibleRect.Height beyond the corner's diagonal goes back
	// step - 1 on both axes, or step / 2 when it lies before four thirds
	// and step is above 2. The rectangles are this map's, the cells the
	// global map's (InvalidCell, given the position, for none). A step of 0
	// divides by zero. Named by behavior.
	CellClass * GridCellAt(CellStruct const * cell, int step, bool exact) const;

	// (?) Which ninth of the visible area `cell` lies in (0x578B70): 1 .. 9,
	// three columns along X - Y and three rows along X + Y, each a third of
	// 2 * VisibleRect.Width - 1 and 2 * VisibleRect.Height - 1 (one less when
	// that does not divide by 3); a fourth column or row counts as the
	// third. Named by behavior.
	int ScreenNinthOf(CellStruct const * cell) const;

	// (?) The corner cell of ninth `ninth` (1 .. 9) of the visible area
	// (0x578C50), ScreenNinthOf's inverse: the column (ninth - 1) % 3 and
	// row (ninth - 1) / 3 times a third of the sides, plus one each when
	// the side does not divide by 3, turned from the screen's axes into
	// cells from the visible area's corner. Named by behavior.
	CellStruct * ScreenNinthCell(CellStruct * result, int ninth) const;

	// (?) The water zone with the most water cells (0x583AD0; 0x5048A0
	// calls it): every cell of the global map's zone walk (ZoneIteratorNext
	// after the stores of ZoneIteratorReset) whose Passability is Water (4)
	// counts in its zone of MovementZone::Water (this map's
	// GetMovementZoneType, no bridge; -1 is not counted) in a list growing
	// by 10. `*zone` gets the first zone with the most cells (-1 for none);
	// the answer is its count (0 for none). Named by behavior.
	int LargestWaterZone(int * zone) const;

	// (?) The walls given owners (0x5855A0): over this map's cells (its cell
	// walk, CellIteratorReset in line), every cell with an overlay that is a
	// Wall gets in WallOwnerIndex the ArrayIndex of the owner of the nearest
	// building (DistanceFrom3D to the cell, asked of every building first;
	// the first of equal ones) that is alive, on the map and owned by a
	// house whose country is a WallOwner; none such leaves the cell as it
	// was. Named by behavior.
	void AssignWallOwners();
};

// Size of the per-cell "surface" array the path finder keeps for the map
// in MapClass::Instance (YRpp: PriorityQueueClassNode::SurfaceDataCount).
int SurfaceDataCount();

// Index of a cell in that array (YRpp: PriorityQueueClassNode::ToSurfaceIndex).
int ToSurfaceIndex(CellStruct const & cell);
