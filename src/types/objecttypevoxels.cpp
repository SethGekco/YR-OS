// ObjectTypeClass: the voxel turret and barrel of a shape vehicle, and the
// VoxLib accessor TechnoTypeClass::LoadFromINI asks (wave 15b, upper
// range).

#include "types/objecttypeclass.h"

#include "runtime/fixes.h"
#include "file/ccfileclass.h"
#include "graphics/motlib.h"
#include "graphics/voxlib.h"
#include "types/technotypeclass.h"

#include <cstdio>
#include <new>

namespace {

// "%sTUR" / "%sBARL" of the image (0x832ABC, 0x832AD0) into `part`: the
// ".VXL" (0x8194AC) only when the file exists, the old body deleted
// (0x755D10, then the block) and a new one made (0x1C bytes; 0x755CD0 with
// the file and false); when it loaded, the ".HVA" (0x8194A0): the old
// motion deleted (0x5BD5A0), a new one made (0x10 bytes; 0x5BD570) and
// scaled by the body's first section (0x7564B0 +0x0C; 0x5BD730).
void LoadPart(VoxelStruct & part, char const * imageFile, char const * format)
{
	char name[0x100];
	char fileName[0x104];
	std::snprintf(name, sizeof name, format, imageFile);
	std::snprintf(fileName, sizeof fileName, "%s%s", name, ".VXL"); // _makepath 0x7C9FF0
	CCFileClass body(fileName); // 0x4739F0
	if (!body.Exists(false)) { // 0x473C50
		return;
	}
	delete part.VXL;
	part.VXL = new (std::nothrow) VoxLib(&body, false);
	// A body that failed to load stays, and the old motion with it.
	if (part.VXL == nullptr || !part.VXL->IsLoaded()) {
		return;
	}
	std::snprintf(fileName, sizeof fileName, "%s%s", name, ".HVA");
	CCFileClass motion(fileName);
	delete part.HVA;
	part.HVA = new (std::nothrow) MotLib(&motion);
	// The motion is scaled without looking at it (through null when the
	// block could not be had; see FIX VoxelMotionNoBlock in
	// LoadTurretVoxels). A motion that failed to read is scaled too (it has
	// no frames).
	if (!Fixes::Enabled || part.HVA != nullptr) { // FIX VoxelMotionNoBlock
		part.HVA->Scale(part.VXL->leaSectionTailer(0, 0)->HVAMultiplier);
	}
}

} // namespace

// gamemd 0x717AE0 VoxLib::IsLoaded() const (?)
bool VoxLib::IsLoaded() const
{
	return !Initialized; // +0x00
}

// gamemd 0x5F8CE0 ObjectTypeClass::LoadTurretVoxels() (?)
void ObjectTypeClass::LoadTurretVoxels()
{
	if (WhatAmI() != AbstractType::UnitType) { // slot 11
		return;
	}
	if (GetImage() == nullptr) { // slot 39
		return;
	}
	if (!static_cast<TechnoTypeClass *>(this)->Turret) { // +0xCA1
		return;
	}
	// FIX VoxelMotionNoBlock: the executable scales the new motion
	// unchecked (through null when operator new fails); this does not
	// scale a missing motion.
	LoadPart(TurretVoxel, ImageFile, "%sTUR"); // +0xB8; +0x1F8
	LoadPart(BarrelVoxel, ImageFile, "%sBARL"); // +0xC0
}
