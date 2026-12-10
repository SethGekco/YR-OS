#pragma once

#include "runtime/vectorclass.h"
#include "types/objecttypeclass.h"

// A terrain object type (trees, rocks; [TerrainTypes] in rulesmd.ini): an
// ObjectTypeClass (0x294 bytes) followed by the keys below, 0x2BC bytes in
// all. Names and offsets from YRpp's TerrainTypeClass.h; the default
// constructor is the loading path (see AbstractTypeClass()).
class TerrainTypeClass : public ObjectTypeClass
{
public:
	TerrainTypeClass() = default;

	// A new type named `id` (YRpp's constructor): ObjectTypeClass's,
	// then the fields below cleared (ArrayIndex -1) but the occupation
	// bits, 7 (all three sub-cells) in both theaters; RadarInvisible,
	// IsLogic and Insignificant set, Selectable and LegalTarget cleared;
	// appended to Array (AddItem inline) and ArrayIndex set to its place
	// there (the first entry that is this type; -1 when the list could not
	// grow); Strength -1 and Armor 6 last.
	explicit TerrainTypeClass(char const * id);

	// The type named `name` (case-insensitive) from Array, made with the
	// INI constructor (0x2BC bytes) when there is none; null for "<none>"
	// or "none" (either case) and a failed allocation. YRpp's
	// FindOrAllocate. The name is not checked for null.
	static TerrainTypeClass * FindOrAllocate(char const * name);

	// The index in Array of the type named `name` (case-insensitive, the
	// name first to _stricmp); -1 for a null name or none found. YRpp's
	// FindIndex (fastcall, the name in ECX).
	static int FindIndex(char const * name);

	// (?) The theater's images loaded again (a static with the theater in
	// ECX): every type marked Theater frees the image it allocated
	// (ImageAllocated), then reads the whole file ID.EXT (the theater's
	// Extension) as its new Image (a CCFileClass, ReadWholeFile), not
	// marked allocated. Named by behavior (YRpp has no name); a loaded game
	// calls it.
	static void Init(int theater);

	// Slot 8 (+0x20), the deleting destructor with the body inline: the
	// image is let go, the type is announced as gone
	// (AbstractClass::AnnounceExpiredPointer, "removed") and leaves Array;
	// ObjectTypeClass's destructor follows. Image is freed (operator
	// delete), though the picture is MixFileClass::Retrieve's, which keeps
	// answering it for that name (see FIX TerrainImageNotFreed, which only
	// forgets it).
	~TerrainTypeClass() override;

	// The loading constructor (YRpp's noinit_t, 0x71DBD0), run in place by
	// Load: ObjectTypeClass's (0x5F7320), then the four vtable words: the
	// language's part here.
	void ConstructNoInit();

	// Slot 3 (+0x0C), IPersist: the class id
	// {5AF2CE7B-0634-11D2-ACA4-006008055BB5}; E_POINTER without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 5 (+0x14): ObjectTypeClass::Load; on success the voxels and the
	// theater shape are loaded again (LoadVoxel, LoadTheaterImage) and
	// FoundationData points at the entry of Foundations the loaded
	// Foundation names. 0, or the failed read's answer.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): ObjectTypeClass::Save; any success is 0.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 11 (+0x2C): 0x71E330 returns 0x25.
	// gamemd 0x71E330 TerrainTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::TerrainType; }

	// Slot 12 (+0x30): 700 (0x2BC).
	// gamemd 0x71E340 TerrainTypeClass::Size() const
	int Size() const override { return 0x2BC; }

	// Slot 13 (+0x34): AbstractTypeClass's part (not ObjectTypeClass's),
	// then ArrayIndex, WaterBound, SpawnsTiberium, IsFlammable, Foundation,
	// IsAnimated, AnimationRate and AnimationProbability.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 16 (+0x40): ArrayIndex.
	// gamemd 0x71E350 TerrainTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// Slot 25 (+0x64): the INI's lookup state is reset, ObjectTypeClass's
	// keys (false when they answer false), then: a Strength of -1 becomes
	// the rules' TreeStrength; IsVeinhole (a veinhole is not IsLogic and
	// is a LegalTarget), WaterBound, SpawnsTiberium, IsFlammable from the
	// type's section; Foundation from the art INI's section named
	// ImageFile, FoundationData its entry of Foundations; a type that is
	// not Theater fetches "<ImageFile>.SHP" (MixFileClass::Retrieve) into
	// Image; RadarColor is the image's colour (frame 0) when there is an
	// image, then RadarColor= (three bytes, that by default); IsAnimated,
	// AnimationRate, AnimationProbability (a double stored as a float),
	// TemperateOccupationBits, SnowOccupationBits. True. The argument is a
	// CCINIClass in the executable (Read3Bytes).
	bool LoadFromINI(INIClass * ini) override;

	// Slot 27 (+0x6C): `source`, raised to the ground height there
	// (MapClass::GetZPos, asked again when it is above), into `dest`.
	CoordStruct * vt_entry_6C(CoordStruct * dest, CoordStruct * source) const override;

	// Slot 32 (+0x80): a new terrain object of the type at `mapCoords`
	// (TerrainClass's constructor, which places it); whether one was made
	// (only the allocation can fail). `owner` is not read.
	bool SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner) override;

	// Slot 35 (+0x8C): a new terrain object of the type, not placed (the
	// cell at 0xB0ED7C, (0, 0)); null when the allocation fails. `owner`
	// is not read.
	ObjectClass * CreateObject(HouseClass * owner) override;

	// Slot 36 (+0x90): FoundationData, or a one-entry list holding only
	// the (0x7FFF, 0x7FFF) terminator when the type has none (a static of
	// the executable at 0xB0ED78, made on the first call).
	CellStruct * GetFoundationData(bool includeBib) const override;

	// Not game functions: the fields at their offsets in the saved image
	// (see AbstractClass::Pack_Image). FoundationData is not taken back;
	// Load points it at its entry again.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// The cell lists of the 22 foundations (ReadFoundation's 0..21), ten
	// cells each, ended by (0x7FFF, 0x7FFF): 1x1, 2x1, 1x2, 2x2, 2x3, 3x2,
	// 3x3 and 4x2 are filled in; the other fourteen are all (0, 0) without
	// an end. The table at 0xB0EDC0, built by 0x71D580. A 23rd row follows
	// them: zero by default (a walk through one of the empty entries runs
	// on past the table), the end alone under FIX FoundationTableEnd.
	static CellStruct Foundations[23][10];

	// Every terrain type (YRpp ABSTRACTTYPE_ARRAY at 0xA8E318).
	static DynamicVectorClass<TerrainTypeClass *> & Array; // 0xA8E318

	int ArrayIndex = -1;                  // +0x294
	int Foundation = 0;                   // +0x298
	ColorStruct RadarColor{};             // +0x29C
	int AnimationRate = 0;                // +0x2A0
	float AnimationProbability = 0.0f;    // +0x2A4
	int TemperateOccupationBits = 0;      // +0x2A8  which sub-cell bits (1, 2, 4 -> 0x4, 0x8, 0x10) the object takes in a temperate theater
	int SnowOccupationBits = 0;           // +0x2AC  the same in snow
	bool WaterBound = false;              // +0x2B0
	bool SpawnsTiberium = false;          // +0x2B1
	bool IsFlammable = false;             // +0x2B2
	bool IsAnimated = false;              // +0x2B3
	bool IsVeinhole = false;              // +0x2B4
	CellStruct * FoundationData = nullptr; // +0x2B8  cell offsets of the footprint, ended by (0x7FFF, 0x7FFF)
};
