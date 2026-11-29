#pragma once

#include "sidebar/sidebarclass.h"

struct IStream;

// The map object (YRpp MouseClass.h; vtable 0x7E1964, the second one at
// +0x5518 0x7E195C): the top of the layer chain GScreenClass, MapClass,
// DisplayClass, RadarClass, PowerClass, SidebarClass, TabClass,
// ScrollClass, MouseClass, 0x556C bytes. The one object at 0x87F7E8 is of
// this class, and every layer's Instance (MapClass::Instance,
// DisplayClass::Instance, ... ScrollClass::Instance) is a reference to it.
//
// The hierarchy has no virtuals in this tree: a slot call on `this` that
// the executable dispatches to a layer above the caller's (ScrollClass's
// DraggingInProgress from DisplayClass, TabClass's Activate from
// SidebarClass, ...) goes to the layer's Instance, which is `this` for the
// one map object. The MouseClass part's fields (+0x555C..+0x5568) and its
// cursor slots 18 to 21 are declared in DisplayClass, and its One_Time,
// Init_Clear and Update in MapClass (map/mapmouse.cpp), where the callers
// of the other ranges reach them.
class MouseClass : public ScrollClass
{
public:
	// The map object made (0x5BDA40): the scroll layer's constructor
	// first; the vtable 0x7E1964; the cursor's mini flag
	// (MouseCursorIsMini) cleared and MouseCursorIndex,
	// MouseCursorLastIndex and MouseCursorCurrentFrame 0; the vtable
	// 0x7E195C at +0x5518. The start-up initializer of Instance (0x40D190)
	// runs it.
	MouseClass();

	// The map object taken down: its deleting form (0x40D290, slot 4 of
	// the vtable 0x7E1964; the exit routine 0x40D1B0 that the start-up
	// initializer registers has the same body on Instance) stores both
	// vtables, destroys the strips' cameos (Runtime::DestroyArray with
	// BuildType's empty destructor 0x40D260, then 0x40D300, an empty
	// destructor, on the strip's +0x08), the last strip first, runs the
	// radar layer's destructor (0x652C00) and frees the object for bit 0
	// of its flag.
	~MouseClass();

	// Slot 30 (+0x78; YRpp Load): the map object from a saved game. The
	// tagged cells (CellClass::TaggedCells, +0x115C) and CellStructs1 are
	// emptied (slot 3) and the sidebar's Load (0x6AC5D0, which is the
	// radar's and the display layers') read; then the saved theater word
	// (read and never used); the theater last loaded becomes -1
	// (Theater::LastTheater); the cells are destroyed (DestructCells, slot
	// 23), the two per-cell arrays (+0x70, +0x68), the zone connection
	// table (+0x14), the 13 MovementZones arrays and the three subzone
	// tables (+0x80) freed, the subzone trackers and the cell vector
	// emptied (slot 3). Then the object's 0x556C-byte image (the layers'
	// fields, MouseClass::Save); the loading constructor
	// (ConstructNoInit); the swizzle manager (0xB0C110) given the factory
	// pointer of each of the 300 cameos, CurrentBuilding,
	// CurrentBuildingType and ObjectToFollow; the cell vector made anew
	// (AllocateCells, slot 22; InitCells, slot 24); the per-cell arrays
	// forgotten and the cells made for the map's rectangle
	// (CreateEmptyMap(MapRect, true, 0, false), slot 28, RadarClass's
	// 0x653F50); the per-cell arrays it made freed and made anew for
	// ValidMapCellCount cells (the passability entries {7, 0}); the zone
	// connection table and the three subzone tables made anew (each
	// tracker emptied, its growth step the map's area times 4 over 4, 16
	// and 64); then from the stream the passability array (4 bytes a
	// cell), the 13 MovementZones arrays (somecount_4C words each, each
	// allocated first), the zone connections (a count, then 16 bytes
	// each, the vector emptied first), every cell of the map deleted
	// (slot 8) and its slot nulled, the saved cells (a count, then each
	// made through OleLoadObjectFromStream, which puts the new cell into
	// the map; the answers not looked at), the tagged cells and
	// CellStructs1 (a count, then 4 bytes each). Last the theater's types
	// are set up for the scenario's theater: TerrainTypeClass::Init; the
	// theater's tiles read anew (0x545150) unless it is the theater last
	// loaded (then their use counts cleared), which it never is here
	// (Theater::LastTheater was made -1 above); the map tiles
	// (LoadMapTiles(false, false)); OverlayTypeClass, BuildingTypeClass,
	// AnimTypeClass Init and SmudgeTypeClass::LoadFromIniList; then
	// unknown_11BC null and the scenario's theater the last loaded. 0; the
	// first failed read is answered at once (a negative HRESULT).
	long Load(IStream * stream);

	// Slot 31 (+0x7C; YRpp Save): the map object into a saved game. The
	// sidebar's Save (0x6AC5E0) first, then the scenario's theater (4
	// bytes), the object's 0x556C-byte image (Pack_Image), the
	// passability array (ValidMapCellCount times 4 bytes), the 13
	// MovementZones arrays (somecount_4C words each), the zone connections
	// (the count, then 16 bytes each: both cells, the flag byte, three
	// bytes the executable leaves as its stack had them (0 here), the cell
	// word), the number of allocated cells (IsCellAllocated over the cell
	// walk), each of them through OleSaveToStream (its answer not looked
	// at), the tagged cells and CellStructs1 (the count, then 4 bytes
	// each). The first failed write is answered at once; otherwise 0.
	// Quirk kept: when the second walk saved a different number of cells
	// than the first counted, the count's write answer is returned before
	// the tagged cells are written.
	long Save(IStream * stream);

	// The loading constructor (0x5BE9B0, YRpp MouseClass(NoInitClass)):
	// SidebarClass's (ConstructNoInit) and the vtables; the tab and scroll
	// layers have no part of their own.
	void ConstructNoInit();

	// Not game functions: the 0x556C bytes Save writes and Load reads, as
	// the 32-bit object holds them (TriggerImage's words). Every declared
	// field at its offset, the vtables 0x7E1964 (+0x00) and 0x7E195C
	// (+0x5518), a pointer as its low 32 bits, an embedded vector as its
	// words (the vtable word 0; its items follow the image in the stream),
	// undeclared bytes 0. Unpack_Image restores what the executable keeps
	// of the image: the scalars, and the pointers the swizzle manager
	// fixes up (ObjectToFollow, CurrentBuilding, CurrentBuildingType and
	// every cameo's CurrentFactory, as the saving process had them). The
	// pointers Load makes anew (+0x14, MovementZones, +0x68, +0x70, +0x80,
	// the vectors' storage, the sound handle's) are not read. The cell
	// walk's pointer (+0x118) becomes null (the executable keeps a stale
	// address; CellIteratorReset rewrites it before any use). The other
	// pointers (the foundations' data, the building copies, the radar's
	// surfaces and buffers, the diplomacy houses and colour schemes,
	// unknown_11BC) are left as this object has them: the executable reads
	// the saving process's addresses into them unswizzled.
	void Pack_Image(unsigned char * image);
	void Unpack_Image(unsigned char const * image);

	// The image's size (the push 0x556C of Save and Load).
	static int const ImageSize = 0x556C;

	// (?) The first frame and the frame count of cursor `cursor` in the
	// cursor table (DisplayClass::Cursors). Thiscalls on the map object in
	// the executable whose bodies read only the table; statics here.
	// Named by behavior.
	static int GetCursorFrame(int cursor);
	static int GetCursorCount(int cursor);

	// The one map object.
	static MouseClass Instance; // 0x87F7E8
};
