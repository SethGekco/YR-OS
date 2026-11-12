#pragma once

#include "facing/facingclass.h"
#include "object/objectclass.h"
#include "runtime/vectorclass.h"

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
// A minimal declaration: the class's small slots and the fields they
// touch (names and offsets from YRpp). Not converted: the constructor
// (the default constructor is the loading path and the tests'), Load
// (slot 5, 0x75F650; AbstractClass's answer 0 meanwhile), Update (slot
// 23, 0x760F50) and DrawIt (slot 69, 0x75F9F0), both pure below: the
// class is abstract until they exist.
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

	WaveClass() = default;

	// Slot 8 (+0x20), the deleting destructor with the body inline: the
	// wave is announced as gone and leaves Array; its cell list is
	// emptied (slot 3) and gives its storage back; then ObjectClass's
	// destructor.
	~WaveClass() override;

	// Slot 3 (+0x0C), IPersist: the class id
	// {0E272DCD-9C0F-11D1-B709-00A024DDAFD1}; E_POINTER without `id`.
	long GetClassID(ClassID * id) const override;

	// Slot 6 (+0x18): AbstractClass's part (Internal_Save, whose answer is
	// not looked at), then the number of cells and each cell's pointer,
	// four bytes each. The answer is that of the last write made: a
	// failed write ends the saving.
	long Save(IStream * stream, int clearDirty) override;

	// Slot 10 (+0x28): ObjectClass's handling, then a dead owner or target
	// is forgotten.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 11 (+0x2C). 0x7631F0: mov eax, 0x2B.
	// gamemd 0x7631F0 WaveClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Wave; }

	// Slot 12 (+0x30): the object's size, 0x240 bytes.
	// gamemd 0x75F880 WaveClass::Size() const
	int Size() const override { return 0x240; }

	// Slot 23 (+0x5C). Pure: WaveClass's body (0x760F50) is not
	// converted.
	void Update() override = 0;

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

	// Slot 69 (+0x114). Pure: WaveClass's body (0x75F9F0) is not
	// converted.
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override = 0;

	// (?) A pixel of the sonic wave's ripple (Type Sonic; the drawer
	// 0x75FA90 calls it for every pixel it touches): `pixel` takes the
	// colour of the pixel ColorData[i] words away, its green and blue
	// raised by RadiusTable[i] / 256 (each cut to 255), its red kept. i is
	// the size of the ripple at that place: SineTable at the distance
	// (DistanceTable[row][|x - WaveStartMiddle.X - y|]) plus WaveEC, made
	// positive. The callers keep the indices within the tables. Named by
	// behavior.
	void ShadeSonicPixel(int x, int y, int row, unsigned short * pixel);

	// (?) The same for the magnetron's wave (the drawer 0x7602E0): the
	// slow table (SlowSineTable), the size cut to 9, blue raised by four
	// times RadiusTable[i] / 256 and red by half of it, green kept. Named
	// by behavior.
	void ShadeMagneticPixel(int x, int y, int row, unsigned short * pixel);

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
	int PointData2_X = 0;                              // +0x1A0
	int PointData2_Y = 0;                              // +0x1A4
	int PointData2_Pointer = 0;                        // +0x1A8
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
