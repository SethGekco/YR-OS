// Library Delta 3 (Phobos 0.3), batch d-7b: art Image= for every
// TechnoType. gamemd reads Image= in the art INI for AnimTypes and
// BuildingTypes only; with [General] ArtImageSwap=yes (no by default) an
// InfantryType's, VehicleType's or AircraftType's art section may name the
// files its graphics load from (SHP for infantry, SHP and VXL for
// vehicles, VXL for aircraft; the turret and barrel voxels follow the
// name). Only the files: every art key is still read from the type's own
// art section, never from the one Image= names. The name is put in the
// type's ImageFile around the loads (LoadTheaterImage, LoadVoxel,
// LoadTurretVoxels, from the INI and from a saved game) and the type's own
// is put back after them. Clean room: modelled on the 0.3 documentation;
// delta3.h.

#include "library/delta3.h"

#include "abstract/abstractclass.h"
#include "ini/cciniclass.h"
#include "types/objecttypeclass.h"

#include <cstring>
#include <vector>

namespace Library {
namespace Delta3 {

namespace {

// [General] ArtImageSwap.
bool artImageSwap = false;

// A type whose ImageFile holds the art Image= name, with its own.
struct Swapped
{
	ObjectTypeClass * Type;
	char Own[sizeof(ObjectTypeClass::ImageFile)];
};
std::vector<Swapped> swapped;

bool Swaps(ObjectTypeClass const * type)
{
	if (!In_Series() || !artImageSwap || type == nullptr) {
		return false;
	}
	AbstractType const kind = type->WhatAmI();
	return kind == AbstractType::InfantryType || kind == AbstractType::UnitType || kind == AbstractType::AircraftType;
}

} // namespace

void Read_Art_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	artImageSwap = ini->ReadBool("General", "ArtImageSwap", artImageSwap);
}

void Swap_Image(ObjectTypeClass * type)
{
	if (!Swaps(type)) {
		return;
	}
	char name[sizeof(ObjectTypeClass::ImageFile)] = {};
	if (CCINIClass::INI_Art.ReadString(type->ImageFile, "Image", "", name, sizeof(name)) <= 0) {
		return;
	}
	Swapped entry{type, {}};
	std::memcpy(entry.Own, type->ImageFile, sizeof(entry.Own));
	swapped.push_back(entry);
	std::memcpy(type->ImageFile, name, sizeof(name));
	type->ImageFile[sizeof(type->ImageFile) - 1] = '\0';
}

void Restore_Image(ObjectTypeClass * type)
{
	if (swapped.empty() || swapped.back().Type != type) {
		return;
	}
	std::memcpy(type->ImageFile, swapped.back().Own, sizeof(type->ImageFile));
	swapped.pop_back();
}

void Reset_Art()
{
	artImageSwap = false;
	swapped.clear();
}

} // namespace Delta3
} // namespace Library
