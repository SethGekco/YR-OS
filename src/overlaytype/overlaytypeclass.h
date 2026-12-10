#pragma once

#include "runtime/vectorclass.h"
#include "types/objecttypeclass.h"

class AnimTypeClass;
enum class LandType : int;

// An overlay type (walls, ore, crates, rubble; [OverlayTypes] in
// rulesmd.ini): an ObjectTypeClass (0x294 bytes) followed by the keys
// below, 0x2BC bytes in all (YRpp OverlayTypeClass.h). The default
// constructor is the loading path (see AbstractTypeClass()).
class OverlayTypeClass : public ObjectTypeClass
{
public:
	// Slot 13 (+0x34): AbstractTypeClass's sum (ObjectTypeClass adds
	// nothing), then ArrayIndex, Land, DamageLevels and Strength as ints
	// and Wall, Tiberium, Crate, CrateTrigger and Explodes as bools.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 39 (+0x9C): the overlay's picture, loaded on the first call when
	// the type has none and ImageLoaded (+0x2AF) asks for one: the file is
	// ImageFile and the theater's extension for a Theater type, or
	// ImageFile + ".SHP" with the theater's letter in second place
	// (ImageName_SetTheaterLetter) for a NewTheater type, read whole
	// through CCFileClass; ImageAllocated is set when it was found. A type
	// with neither flag names no file (the original's name is whatever its
	// stack held). Loading fills Image: the original is not const.
	SHPStruct * GetImage() const override;

	// Slot 40 (+0xA0), new in this class (YRpp's name): frame `frame` of
	// the picture (GetImage, slot 39) drawn on DSurface::Temp through the
	// theater palette (x_PAL), centred at `point` moved by the corner of
	// DSurface::ViewBounds and by (30, 15), within `bounds`: flags 0x600,
	// brightness 1000, nothing else (CC_Draw_Shape). The executable's
	// parameters are not const.
	virtual void Draw(Point2D const * point, RectangleStruct const * bounds, int frame) const;

	// Slot 3 (+0x0C), IPersist: the class id
	// {5AF2CE79-0634-11D2-ACA4-006008055BB5}; E_POINTER without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// gamemd 0x5FEF00 OverlayTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::OverlayType; }

	// Slot 12 (+0x30): the object's size, 0x2BC bytes.
	// gamemd 0x5FEF10 OverlayTypeClass::Size() const
	int Size() const override { return 0x2BC; }

	// Slot 16 (+0x40): mov eax, [ecx+0x294].
	// gamemd 0x5FEF20 OverlayTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// Slot 27 (+0x6C), YRpp vt_entry_6C: `source` copied to `dest`, the
	// same body as ObjectTypeClass's (0x41CF80) at an address of its own.
	// gamemd 0x5FEA30 OverlayTypeClass::vt_entry_6C(CoordStruct *, CoordStruct *) const
	CoordStruct * vt_entry_6C(CoordStruct * dest, CoordStruct * source) const override
	{
		*dest = *source;
		return dest;
	}

	// Slot 36 (+0x90): one cell and the terminator, a static of this class's
	// own (0xAC1640 in the executable, made on the first call).
	CellStruct * GetFoundationData(bool includeBib) const override;

	// Slot 25 (+0x64): the INI's lookup state is reset and ObjectTypeClass's
	// reader runs; false when it fails. Then from the type's section (ID):
	// Land (ReadLandType), Strength, Wall, Tiberium, Crate, CrateTrigger,
	// Explodes, Overrides, CellAnim (AnimTypeClass::FindOrAllocate of a
	// value that is not empty; the old one kept otherwise); DamageLevels
	// from the art INI (CCINIClass::INI_Art) under the image's name
	// (ImageFile, +0x1F8). A tiberium gets Armor 6 and, while Land is 0
	// (clear), Land 5 (tiberium). Without a theater picture (Theater) and
	// not loaded yet (ImageLoaded), Image is ImageFile + ".SHP" from the
	// MIX files (MixFileClass::Retrieve, as a shape). Then RadarColor
	// (CCINIClass::Read3Bytes, the old colour the default),
	// NoUseTileLandType, IsVeinholeMonster, IsVeins, ChainReaction,
	// DrawFlat, IsARock and IsRubble. True. Every value's default is the
	// field's own.
	bool LoadFromINI(INIClass * ini) override;

	// Slot 35 (+0x8C): a new overlay of this type, off the map (the
	// zero cell, a static of this class's own at 0xAC1608) for no house
	// (owner index -1; `owner` is not used). Null only when the
	// allocation fails.
	ObjectClass * CreateObject(HouseClass * owner) override;

	// The index in Array of the first type whose ID is `id` (the
	// executable's case-insensitive compare; the ID first), or -1; -1 for
	// a null `id`. The count is read again each time round. The
	// executable takes `id` in ECX.
	static int FindIndex(char const * id);

	// The type whose ID is `name` (the executable's case-insensitive
	// compare, the ID first), made when there is none (a new
	// OverlayTypeClass, which adds itself to Array); null for "<none>" and
	// "none", or when the allocation fails. The executable takes `name` in
	// ECX.
	static OverlayTypeClass * FindOrAllocate(char const * name);

	// (?) The theater's pictures of every type (named by behavior; YRpp
	// has none; the executable takes `theater` in ECX). A type not yet
	// ImageLoaded (+0x2AF) gets, when Theater, ImageFile with the
	// theater's extension, when NewTheater, ImageFile + ".SHP" with the
	// theater's letter (ImageName_SetTheaterLetter), from the mix files
	// (MixFileClass::Retrieve as a shape); not found, the generic letter
	// (ImageName_SetGenericLetter) is tried once more. Neither flag: left
	// alone. An ImageLoaded Theater or NewTheater type frees an allocated
	// picture (Image and ImageAllocated cleared) for GetImage to load on
	// demand.
	static void Init(int theater);

	// Slot 32 (+0x80): makes an overlay of this type at `mapCoords` for no
	// house (owner index -1; `owner` is not used): always true (the
	// executable only answers false when the allocation fails).
	bool SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner) override;

	// (?) The colour of frame `frame` of the overlay's picture (the frame
	// header's colour, SHPStruct::GetColor), for the radar: the picture is
	// GetImage's (slot 39), or CellAnim's when the type has none; black
	// when neither has one. Quirk kept: for the overlay types numbered 127
	// to 138 and 147 to 158 green and blue change places. Named by
	// behavior.
	ColorStruct * GetFrameColor(ColorStruct * result, int frame);

	// All overlay types: the DynamicVectorClass<OverlayTypeClass*> at
	// 0xA83D80. ArrayItems and ArrayCount are references into it, kept for
	// the code written against the pair (the wall and ore tests index
	// Items by OverlayTypeIndex).
	static DynamicVectorClass<OverlayTypeClass *> Array;
	static OverlayTypeClass **& ArrayItems; // 0xA83D84
	static int & ArrayCount;                // 0xA83D90

	int ArrayIndex = -1;                 // +0x294
	LandType Land;                       // +0x298  YRpp: LandType (initialized in the constructor)
	AnimTypeClass * CellAnim = nullptr;  // +0x29C
	int DamageLevels = 0;                // +0x2A0
	int Strength = 0;                    // +0x2A4  YRpp's name; hides ObjectTypeClass::Strength as YRpp does
	bool Wall = false;                   // +0x2A8
	bool Tiberium = false;               // +0x2A9
	bool Crate = false;                  // +0x2AA
	bool CrateTrigger = false;           // +0x2AB
	bool NoUseTileLandType = false;      // +0x2AC
	bool IsVeinholeMonster = false;      // +0x2AD
	bool IsVeins = false;                // +0x2AE
	bool ImageLoaded = false;            // +0x2AF
	bool Explodes = false;               // +0x2B0
	bool ChainReaction = false;          // +0x2B1
	bool Overrides = false;              // +0x2B2
	bool DrawFlat = false;               // +0x2B3
	bool IsRubble = false;               // +0x2B4
	bool IsARock = false;                // +0x2B5
	ColorStruct RadarColor{};            // +0x2B6

	OverlayTypeClass();

	// The type named `id`: one damage level, strength 1, NoUseTileLandType
	// and DrawFlat set, everything else clear; as an object type it is
	// invisible on the radar, not selectable, insignificant and allows no
	// cell content. It gets a new unique id and joins Array, ArrayIndex
	// its place there.
	explicit OverlayTypeClass(char const * id);

	// Slot 8 (+0x20), the deleting destructor with the body inline: the
	// type is announced as gone (AnnounceExpiredPointer, which reaches
	// RulesClass::Instance) and leaves Array; then ObjectTypeClass's
	// destructor.
	~OverlayTypeClass() override;

	// The body of the loading constructor (YRpp's noinit_t, 0x5FE3C0; Load
	// has it in line), run in place on a loaded type: ObjectTypeClass's
	// (ConstructNoInit), then the vtables, which the object has.
	void ConstructNoInit();

	// Slot 5 (+0x14), IPersistStream: ObjectTypeClass's part
	// (ObjectTypeClass::Load); on success the voxels and the theater shape
	// are loaded again (LoadVoxel, LoadTheaterImage), CellAnim is handed to
	// the swizzle manager and, unless ImageLoaded (+0x2AF; the picture is
	// then demand-loaded by GetImage), a type with no Image gets its shape
	// from the mix files (MixFileClass::Retrieve as a shape): ImageFile and
	// the theater's extension for a Theater type, otherwise ImageFile +
	// ".SHP" with the theater's letter (ImageName_SetTheaterLetter). 0 on
	// success, else ObjectTypeClass's failure.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): ObjectTypeClass::Save; any success is 0.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Not game functions: ObjectTypeClass's image and the keys from +0x294
	// to +0x2B8 at their offsets, CellAnim as the four bytes a saved game
	// holds (see AbstractClass::Pack_Image).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;
};
