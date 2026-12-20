#include "types/objecttypeclass.h"

#include "graphics/motlib.h"
#include "graphics/shpstruct.h"
#include "library/gamma2.h"
#include "mix/mixfileclass.h"
#include "scenario/scenarioclass.h"
#include "library/beta4.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "theater/theater.h"

#include <cstdio>

#include "platform/stricmp.h"

#include <cstring>

// gamemd 0x5F6FF0 ObjectTypeClass::Array initializer (?)
// gamemd 0x5F7030 ObjectTypeClass::Array exit routine (?)
DynamicVectorClass<ObjectTypeClass *> ObjectTypeClass::Array;
// The exit routine (atexit from the initializer) is the vector's
// destructor in line behind a guard of its own: it runs only while bit 0
// of 0xAC1470 is clear and sets it, puts back the vector's vtable and
// frees the items when the vector owns them (+0x0D), clearing the pointer,
// the owner flag and the capacity.

// gamemd 0x5F9990 ObjectTypeClass::Find(char const *) (?)
ObjectTypeClass * ObjectTypeClass::Find(char const * id)
{
	for (int i = 0; i < Array.Count; ++i) { // 0xAC1428, read each time
		if (Platform_Stricmp(Array.Items[i]->ID, id) == 0) { // 0xAC141C; +0x24; 0x7C8D20
			return Array.Items[i];
		}
	}
	return nullptr;
}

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

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "mission/missioncontrolclass.h"
#include "types/technotypeclass.h"

// gamemd 0x5F75C0 ObjectTypeClass::vt_entry_78(CoordStruct *) const
CoordStruct * ObjectTypeClass::vt_entry_78(CoordStruct * result) const
{
	*result = CoordStruct{10, 10, 10};
	return result;
}

// gamemd 0x5F75E0 ObjectTypeClass::Dimension2(CoordStruct *) const
CoordStruct * ObjectTypeClass::Dimension2(CoordStruct * result) const
{
	// 0xAC1474 is a level's height in leptons, set when the scenario's
	// theater is read.
	*result = CoordStruct{0x100, 0x100, InitialValues::g_ac1474 * 2};
	return result;
}

// gamemd 0x5F7900 ObjectTypeClass::FindFactory(bool, bool, bool, HouseClass const *) const
BuildingClass * ObjectTypeClass::FindFactory(bool allowOccupied, bool requirePower, bool requireCanBuild,
	HouseClass const * house) const
{
	BuildingClass * found = nullptr;
	unsigned const owners = GetOwners();
	// The count is read once, before the loop.
	int const count = house->Buildings.Count;
	for (int i = 0; i < count; ++i) {
		BuildingClass * const building = house->Buildings.Items[i];
		if (building->InLimbo) {
			continue;
		}
		if (building->Type->Factory != WhatAmI()) {
			continue;
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 BuiltAt, Factory.ExplicitOnly (Ares 0.2).
			if (!Library::Gamma2::Built_At(this, building)) {
				continue;
			}
		}
		if (requirePower && !building->HasPower) {
			continue;
		}
		if (building->GetCurrentMission() == Mission::Selling || building->QueuedMission == Mission::Selling) {
			continue;
		}
		// CanBuild is asked for every candidate (it is the same question
		// each time); the type is passed as a TechnoTypeClass whatever it
		// is, as every caller's type is one. Only Buildable (1) passes.
		if (requireCanBuild && static_cast<int>(const_cast<HouseClass *>(house)->CanBuild(
				static_cast<TechnoTypeClass const *>(this), true, true)) <= 0) {
			continue;
		}
		if ((owners & building->Type->GetOwners()) == 0) {
			continue;
		}

		if (!allowOccupied && building->HasAnyLink() && WhatAmI() == AbstractType::AircraftType) {
			// An aircraft type and a factory with radio contacts (an
			// airfield with docked aircraft): only while a dock is free.
			if (!building->HasFreeLink()) {
				continue;
			}
		} else if (WhatAmI() == AbstractType::UnitType && static_cast<TechnoTypeClass const *>(this)->Naval) {
			if (!building->Type->Naval) {
				continue;
			}
		} else if (building->Type->Naval) {
			continue;
		}

		// The primary factory ends the search; any other candidate is
		// remembered, so the last one in the house's list wins.
		// LIBRARY Beta4 fix 49 (NPatch Extended): one still deploying only
		// when there is no other.
		bool const deploying = Library::Points && Library::Beta4::Still_Deploying(building);
		if (building->IsPrimaryFactory && !deploying) {
			return building;
		}
		if (!deploying || found == nullptr) {
			found = building;
		}
	}
	return found;
}

// gamemd 0x5004E0 ObjectTypeClass::IsBuildCat5(AbstractType, int)
int ObjectTypeClass::IsBuildCat5(AbstractType kind, int index)
{
	if (index < 0) {
		return 0;
	}
	// The lookup comes first and its answer is used only for the two
	// building kinds (both give the building type).
	TechnoTypeClass * const type = TechnoTypeClass::GetByTypeAndIndex(kind, index);
	if (kind != AbstractType::Building && kind != AbstractType::BuildingType) {
		return 0;
	}
	return static_cast<BuildingTypeClass *>(type)->BuildCat;
}

// gamemd 0x5F8080 ObjectTypeClass::ReleaseChargerVoxels() (?)
void ObjectTypeClass::ReleaseChargerVoxels()
{
	// Turret i, then barrel i, for the 18 of each; a pointer is only
	// cleared when it was set (VoxelStruct::Release clears it always, with
	// the same result).
	for (int i = 0; i < 18; ++i) {
		VoxelStruct & turret = ChargerTurrets[i];
		if (turret.VXL != nullptr) {
			delete turret.VXL;
			turret.VXL = nullptr;
		}
		if (turret.HVA != nullptr) {
			delete turret.HVA;
			turret.HVA = nullptr;
		}
		VoxelStruct & barrel = ChargerBarrels[i];
		if (barrel.VXL != nullptr) {
			delete barrel.VXL;
			barrel.VXL = nullptr;
		}
		if (barrel.HVA != nullptr) {
			delete barrel.HVA;
			barrel.HVA = nullptr;
		}
	}
}

// gamemd 0x5F9070 ObjectTypeClass::LoadTheaterImage() (?)
// Named by behavior. The fetches' flag (DL) is read from the disassembly.
void ObjectTypeClass::LoadTheaterImage()
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 AlternateTheaterArt= (Ares 0.1).
		Library::Gamma1::Theater_Art(this);
	}
	// The scenario's theater (+0x1258) is read only where a flag asks.
	if (AlternateArcticArt && ScenarioClass::Instance->Theater == 1 && !ImageAllocated) {
		if (!ArcticArtInUse) {
			// sprintf(text, "%sA", ImageFile), strncpy of 0x18 characters
			// into a 25-byte copy with the terminator set, then the 25
			// bytes back over ImageFile.
			char text[256];
			std::snprintf(text, sizeof text, "%sA", ImageFile);
			char copy[0x18 + 1];
			std::strncpy(copy, text, 0x18);
			copy[0x18] = '\0';
			std::memcpy(ImageFile, copy, sizeof copy);
			ArcticArtInUse = true;
		}
	} else {
		ArcticArtInUse = false;
	}

	// _makepath(name, null, null, ImageFile, ".SHP"): the name, a dot and
	// the extension.
	char name[260] = {};
	std::strcpy(name, ImageFile);
	std::strcat(name, ".SHP");
	if (Theater) {
		// _makepath again with the theater's extension (0x7E1BC6 + theater
		// * 0x70, no dot: _makepath supplies it). The original indexes the
		// table with whatever the scenario holds; an index outside the six
		// theaters reads foreign bytes there and keeps ".SHP" here.
		int const theater = ScenarioClass::Instance->Theater;
		if (theater >= 0 && theater < 6) {
			std::strcpy(name, ImageFile);
			std::strcat(name, ".");
			std::strcat(name, Theater::Array[theater].Extension); // 0x7E1BC6 + 0x70 * n
		}
	} else if (NewTheater && ScenarioClass::Instance->Theater != -1) {
		// ImageName_SetTheaterLetter (0x5F96B0) inlined, with the same
		// out-of-range answer.
		int const theater = ScenarioClass::Instance->Theater;
		char first = name[0];
		char second = name[1];
		if (first > '@' && first < '[') {
			first = static_cast<char>(first + ' ');
		}
		if (second > '@' && second < '[') {
			second = static_cast<char>(second + ' ');
		}
		if constexpr (Library::Points) {
			// LIBRARY Alpha4 (1.07): building images too take any first
			// letter (1.04b changed the shared copy only).
			if (Library::Alpha_Series() >= 4) {
				first = 'g';
			}
			// Gamma2 (Ares 0.2): any letter.
			first = Library::Gamma2::Theater_First_Letter(first);
		}
		if ((first == 'g' || first == 'n' || first == 'c' || first == 'y') && (second == 'a' || second == 't')) {
			if (theater >= 0 && theater < 6) {
				name[1] = Theater::Array[theater].Letter[0]; // 0x7E1BCE + 0x70 * n
			}
		}
	}

	if (ImageAllocated && Image != nullptr) {
		::operator delete(Image);
	}
	Image = nullptr;
	ImageAllocated = false;

	// WhatAmI is asked anew for every comparison (up to four times).
	if (WhatAmI() == AbstractType::OverlayType || WhatAmI() == AbstractType::AnimType) {
		Image = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, true));
		if (Image == nullptr) {
			name[1] = 'G';
			Image = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, true));
		}
	} else if (WhatAmI() != AbstractType::SmudgeType && WhatAmI() != AbstractType::TerrainType) {
		Image = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, false));
		if (Image == nullptr) {
			name[1] = 'G';
			Image = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, false));
		}
	}

	if (Image != nullptr) {
		// The larger of the two signed words, at least 8.
		int size = Image->Width > Image->Height ? Image->Width : Image->Height;
		if (size <= 8) {
			size = 8;
		}
		MaxDimension = size;
	}
}

// The destructor and, in the vtable (slot 8), its deleting variant
// (destructor, then the block when bit 0 of the argument is set).
// gamemd 0x5F7400 ObjectTypeClass::~ObjectTypeClass()
// gamemd 0x5F9AE0 ObjectTypeClass::~ObjectTypeClass() (deleting)
ObjectTypeClass::~ObjectTypeClass()
{
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	ObjectTypeClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	if (ImageAllocated && Image != nullptr) {
		::operator delete(Image);
		Image = nullptr;
		ImageAllocated = false;
	}
	ReleaseChargerVoxels();
	// IndexClass::Clear inlined for the four caches, the last first: the
	// tables go, the cached entries they point at are not freed.
	VoxelTurretBarrelCache.Clear();
	VoxelShadowCache.Clear();
	VoxelTurretWeaponCache.Clear();
	VoxelMainCache.Clear();
	// The voxel members' destructors (0x5F61A0 each), the last first; the
	// charger voxels are already gone.
	for (int i = 17; i >= 0; --i) {
		ChargerBarrels[i].Release();
	}
	for (int i = 17; i >= 0; --i) {
		ChargerTurrets[i].Release();
	}
	BarrelVoxel.Release();
	TurretVoxel.Release();
	MainVoxel.Release();
	// AbstractTypeClass::~AbstractTypeClass (0x4109C0) follows.
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for ObjectTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x5F9DE0 VectorClass<ObjectTypeClass *>::~VectorClass() (deleting)
// gamemd 0x5F9E30 DynamicVectorClass<ObjectTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<ObjectTypeClass *>::~VectorClass();
// gamemd 0x5F9B80 VectorClass<ObjectTypeClass *>::operator==(VectorClass<ObjectTypeClass *> const &) const
template bool VectorClass<ObjectTypeClass *>::operator==(VectorClass<ObjectTypeClass *> const &) const;
// gamemd 0x5F9CA0 VectorClass<ObjectTypeClass *>::FindItemIndex(ObjectTypeClass * const &) const
template int VectorClass<ObjectTypeClass *>::FindItemIndex(ObjectTypeClass * const &) const;
// gamemd 0x5F9CE0 VectorClass<ObjectTypeClass *>::GetItemIndex(ObjectTypeClass * const *) const
// gamemd 0x5F9B30 VectorClass<ObjectTypeClass *>::GetItemIndex(ObjectTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ObjectTypeClass *>::GetItemIndex(ObjectTypeClass * const *) const;
// gamemd 0x5F9B50 VectorClass<ObjectTypeClass *>::GetItem(int) const
template ObjectTypeClass * VectorClass<ObjectTypeClass *>::GetItem(int) const;
