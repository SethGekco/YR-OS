#pragma once

#include "abstracttype/abstracttypeclass.h"
#include "graphics/voxlib.h"
#include "runtime/structures.h"

class HouseClass;
struct SHPStruct;

// The base of every type that can stand on the map (YRpp ObjectTypeClass.h),
// 0x294 bytes in the executable: an AbstractTypeClass (0x98) followed by the
// art and the combat flags common to buildings, technos, animations, terrain
// and overlays. Only the fields the constructor sets are declared; the four
// IndexClass voxel caches at +0x244..+0x290 and the virtual functions
// (GetOwners, GetActualCost, CreateObject, ...) are later conversions
// (MERGE: ObjectTypeClass vtable and caches). WhatAmI stays pure: the
// vtable at 0x7EF2D8 holds the pure-call stub in that slot.
class ObjectTypeClass : public AbstractTypeClass
{
public:
	// Every object type ever constructed: the
	// DynamicVectorClass<ObjectTypeClass*> at 0xAC1418.
	static DynamicVectorClass<ObjectTypeClass *> Array;

	// A type named `id` with the defaults the INI reader starts from
	// (Bombable, Selectable, LegalTarget and AllowCellContent on, the line
	// trail mid-grey, ImageFile the ID), appended to Array.
	explicit ObjectTypeClass(char const * id);

	// The loading path (see AbstractTypeClass()).
	ObjectTypeClass() = default;

	// The vtable at 0x7EF2D8 has 40 slots, 13 after AbstractTypeClass's 27;
	// the slots declared are those converted code calls, with their
	// offsets. Slot 37 (+0x94, FindFactory, 0x5F7900 in every type class)
	// is not declared: its body needs HouseClass::CanBuild (0x4F7870,
	// 2,804 bytes), and the type classes stay concrete here (the tests
	// and the INI constructors instantiate them), so a slot cannot be
	// left pure; the same holds for the GetImage overrides that load
	// files on demand (BuildingTypeClass 0x45F040, AnimTypeClass 0x428C30,
	// OverlayTypeClass 0x5FEDE0, IsometricTileTypeClass 0x544CB0), which
	// answer the base body below until they are converted.
	//
	// Slot 28 (+0x70): the houses that may own the type, one bit each.
	// 0x428E40 is vtable-only: or eax, -1 (every house). TechnoTypeClass
	// overrides it.
	virtual unsigned int GetOwners() const { return 0xFFFFFFFFu; }

	// Slot 33 (+0x84): what the type costs `house`; nothing for an
	// ObjectTypeClass. TechnoTypeClass and BuildingTypeClass override it.
	// gamemd 0x5F7610 ObjectTypeClass::GetActualCost(HouseClass *) const
	virtual int GetActualCost(HouseClass * house) const { (void)house; return 0; }

	// Slot 36 (+0x90): the footprint's cell offsets, ended by (0x7FFF,
	// 0x7FFF): one cell for an ObjectTypeClass (a static of the executable
	// at 0xAC1438, made on the first call). `includeBib` is not read.
	// BuildingTypeClass, TerrainTypeClass and (each with a static of its
	// own) AircraftTypeClass, InfantryTypeClass and OverlayTypeClass
	// override it; IsometricTileTypeClass's (0x544D30) is not converted.
	virtual CellStruct * GetFoundationData(bool includeBib) const;

	// Slot 39 (+0x9C): the shape, Image.
	// gamemd 0x41CFA0 ObjectTypeClass::GetImage() const
	virtual SHPStruct * GetImage() const { return Image; }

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
};
