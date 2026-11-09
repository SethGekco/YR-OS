#include "types/objecttypeclass.h"

#include <cstring>

DynamicVectorClass<ObjectTypeClass *> ObjectTypeClass::Array;

// gamemd 0x5F7090 ObjectTypeClass::ObjectTypeClass(char const *)
ObjectTypeClass::ObjectTypeClass(char const * id)
	: AbstractTypeClass(id)
{
	RadialColor = ColorStruct{0, 0, 0};
	Armor = 0;
	Strength = 0;
	Image = nullptr;
	ImageAllocated = false;
	AlphaImage = nullptr;
	MainVoxel = VoxelStruct{};
	TurretVoxel = VoxelStruct{};
	BarrelVoxel = VoxelStruct{};
	for (VoxelStruct & turret : ChargerTurrets) {
		turret = VoxelStruct{};
	}
	for (VoxelStruct & barrel : ChargerBarrels) {
		barrel = VoxelStruct{};
	}
	NoSpawnAlt = false;
	MaxDimension = 0;
	CrushSound = -1;
	AmbientSound = -1;
	ImageFile[0] = '\0';
	AlternateArcticArt = false;
	ArcticArtInUse = false;
	AlphaImageFile[0] = '\0';
	Bombable = true;
	Selectable = true;
	LegalTarget = true;
	AllowCellContent = true;
	Theater = false;
	Crushable = false;
	RadarInvisible = false;
	Insignificant = false;
	Immune = false;
	IsLogic = false;
	Voxel = false;
	NewTheater = false;
	HasRadialIndicator = false;
	IgnoresFirestorm = false;
	UseLineTrail = false;
	LineTrailColor = ColorStruct{0x80, 0x80, 0x80};
	LineTrailColorDecrement = 0x10;
	// The four IndexClass voxel caches at +0x244..+0x290 are emptied here in
	// the original (MERGE: not declared yet). The four vtable pointers are
	// stored next.

	// ImageFile starts as the ID: the 25 bytes of ID (terminator included)
	// copied whole. AlphaImageFile starts empty, through a strncpy of the
	// empty string at 0x889F64 into a 25-byte local that is copied whole.
	std::memcpy(ImageFile, ID, sizeof(ImageFile));
	char empty[0x18 + 1];
	std::strncpy(empty, "", 0x18);
	empty[0x18] = '\0';
	std::memcpy(AlphaImageFile, empty, sizeof(AlphaImageFile));

	// DynamicVectorClass::AddItem, inlined in the original.
	Array.AddItem(this);
}

// gamemd 0x5F7640 ObjectTypeClass::GetFoundationData(bool) const
CellStruct * ObjectTypeClass::GetFoundationData(bool includeBib) const
{
	(void)includeBib;
	// A function-local static of the executable (0xAC1438), initialized on
	// the first call: the cell itself and the terminator.
	static CellStruct data[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
	return data;
}
