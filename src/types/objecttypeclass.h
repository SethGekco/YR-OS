#pragma once

#include "abstracttype/abstracttypeclass.h"
#include "graphics/voxlib.h"
#include "runtime/structures.h"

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
