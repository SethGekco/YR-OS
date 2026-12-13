#pragma once

#include "facing/facingclass.h"
#include "object/objectclass.h"
#include "runtime/vectorclass.h"
#include "wave/wavepolygon.h"

class CellClass;
class TechnoClass;

// The kinds of wave (YRpp GeneralDefinitions.h WaveType): WaveClass::Type.
enum class WaveType : int
{
	Sonic = 0,
	BigLaser = 1,
	Laser = 2,
	Magnetron = 3
};

// A wave weapon's beam in flight (sonic, magnetron and laser waves; YRpp
// WaveClass.h): an ObjectClass (0xAC bytes) and its own data, 0x240 bytes
// in all. The vtable (0x7F6BF4) is ObjectClass's 122 slots with thirteen
// entries of its own: 3, 5, 6, 8, 10, 11, 12, 23, 30, 34, 53, 54 and 69.
//
// A minimal declaration: the class's small slots, its constructors and
// the fields they touch (names and offsets from YRpp). Load (slot 5,
// 0x75F650) since wave 24a.
class WaveClass : public ObjectClass
{
public:
	// Every wave: the DynamicVectorClass<WaveClass*> at 0xA8EC38. MERGE:
	// defined here by value until tools/initializers.py generates the
	// global (it skipped it while the class did not exist).
	static DynamicVectorClass<WaveClass *> Array;

	// (?) The waves' lookup tables, filled once by MakeTables. Named by
	// behavior; YRpp does not list them.
	static bool TablesMade;                // 0xB725CC
	static short DistanceTable[300][300];  // 0xB4669C  [y][x]: the truncated root of x * x + y * y
	static short SineTable[500];           // 0xB46254  sin(i / 8) * 12 + 0.49, truncated
	static short SlowSineTable[496];       // 0xB45E68  sin(i / 10) * 12 + 0.49, truncated
	static int RadiusTable[13];            // 0xB46648  110 + 8 * i

	// (?) Fills the tables above and sets TablesMade. Named by behavior.
	static void MakeTables();

	// The loading path's constructor: ObjectClass's, the fields below
	// (Type and WaveCount are not written), the facing and an empty cell
	// list of five slots; the wave joins Array (inlined AddItem) and the
	// tables are made once (MakeTables). Modelling: Type and WaveCount keep
	// their zero initializers where the executable leaves the allocator's
	// bytes; the class factory's Load lays the saved image over both before
	// anything reads them, and a failed load ends the game's load, so no
	// mod sees them.
	WaveClass();

	// A wave from `from` to `to` (TechnoClass::Fire passes its aim and its
	// FLH) for `owner` at `target`. The fields are set as the loading
	// constructor sets them, with the target, kind and owner. A wave
	// shorter than 240 leptons on the ground plane (the root of dx * dx +
	// dy * dy, the sum in 32 bits) is UnInit (ObjectClass's, called
	// directly) and left at that: it gets no id and does not join Array.
	// Otherwise it gets an id (Create_ID) and joins Array, the tables are
	// made once, its shape is drawn (Draw_Magnetic for a magnetron,
	// Draw_NonMagnetic for the others), FacingIndex is the screen
	// direction (ScreenDirection8) from WaveStartMiddle to WaveEndSide2,
	// it leaves limbo at LimboCoords (WaveClass's Unlimbo, called
	// directly, facing 0), a laser wave (BigLaser, Laser) starts at scale
	// 1 with LaserEC 160 and its three points WaveEndSide1, WaveEndMiddle
	// and WaveEndSide2 in PointData_Pointer's first three, and the wave is
	// updated once (Update_Wave).
	WaveClass(CoordStruct const & from, CoordStruct const & to, TechnoClass * owner, WaveType type,
		AbstractClass * target);

	// Lays out a magnetron's wave from `from` to `to` (YRpp's name; no
	// pixel is drawn here). The ends as Draw_NonMagnetic finds them; the
	// far corners stand the ground length (the root stored as a float,
	// then truncated) along, the rise is over the full length (the height
	// counted, truncated). Four points (PointData_Counter 4) go to
	// MagPoints (PointData_Pointer): WaveEndSide1, WaveEndSide2,
	// WaveStartSide2, WaveStartSide1; the middles are not among them. The
	// magnetron's corners are all on the ends (along 0, 50 across).
	void Draw_Magnetic(CoordStruct const & from, CoordStruct const & to);

	// Lays out the other kinds' wave from `from` to `to` (YRpp's name; no
	// pixel is drawn here). The end is the reach of the kind (1.0; 1.05
	// for the lasers) along from `from` to `to`, 50 higher for a sonic
	// (or magnetron) wave; the start is as far back from `to` to `from`.
	// The start is LimboCoords and the wave's place (SetLocation, slot
	// 109), the end Pos0; both are given to the screen (WaveStartMiddle,
	// WaveEndMiddle; TacticalClass::CoordsToClient). Four corners from the
	// kind's table (along, across: sonic 30, 100; big laser 34, 44; laser
	// 27, 34; magnetron 30, 50), the far two the ground length (from the
	// start to the end, truncated) further along, rise over that length
	// from the start's height, are turned about Z by the ground angle
	// (the arc cosine of dx over the distance, negative when the start
	// lies further down the map than the end) and moved to the start:
	// WaveEndSide1Coord, WaveEndSide2Coord, WaveStartSide1Coord and
	// WaveStartSide2Coord, given to the screen as WaveEndSide1 ... Six
	// points (PointData_Counter 6) go to SonicPoints (PointData_Pointer):
	// WaveEndSide1, WaveEndMiddle, WaveEndSide2, WaveStartSide2,
	// WaveStartMiddle, WaveStartSide1. Last, Facing is a copy of the
	// owner's SecondaryFacing (Owner read unchecked; a wave without one
	// keeps its own under WaveNoOwnerFacing). Every step chops
	// (runtime/fpu.h).
	void Draw_NonMagnetic(CoordStruct const & from, CoordStruct const & to);

	// Moves the wave on a frame (YRpp's name). A sonic wave whose head
	// (MatrixScale1) is more than 0.1 ahead of its tail (MatrixScale2)
	// ends (ShouldEnd); a magnetron at WaveEC 19 (1 / 0.05f truncated) goes
	// back to 64 and counts a round (WaveCount). The wave stops traveling
	// and ends unless it has a target and an owner, WaveEC is not 19 and
	// the owner still aims at the target (TechnoClass::Target) and, but
	// for a magnetron, the owner's Location is within six cell diagonals
	// (0xB45D80) of the target's centre. A traveling wave is laid out
	// again between the owner's FLH (slot 44, weapon 0) and the target's
	// centre (slot 22): Draw_NonMagnetic from the FLH; for a magnetron
	// Draw_Magnetic, from the target to the FLH when the target is a
	// vehicle (slot 11), from the FLH otherwise. While traveling and below
	// 1, the head grows by 0.05f (1 above 0.98) and the leading points go
	// there along the sides (and the middle) from start to end; an ending
	// wave's tail grows by 0.05f once it is no more than half a step past
	// the head, and the wave is gone (UnInit, slot 62, nothing more) when
	// the tail reaches the head, otherwise the trailing points go to the
	// tail. Then FindCells.
	void Update_Wave();

	// (?) The cells the wave covers, into Cells (emptied first). A
	// traveling wave walks from LimboCoords to Pos0 in steps of 0.05 up to
	// the head (MatrixScale1) and half a step more, adding each cell it
	// enters (not its first). A stopped wave walks from the tail
	// (MatrixScale2) the same way along the middle line and one side (side
	// 1 for a FacingIndex below 4, otherwise side 2, through LerpCoords
	// with the scale as a float), each from the cell of its end; the
	// middle and side 2 compare cells through CellStruct's operator!=
	// (0x5AC370) and join through AddCell. Named by behavior.
	void FindCells();

	// Slot 8 (+0x20), the deleting destructor with the body inline: the
	// wave is announced as gone and leaves Array; its cell list is
	// emptied (slot 3) and gives its storage back; then ObjectClass's
	// destructor.
	~WaveClass() override;

	// Slot 3 (+0x0C), IPersist: the class id
	// {0E272DCD-9C0F-11D1-B709-00A024DDAFD1}; E_POINTER without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 5 (+0x14): ObjectClass's part (ObjectClass::Load), whose
	// failure is the answer; then the no-init constructor's work over the
	// image (the point pointers cleared, the facing and Cells made again,
	// Cells empty), the point pointer set again (MagPoints for a
	// magnetron, else SonicPoints), Target and Owner to the swizzle
	// manager, the number of cells and each cell's 32-bit id read back
	// into Cells and handed to the swizzle manager. The last read's
	// answer; a failed read is the answer at once.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass's part (Internal_Save, whose answer is
	// not looked at), then the number of cells and each cell's pointer,
	// four bytes each. The answer is that of the last write made: a
	// failed write ends the saving.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Not game functions: ObjectClass's image and the wave's own fields at
	// their offsets (see AbstractClass::Pack_Image). Target and Owner
	// travel as their ids, which Load swizzles; the two point pointers,
	// which Load clears and sets again, are left as they are; of Cells only
	// the vector's words are written (its cells travel after the image).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 10 (+0x28): ObjectClass's handling, then a dead owner or target
	// is forgotten.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 11 (+0x2C). 0x7631F0: mov eax, 0x2B.
	// gamemd 0x7631F0 WaveClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Wave; }

	// Slot 12 (+0x30): the object's size, 0x240 bytes.
	// gamemd 0x75F880 WaveClass::Size() const
	int Size() const override { return 0x240; }

	// Slot 23 (+0x5C): by kind. Sonic: Update_Wave, every cell of Cells
	// is hit (DamageArea at the cell's centre), and one frame of WaveEC
	// goes; magnetron: Update_Wave and one frame of WaveEC. When WaveEC
	// runs below 0 the wave is gone (UnInit, slot 62); otherwise
	// ObjectClass's Update follows. Lasers: LaserEC loses 6 and below 32
	// the wave is gone; nothing else. Other kinds: nothing.
	void Update() override;

	// (?) The magnetron's part of Update as a function of its own (no
	// caller; the switch has its own copy): Update_Wave, one frame of
	// WaveEC, UnInit below 0, otherwise ObjectClass's Update. Named by
	// behavior.
	void UpdateMagnetron();

	// (?) The lasers' part of Update as a function of its own (0x7610D0,
	// no caller; the switch has its own copy): LaserEC loses 6, and below
	// 32 the wave is gone (UnInit, slot 62). Named by behavior.
	void UpdateLaser();

	// The wave hits what is at `location` (YRpp's name): with an owner,
	// the objects of the cell there (those on its bridge when the cell is
	// a bridge head and the wave is at least four levels above the cell)
	// other than the owner that are alive, on the map, out of limbo and
	// not without health take the owner's weapon 0 AmbientDamage through
	// its warhead, from the owner (ReceiveDamage, slot 91, distance 0).
	// Quirk kept: one damage word serves them all, so each takes what the
	// one before left in it. A wall overlay is damaged by AmbientDamage
	// (DamageWall); a destroyable cliff falls (MapClass::DestroyCliff) on a
	// draw of 0..99 below [CombatDamage] CollapseChance.
	void DamageArea(CoordStruct const & location) const;

	// Slot 30 (+0x78): always the Air layer (mov eax, 3).
	// gamemd 0x75F890 WaveClass::InWhichLayer() const
	Layer InWhichLayer() const override { return Layer::Air; }

	// Slot 34 (+0x88): a wave has no type (xor eax, eax).
	// gamemd 0x75F8A0 WaveClass::GetType() const
	ObjectTypeClass * GetType() const override { return nullptr; }

	// Slot 53 (+0xD4): while the game runs and the wave is not in limbo:
	// it disappears for good (slot 55), is marked up (slot 73), leaves the
	// display and the logic list, is undiscovered (slot 71) and goes into
	// limbo with its redraw flag cleared. True then; false otherwise.
	// ObjectClass's steps without the selection, the sounds, the type
	// tests and the alpha shape.
	bool Limbo() override;

	// Slot 54 (+0xD8): while the game runs, for a wave in limbo that is
	// not on the map: outside scenario setup the cell under `coords` must
	// be free for it (IsCellOccupied, slot 107, asked with facing -1, the
	// height of `coords` as the level and the bridge flag set); then it
	// leaves limbo, takes `coords` as its place (slot 109) and is marked
	// down (slot 73). When that worked a wave that is alive is given to
	// the display (unless its layer is none) and to the logic list, and
	// the answer is true. `facing` is not read.
	// Quirk kept: when the mark fails the wave stays out of limbo.
	bool Unlimbo(CoordStruct const & coords, DirType facing) override;

	// Slot 69 (+0x114): nothing with fog of war on when both ends
	// (LimboCoords and Pos0) are fogged (MapClass::IsLocationFogged);
	// otherwise the drawer of the wave's Type: DrawSonic, DrawLaser for
	// both lasers, DrawMagnetron. The slot is const in ObjectClass's
	// declaration; the drawers write the wave's rows and offsets, so they
	// are called on the wave itself (const_cast).
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override;

	// (?) The sonic wave's ripple on DSurface::Temp: the polygon of
	// PointData_Pointer's PointData_Counter points (ConvexPolygonSpans into
	// PointData2) moved by `location` less WaveStartMiddle (and down by
	// DSurface::ViewBounds.Y), each pixel of it whose depth word
	// (ZBuffer::Instance) is above the row's depth (the buffer's Unknown24
	// less the height of LimboCoords, the row and 2, as a word) shaded by
	// ShadeSonicPixel(x, the move's X, |row less the move's Y less
	// WaveStartMiddle.Y|, the pixel). The rows that end in the bounds
	// (the last one included) are walked down and each row left to right
	// for FacingIndex 2 to 5, up and right to left otherwise (the ripple
	// reads the pixel FacingIndex points at, still undrawn). Quirk kept:
	// when the rows (with a row of the surface's width more) end before
	// the buffer's tail the walk keeps three pixels inside the bounds and
	// reads the depth words straight on; otherwise two, each word through
	// ZBuffer::GetBuffer. The surface is unlocked and the rows freed
	// (PointData2_Pointer null again) after. Named by behavior.
	void DrawSonic(Point2D const * location, RectangleStruct const * bounds);

	// (?) The same for the magnetron's wave, through ShadeMagneticPixel:
	// the same code but for the shader. Named by behavior.
	void DrawMagnetron(Point2D const * location, RectangleStruct const * bounds);

	// (?) A laser's beam, only at the highest detail level
	// (GameOptionsClass DetailLevel 2): the polygon's pixels found as by
	// DrawSonic, always walked down and left to right, each one in front
	// of the depth buffer made redder by LaserEC / 4 and bluer by
	// LaserEC * 3 / 8 (each cut to 255). Quirk kept: the walk that reads
	// the depth words straight on keeps to the bounds with their far
	// edges included (one pixel past the rectangle); the other one keeps
	// two pixels inside. Named by behavior.
	void DrawLaser(Point2D const * location, RectangleStruct const * bounds);

	// (?) A pixel of the sonic wave's ripple (Type Sonic; the drawer
	// 0x75FA90 calls it for every pixel it touches): `pixel` takes the
	// colour of the pixel ColorData[i] words away, its green and blue
	// raised by RadiusTable[i] / 256 (each cut to 255), its red kept. i is
	// the size of the ripple at that place: SineTable at the distance
	// (DistanceTable[row][|x - WaveStartMiddle.X - y|]) plus WaveEC, made
	// positive. The callers keep the indices within the tables. Named by
	// behavior.
	void ShadeSonicPixel(int x, int y, int row, unsigned short * pixel);

	// (?) Warms one pixel: its red raised by amount / 4 ((amount << 6)
	// >> 8) and its blue by amount * 96 >> 8, each cut at 255 (not below
	// 0), green kept; components unpacked and packed with the display's
	// shifts as ShadeSonicPixel does. Two stack arguments, ECX not read
	// (ret 8). No caller. Named by behavior.
	static void TintPixel(unsigned short * pixel, int amount);

	// (?) The same for the magnetron's wave (the drawer 0x7602E0): the
	// slow table (SlowSineTable), the size cut to 9, blue raised by four
	// times RadiusTable[i] / 256 and red by half of it, green kept. Named
	// by behavior.
	void ShadeMagneticPixel(int x, int y, int row, unsigned short * pixel);

	// Not a game function: library Beta 2's custom beam's pixel
	// (Library::Beta2::Beam_Channel with Drawn_Beam's value), the sonic
	// ripple's otherwise. LIBRARY Beta2.
	void ShadeBeamPixel(int x, int y, int row, unsigned short * pixel);

	// (?) The word offsets of the eight neighbours of a pixel of
	// DSurface::Temp (its pitch, slot 29, halved), clockwise from north
	// (PitchData), and the ripple's offsets (ColorData 0 to 12): none for
	// the first two sizes, then one, two and three steps in the wave's
	// direction (PitchData[FacingIndex], FacingIndex 0 to 7). ColorData[13]
	// is left alone. Named by behavior.
	void SetPixelOffsets();

	// (?) The cell at `cell` (MapClass::GetCellAt) joins Cells unless it
	// is there already (FindItemIndex, slot 4); a full list that cannot
	// grow leaves it out. Named by behavior.
	void AddCell(CellStruct const & cell);

	AbstractClass * Target = nullptr;                  // +0xAC
	WaveType Type = WaveType::Sonic;                   // +0xB0
	CoordStruct LimboCoords{0, 0, 0};                  // +0xB4
	CoordStruct Pos0{0, 0, 0};                         // +0xC0
	Point2D WaveStartMiddle{0, 0};                     // +0xCC
	Point2D WaveEndMiddle{0, 0};                       // +0xD4
	Point2D WaveEndSide1{0, 0};                        // +0xDC
	Point2D WaveEndSide2{0, 0};                        // +0xE4
	Point2D WaveStartSide1{0, 0};                      // +0xEC
	Point2D WaveStartSide2{0, 0};                      // +0xF4
	CoordStruct WaveEndSide1Coord{0, 0, 0};            // +0xFC
	CoordStruct WaveEndSide2Coord{0, 0, 0};            // +0x108
	CoordStruct WaveStartSide1Coord{0, 0, 0};          // +0x114
	CoordStruct WaveStartSide2Coord{0, 0, 0};          // +0x120
	bool IsTraveling = true;                           // +0x12C
	bool ShouldEnd = false;                            // +0x12D
	unsigned char field_12E = 0;                       // +0x12E
	unsigned char field_12F = 0;                       // +0x12F
	int WaveEC = 100;                                  // +0x130  frames left (sonic, magnetron); the ripple's phase
	int WaveCount = 0;                                 // +0x134
	double MatrixScale1 = 0.0;                         // +0x138
	double MatrixScale2 = 0.0;                         // +0x140
	int PointData_Counter = 0;                         // +0x148
	Point2D * PointData_Pointer = nullptr;             // +0x14C  SonicPoints, or MagPoints for a magnetron
	Point2D SonicPoints[6] = {};                       // +0x150
	Point2D MagPoints[4] = {};                         // +0x180
	// PointData_Counter and PointData_Pointer are the polygon of
	// wave/wavepolygon.h (PolygonPointList), these three its rows
	// (PolygonSpanList: Length, YStart, Spans), in the same order.
	int PointData2_X = 0;                              // +0x1A0
	int PointData2_Y = 0;                              // +0x1A4
	PolygonSpan * PointData2_Pointer = nullptr;        // +0x1A8
	int PitchData[8] = {};                             // +0x1AC  word offsets of the eight neighbours
	int FacingIndex = 0;                               // +0x1CC
	int LaserEC = 0;                                   // +0x1D0  lasers: 160 at the start, 6 less a frame
	TechnoClass * Owner = nullptr;                     // +0x1D4
	FacingClass Facing;                                // +0x1D8
	DynamicVectorClass<CellClass *> Cells;             // +0x1F0  (Items +0x1F4, Count +0x200)
	int ColorData[14] = {};                            // +0x208  word offsets of the ripple's sizes
};

// (?) The point at `t` of the way from `from` to `to` (to * t + from *
// (1 - t) per component on the x87, truncated) into `result`, which is the
// answer. A __fastcall (result in ECX, from in EDX). Named by behavior; the
// 2-D form of LerpCoords (0x75F540).
Point2D * LerpPoint(Point2D * result, Point2D const * from, Point2D const * to, float t);
