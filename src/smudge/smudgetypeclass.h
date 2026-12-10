#pragma once

#include "runtime/vectorclass.h"
#include "types/objecttypeclass.h"

class SmudgeClass;

// A smudge type (craters and scorch marks; [SmudgeTypes] in rulesmd.ini,
// YRpp SmudgeTypeClass.h): an ObjectTypeClass (0x294 bytes) and five
// fields, 0x2A4 bytes in all. The vtable (0x7F3528) is ObjectTypeClass's
// 40 slots and one more, with twelve entries of its own: 3, 5, 6, 8, 11,
// 12, 13, 16, 25, 32, 35 and 40.
class SmudgeTypeClass : public ObjectTypeClass
{
public:
	// Every smudge type, in creation order: the
	// DynamicVectorClass<SmudgeTypeClass*> at 0xA8EC18. MERGE: defined
	// here by value until tools/initializers.py generates the global (it
	// skipped it while the class did not exist).
	static DynamicVectorClass<SmudgeTypeClass *> Array;

	// The loading path and the tests (see AbstractTypeClass()): not in
	// Array.
	SmudgeTypeClass() = default;

	// A type named `id`: ObjectTypeClass's defaults, then one cell wide
	// and high, neither crater nor burn, RadarInvisible, Insignificant and
	// Immune on, Selectable, LegalTarget and AllowCellContent off; a new
	// unique id; appended to Array, and ArrayIndex found by searching
	// Array for it (-1 when the vector could not grow).
	explicit SmudgeTypeClass(char const * id);

	// Slot 8 (+0x20), the deleting destructor with the body inline: the
	// image is freed whenever there is one (ImageAllocated is not asked:
	// LoadFromIniList reads images of the type's own without setting it),
	// the type is announced as gone and leaves Array; then
	// ObjectTypeClass's destructor.
	~SmudgeTypeClass() override;

	// The loading constructor (YRpp's noinit_t, 0x6B5370), run in place by
	// Load: ObjectTypeClass's (0x5F7320), then the four vtable words: the
	// language's part here.
	void ConstructNoInit();

	// Slot 3 (+0x0C), IPersist: the class id
	// {5AF2CE78-0634-11D2-ACA4-006008055BB5}; E_POINTER without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 5 (+0x14): ObjectTypeClass::Load; a failure is answered as it
	// is. Then the no-init constructor in place, the voxels and the
	// theater shape loaded again (LoadVoxel, LoadTheaterImage); 0.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): ObjectTypeClass::Save; any success is 0.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Not game functions: the five fields at their offsets in the saved
	// image (see AbstractClass::Pack_Image).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 11 (+0x2C). 0x6B6130: mov eax, 0x1E.
	// gamemd 0x6B6130 SmudgeTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::SmudgeType; }

	// Slot 12 (+0x30): the object's size, 0x2A4 bytes.
	// gamemd 0x6B6140 SmudgeTypeClass::Size() const
	int Size() const override { return 0x2A4; }

	// Slot 13 (+0x34): AbstractTypeClass's part (ObjectTypeClass adds
	// nothing), then ArrayIndex, Crater, Burn, Width and Height.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 25 (+0x64): the INI's lookup state is reset (once more:
	// ObjectTypeClass's reader resets it too), then ObjectTypeClass's
	// reader; false when that is. Then the type's section: Crater, Burn,
	// Width and Height (the current values the defaults), and the shape
	// is fetched again: "<ImageFile>.<theater extension>" for a Theater
	// type, else "<ImageFile>.SHP" (MixFileClass::Retrieve, not as a
	// shape), whatever Image held before (not freed). True. The argument
	// is a CCINIClass in the executable.
	bool LoadFromINI(INIClass * ini) override;

	// Slot 40 (+0xA0), the class's own (YRpp DrawIt): draws frame 0 of the
	// type's shape (GetImage, slot 39; nothing without one) on
	// DSurface::Temp through the light palette of the cell `mapCoords`,
	// at `point` moved back to the smudge's first cell: for the part
	// `smudgeData` (row * Width + column, see PlaceAt) by 30 pixels per
	// row less column across and 15 per row and column up. Clipped to
	// `bounds`, flags 0xE00, Z adjusted by -1 - AdjustForZ(`height`), the
	// cell's Intensity_Terrain as the brightness.
	virtual void DrawIt(Point2D const * point, RectangleStruct const * bounds, int smudgeData, int height,
		CellStruct const * mapCoords) const;

	// Slot 16 (+0x40).
	// gamemd 0x6B6150 SmudgeTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// Slot 32 (+0x80): a new smudge of the type at the middle of cell
	// `mapCoords`, height 0 (the SmudgeClass constructor with owner -1).
	// True when the object could be had; `owner` is not read.
	bool SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner) override;

	// Slot 35 (+0x8C): a new smudge of the type that is put nowhere (the
	// zero coordinates at 0xB0B7A8); null without memory. `owner` is not
	// read.
	ObjectClass * CreateObject(HouseClass * owner) override;

	// (?) The index in Array of the type whose ID is `id`
	// (case-insensitive), -1 for none and for a null `id`. A __fastcall
	// static with the name in ECX. Named by behavior.
	static int FindIndex(char const * id);

	// (?) The type named `id`: none for "<none>" and "none"
	// (case-insensitive); else the first type of Array with that ID, and
	// when there is none a new type of that name (null without memory).
	// A __fastcall static with the name in ECX. Named by behavior, after
	// the other type classes' FindOrAllocate.
	static SmudgeTypeClass * FindOrAllocate(char const * id);

	// For every type with the Theater flag: the file ID + "." + the
	// extension of theater `theater` is read whole (CCFileClass,
	// ReadWholeFile) and becomes Image, null when the file does not exist.
	// The image the type had is neither freed nor asked about, and
	// ImageAllocated is left alone. A __fastcall static with the theater
	// in ECX. The original indexes the theater table with whatever it is
	// given; a theater outside the six reads no file here.
	static void LoadFromIniList(int theater);

	// (?) Whether a smudge of this type may be laid with its top left on
	// `cell`: every one of its Width x Height cells must be flat ground
	// with no smudge and no overlay yet, on a tile whose type is
	// Morphable (a tile index outside IsometricTileTypeClass::Array reads
	// type 0), and, unless `ignoreBuildings`, without a building. Named
	// by behavior.
	// Quirk kept: the map-legality test (MapClass::CoordinatesLegal) is
	// made for `cell` itself on every pass, never for the cell being
	// looked at.
	bool CanPlaceHere(CellStruct const * cell, bool ignoreBuildings) const;

	// (?) Writes the smudge into its Width x Height cells from `cell` on:
	// each cell's SmudgeTypeIndex becomes ArrayIndex and its SmudgeData
	// the cell's number within the smudge (row * Width + column, as a
	// byte), and the cell is marked for redraw. Named by behavior.
	void PlaceAt(CellStruct const * cell) const;

	// (?) Lays one random smudge at `coords`: of the Burn types
	// (CreateRandomBurn, 0x6B59A0) or of the Crater types
	// (CreateRandomCrater, 0x6B5C90). Named by behavior. Nothing happens
	// on the zero cell. Of the types that can be placed on the cell
	// (CanPlaceHere with `big` as ignoreBuildings) those that fit are
	// preferred: with `big` the ones more than one cell wide and high;
	// without it the one-cell ones, or any once `width` is above 60 and
	// `height` above 50. One of the preferred (or, when there is none, of
	// all placeable ones) is drawn with the scenario's generator and a
	// SmudgeClass of it is made at `coords`. The answer is always false.
	// __fastcall statics (coords in ECX, width in EDX).
	static bool CreateRandomBurn(CoordStruct const & coords, int width, int height, bool big);
	static bool CreateRandomCrater(CoordStruct const & coords, int width, int height, bool big);

	int ArrayIndex = -1;  // +0x294
	int Width = 0;        // +0x298  in cells
	int Height = 0;       // +0x29C
	bool Crater = false;  // +0x2A0
	bool Burn = false;    // +0x2A1
};
