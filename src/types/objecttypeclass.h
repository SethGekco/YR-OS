#pragma once

#include "abstracttype/abstracttypeclass.h"
#include "graphics/voxlib.h"
#include "runtime/indexclass.h"
#include "runtime/structures.h"

class BuildingClass;
class HouseClass;
class ObjectClass;
struct SHPStruct;

// The base of every type that can stand on the map (YRpp ObjectTypeClass.h),
// 0x294 bytes in the executable: an AbstractTypeClass (0x98) followed by the
// art and the combat flags common to buildings, technos, animations, terrain
// and overlays. The fields the constructor sets are declared, and the four
// IndexClass voxel caches at +0x244..+0x290, which only the destructor
// touches so far; the other virtual functions (GetOwners, GetActualCost,
// CreateObject, ...) are later conversions (MERGE: ObjectTypeClass
// vtable). WhatAmI stays pure: the
// vtable at 0x7EF2D8 holds the pure-call stub in that slot.
class ObjectTypeClass : public AbstractTypeClass
{
public:
	// Every object type ever constructed: the
	// DynamicVectorClass<ObjectTypeClass*> at 0xAC1418.
	static DynamicVectorClass<ObjectTypeClass *> Array; // 0xAC1418

	// (?) The type in Array whose ID is `id` (_stricmp, so without case),
	// the first one; null when none is (0x5F9990, a __fastcall with `id`
	// in ECX; no caller reaches it). Named by behavior.
	static ObjectTypeClass * Find(char const * id);

	// A type named `id` with the defaults the INI reader starts from
	// (Bombable, Selectable, LegalTarget and AllowCellContent on, the line
	// trail mid-grey, ImageFile the ID), appended to Array.
	explicit ObjectTypeClass(char const * id);

	// The loading path (see AbstractTypeClass()).
	ObjectTypeClass() = default;

	// The type leaves Array; an image of its own (ImageAllocated) is
	// freed; every voxel body and motion block is deleted; the four voxel
	// caches drop their tables (the cached entries themselves are not
	// freed here). The vtable's slot 8 (0x5F9AE0) is the deleting variant.
	~ObjectTypeClass() override;

	// Deletes the voxels of the 18 charger turrets and barrels and clears
	// their pointers (the first step of the destructor's voxel release;
	// LoadVoxel calls it too).
	void ReleaseChargerVoxels();

	// (?) Named by behavior. Fetches the type's shape for the scenario's
	// theater and stores it in Image; MaxDimension becomes the larger of
	// the shape's width and height, at least 8, when there is a shape.
	// - AlternateArcticArt in the snow theater (1), for a type whose image
	//   is not its own, appends "A" to ImageFile once (the result cut to 24
	//   characters) and sets ArcticArtInUse; otherwise the flag is cleared
	//   (the name keeps its "A").
	// - The file is ImageFile + ".SHP"; for a Theater type ImageFile + "."
	//   + the theater's extension; for a NewTheater type the second letter
	//   of names starting g, n, c or y followed by a or t becomes the
	//   theater's letter (ImageName_SetTheaterLetter's test, inlined).
	// - An image of the type's own (ImageAllocated) is freed first; the
	//   flag is cleared either way.
	// - OverlayType and AnimType fetch a shape reference
	//   (MixFileClass::Retrieve with asShape), SmudgeType and TerrainType
	//   fetch nothing (Image stays null), every other kind fetches the
	//   file's contents. When nothing was found the second letter becomes
	//   'G' and the fetch is tried once more.
	void LoadTheaterImage();

	// The vtable at 0x7EF2D8 has 40 slots, 13 after AbstractTypeClass's 27;
	// the slots declared are those converted code calls, with their
	// offsets. The type classes stay concrete here (the tests and the INI
	// constructors instantiate them), so a slot cannot be left pure: an
	// override that is not converted answers the base body meanwhile. That
	// held for the GetImage overrides that load files on demand (all
	// converted now: AnimTypeClass 0x428C30, OverlayTypeClass 0x5FEDE0,
	// BuildingTypeClass 0x45F040, IsometricTileTypeClass 0x544CB0) and for
	// the slots 29 to 31 of BuildingTypeClass (0x45ECE0, 0x45EBD0 and
	// 0x464AF0 converted), AircraftTypeClass's (0x41CBF0) and
	// InfantryTypeClass's (0x524760), all converted now.
	//
	// Slot 27 (+0x6C), YRpp vt_entry_6C: the position an object of the
	// type takes when asked to stand at `source`, written to `dest` and
	// returned: `source` unchanged here. OverlayTypeClass's override
	// (0x5FEA30) is the same copy; the overrides of BuildingTypeClass
	// (0x464A70), UnitTypeClass (0x747EB0), InfantryTypeClass (0x5247D0)
	// and IsometricTileTypeClass (0x549B50) are not converted and answer
	// this body meanwhile. BulletTypeClass's (0x46C4F0) and
	// TerrainTypeClass's (0x71E0D0) are converted.
	// gamemd 0x41CF80 ObjectTypeClass::vt_entry_6C(CoordStruct *, CoordStruct *) const
	virtual CoordStruct * vt_entry_6C(CoordStruct * dest, CoordStruct * source) const
	{
		*dest = *source;
		return dest;
	}

	// Slot 28 (+0x70): the houses that may own the type, one bit each.
	// 0x428E40 is vtable-only: or eax, -1 (every house). TechnoTypeClass
	// overrides it.
	// gamemd 0x428E40 ObjectTypeClass::GetOwners() const
	virtual unsigned int GetOwners() const { return 0xFFFFFFFFu; }

	// Slot 29 (+0x74): how many pips an object of the type can show; none
	// for an ObjectTypeClass. TechnoTypeClass overrides it.
	// gamemd 0x5F75B0 ObjectTypeClass::GetPipMax() const
	virtual int GetPipMax() const { return 0; }

	// Slot 30 (+0x78), YRpp vt_entry_78: the type's extent in pixels for
	// redrawing: 10 each way for an ObjectTypeClass. UnitTypeClass
	// overrides it.
	virtual CoordStruct * vt_entry_78(CoordStruct * result) const;

	// Slot 31 (+0x7C): the type's extent in leptons: one cell wide and
	// long, two levels high. UnitTypeClass overrides it with the same
	// numbers from its own copy of the level height.
	virtual CoordStruct * Dimension2(CoordStruct * result) const;

	// Slot 32 (+0x80), YRpp SpawnAtMapCoords: puts a new object of the
	// type on the map at `mapCoords` for `owner` and says whether that
	// worked. The entry of ObjectTypeClass and TechnoTypeClass is the
	// shared return-zero stub 0x4C9150 (false), which is the body here.
	// AircraftTypeClass (0x41CBE0), AnimTypeClass (0x428E80) and
	// BulletTypeClass (0x46C870) answer false with bodies of their own
	// (converted), as ParticleTypeClass (0x645930),
	// ParticleSystemTypeClass (0x644940) and VoxelAnimTypeClass
	// (0x74BA10) do. OverlayTypeClass's (0x5FE530) is converted. The
	// other overrides that make an object are not converted and answer
	// this body meanwhile: BuildingTypeClass 0x45E800, UnitTypeClass
	// 0x7474B0, InfantryTypeClass 0x523B40, SmudgeTypeClass 0x6B5550,
	// IsometricTileTypeClass 0x549AA0. TerrainTypeClass's (0x71DDD0) is
	// converted (it makes nothing while TerrainClass is abstract here).
	virtual bool SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner) { (void)mapCoords; (void)owner; return false; }

	// Slot 33 (+0x84): what the type costs `house`; nothing for an
	// ObjectTypeClass. TechnoTypeClass and BuildingTypeClass override it.
	// gamemd 0x5F7610 ObjectTypeClass::GetActualCost(HouseClass *) const
	virtual int GetActualCost(HouseClass * house) const { (void)house; return 0; }

	// Slot 34 (+0x88): the frames the type takes to build; none for an
	// ObjectTypeClass. TechnoTypeClass overrides it.
	// gamemd 0x5F7620 ObjectTypeClass::GetBuildSpeed() const
	virtual int GetBuildSpeed() const { return 0; }

	// Slot 35 (+0x8C): a new object of the type, owned by `owner`. The
	// entry of ObjectTypeClass and TechnoTypeClass is the shared
	// return-zero stub 0x4C9150 (null), which is the body here. Every
	// concrete type's override allocates its object class and is not
	// converted (the object constructors are not): BuildingTypeClass
	// 0x45E880, UnitTypeClass 0x747560, InfantryTypeClass 0x523B10,
	// AircraftTypeClass 0x41CB20, AnimTypeClass 0x428E90, ParticleTypeClass
	// 0x645940, ParticleSystemTypeClass 0x644950, SmudgeTypeClass
	// 0x6B55C0, VoxelAnimTypeClass 0x74BA20, IsometricTileTypeClass
	// 0x549AE0. Until then they answer null too, so a caller must be
	// tested against a type that overrides the slot. BulletTypeClass's
	// (0x46C880) is converted: projectiles are not made through their
	// type, so it answers null for good; OverlayTypeClass's (0x5FE570) and
	// TerrainTypeClass's (0x71DE10, null while TerrainClass is abstract
	// here) are converted too.
	virtual ObjectClass * CreateObject(HouseClass * owner) { (void)owner; return nullptr; }

	// Slot 36 (+0x90): the footprint's cell offsets, ended by (0x7FFF,
	// 0x7FFF): one cell for an ObjectTypeClass (a static of the executable
	// at 0xAC1438, made on the first call). `includeBib` is not read.
	// BuildingTypeClass, TerrainTypeClass and (each with a static of its
	// own) AircraftTypeClass, InfantryTypeClass and OverlayTypeClass
	// override it; IsometricTileTypeClass's (0x544D30) is not converted.
	virtual CellStruct * GetFoundationData(bool includeBib) const;

	// Slot 37 (+0x94), the same body in every type class: the building of
	// `house` that produces this type: one of the house's buildings that is
	// placed, whose type's Factory is this type's kind, powered when
	// `requirePower`, not being sold, whose type shares an owner bit with
	// this type, and (`requireCanBuild`) only when the house may build the
	// type at all. A naval vehicle type takes naval factories only, every
	// other type only the rest; an aircraft type takes a factory that has
	// radio contacts only while it has a free one, unless `allowOccupied`.
	// The primary factory wins; otherwise the last one found.
	virtual BuildingClass * FindFactory(bool allowOccupied, bool requirePower, bool requireCanBuild,
		HouseClass const * house) const;

	// Slot 38 (+0x98): the sidebar picture; none for an ObjectTypeClass.
	// TechnoTypeClass overrides it.
	// gamemd 0x5F7630 ObjectTypeClass::GetCameo() const
	virtual SHPStruct * GetCameo() const { return nullptr; }

	// The BuildCat of building type `index` (YRpp BuildCat; the ledger's
	// name says what the one caller compares it with); 0 for a negative
	// index and for every kind that is not Building or BuildingType. The
	// type is looked up for every kind before the kind is tested.
	static int IsBuildCat5(AbstractType kind, int index);

	// Slot 39 (+0x9C): the shape, Image.
	// gamemd 0x41CFA0 ObjectTypeClass::GetImage() const
	virtual SHPStruct * GetImage() const { return Image; }

	// Wave 14b (middle range; src/types/objecttypeload.cpp): the INI reader,
	// the stream slots, the loading constructor's body and the voxel
	// loaders. These overrides answer for every object type that has no
	// converted one of its own.

	// Slot 25 (+0x64): the INI's lookup state is reset, then
	// AbstractTypeClass's keys (false without the section), then the
	// type's section: Image and AlphaImage (25 bytes each), CrushSound and
	// AmbientSound (a sound name; an empty or unknown one keeps the index),
	// Crushable, Bombable, NoSpawnAlt, AlternateArcticArt, RadarInvisible,
	// Selectable, LegalTarget, Armor (by name), Strength, Immune,
	// Insignificant, HasRadialIndicator, RadialColor ("r,g,b") and
	// IgnoresFirestorm; then the art INI (CCINIClass::INI_Art) in the
	// section named ImageFile: UseLineTrail, LineTrailColor,
	// LineTrailColorDecrement, Theater, NewTheater, Voxel. A type that is
	// not Voxel and not an AnimType loads its shape (LoadTheaterImage); an
	// AlphaImageFile fetches "<AlphaImageFile>.SHP" into AlphaImage. True.
	// The argument is a CCINIClass in the executable (RadialColor is read
	// with CCINIClass::Read3Bytes).
	bool LoadFromINI(INIClass * ini) override;

	// Slot 5 (+0x14): the four voxel caches drop their tables, every voxel
	// body and motion block is deleted, then the image is read
	// (AbstractClass::Internal_Load); on success the pointers the image
	// brought (shapes, voxels, cache tables) are cleared without being
	// freed and AlphaImage is fetched again from AlphaImageFile. 0, or the
	// failed read's answer.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass::Internal_Save; any success is 0.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 7 (+0x1C): AbstractClass's GetSizeMax; any success is 0.
	long OPENYR_SYSTEM_CALL GetSizeMax(unsigned long long * size) const override;

	// Not game functions: the type's fields at their offsets in the saved
	// image (see AbstractClass::Pack_Image). Unpack_Image takes back the
	// values; the pointers the image holds belong to the saving process
	// and Load clears them, so they are not taken back.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// The body of the loading constructor (YRpp's noinit_t, 0x5F7320), run
	// in place on a loaded type (see AbstractTypeClass::ConstructNoInit,
	// which runs first): Image and the 18 charger turret and barrel voxels
	// are cleared and the four caches emptied, all without freeing
	// anything. The main, turret and barrel voxels are left as they are.
	void ConstructNoInit();

	// The voxel art (YRpp's name): "<ImageFile>.VXL" and ".HVA" into
	// MainVoxel; for a UnitType without Turret the "%sW" pair into
	// TurretVoxel for the type APC and the "%sWO" pair for a NoSpawnAlt
	// type; for a UnitType with several turrets that is not a gattling the
	// charger turrets and barrels (LoadChargerTurret, LoadChargerBarrel);
	// otherwise "%sTUR" and "%sBARL" into TurretVoxel and BarrelVoxel. A
	// part whose body file does not exist is skipped (the main body's
	// absence fails the load). On failure the main voxel and the turret
	// voxel (the charger voxels for a charger type) are deleted; on
	// success MaxDimension becomes the largest section size, at least 8,
	// and the four caches drop their tables.
	void LoadVoxel();

	// (?) Named by behavior. For a UnitType with a shape (slot 39) and
	// Turret: "%sTUR" and "%sBARL" of ImageFile into TurretVoxel and
	// BarrelVoxel, each only when its ".VXL" file exists: the old body is
	// deleted and the new one made; when it loaded, the old motion is
	// deleted, ".HVA" made and scaled by the body's first section. A body
	// that failed stays (its old motion too).
	void LoadTurretVoxels();

	// (?) Named by behavior. Charger turret `index`: "%sTUR" (index 0) or
	// "%sTUR%d" of `imageFile`, ".VXL" and ".HVA". False when the body
	// file does not exist (nothing changes) or when either part fails to
	// load (both are deleted); true once both loaded and the motion is
	// scaled by the body's first section.
	bool LoadChargerTurret(char const * imageFile, int index);

	// (?) Named by behavior. The barrel twin of LoadChargerTurret ("%sBARL"
	// and "%sBARL%d"), with two differences kept: a missing body file is
	// true, and the old body and motion are not deleted before the new
	// ones are made.
	bool LoadChargerBarrel(char const * imageFile, int index);

	// (?) Named by behavior: every object type's four voxel caches drop
	// their tables (the cached entries are not freed); then VoxelCacheLevel
	// takes VoxelCacheBaseline. Game::DestroyVoxelCaches (0x755C50) is a
	// jump to it.
	static void DestroyVoxelCaches();

	// (?) Two ints of the executable only DestroyVoxelCaches touches: 0x887464
	// is never written (0), 0x887468 is set to it.
	static int VoxelCacheBaseline; // 0x887464
	static int VoxelCacheLevel;    // 0x887468

	ColorStruct RadialColor{};          // +0x98
	int Armor = 0;                      // +0x9C  YRpp Armor
	int Strength = 0;                   // +0xA0
	SHPStruct * Image = nullptr;        // +0xA4
	bool ImageAllocated = false;        // +0xA8
	SHPStruct * AlphaImage = nullptr;   // +0xAC
	VoxelStruct MainVoxel;              // +0xB0
	VoxelStruct TurretVoxel;            // +0xB8  also the WO voxel
	VoxelStruct BarrelVoxel;            // +0xC0
	VoxelStruct ChargerTurrets[18];     // +0xC8
	VoxelStruct ChargerBarrels[18];     // +0x158
	bool NoSpawnAlt = false;            // +0x1E8
	int MaxDimension = 0;               // +0x1EC
	int CrushSound = 0;                 // +0x1F0  sound index
	int AmbientSound = 0;               // +0x1F4  sound index
	char ImageFile[0x18 + 1] = {};      // +0x1F8
	bool AlternateArcticArt = false;    // +0x211
	bool ArcticArtInUse = false;        // +0x212  not read from the INI
	char AlphaImageFile[0x18 + 1] = {}; // +0x213
	bool Theater = false;               // +0x22C
	bool Crushable = false;             // +0x22D
	bool Bombable = false;              // +0x22E
	bool RadarInvisible = false;        // +0x22F
	bool Selectable = false;            // +0x230
	bool LegalTarget = false;           // +0x231
	bool Insignificant = false;         // +0x232
	bool Immune = false;                // +0x233
	bool IsLogic = false;               // +0x234
	bool AllowCellContent = false;      // +0x235
	bool Voxel = false;                 // +0x236
	bool NewTheater = false;            // +0x237
	bool HasRadialIndicator = false;    // +0x238
	bool IgnoresFirestorm = false;      // +0x239
	bool UseLineTrail = false;          // +0x23A
	ColorStruct LineTrailColor{};       // +0x23B
	int LineTrailColorDecrement = 0;    // +0x240
	// Rendered voxel frames by facing and frame key (YRpp's names; the
	// keys are ints in the executable).
	IndexClass<VoxelCacheStruct *> VoxelMainCache;          // +0x244
	IndexClass<VoxelCacheStruct *> VoxelTurretWeaponCache;  // +0x258
	IndexClass<VoxelCacheStruct *> VoxelShadowCache;        // +0x26C
	IndexClass<VoxelCacheStruct *> VoxelTurretBarrelCache;  // +0x280
};
