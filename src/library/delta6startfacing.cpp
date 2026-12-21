// Library Delta 6 (Phobos 0.5): the initial facing of buildings; delta6.h.
//
// [General] BuildingStartFacing= (0) and BuildingStartFacing.Random= (no),
// a BuildingType's StartFacing= and StartFacing.Random= (over them): the
// facing a newly placed building takes where gamemd places it facing north
// (a human's placement, HouseClass's PLACE; a computer's, the factory's
// BuildingClass::KickOutUnit; a vehicle deploying into one, UnitClass's
// deploy); with .Random=yes a direction drawn from the global generator.
//
// Modelled: the value is a direction 0-255 (as LandingDir= and
// CreateUnit.Facing= are in the same docs), taken modulo 256; buildings
// read from a map keep the map's facing.
//
// Before Delta 6 none of the keys is read and gamemd's rules hold.

#include "library/delta6.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "runtime/randomizer.h"
#include "techno/technoclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

struct Keys
{
	int Facing = -1; // StartFacing= (-1: [General]'s)
	int Random = -1; // StartFacing.Random= (-1: [General]'s)
};

std::unordered_map<TechnoTypeClass const *, Keys> types;
int facingGeneral = 0;      // [General] BuildingStartFacing=
bool randomGeneral = false; // [General] BuildingStartFacing.Random=
bool given = false;         // any of the keys read

} // namespace

void Read_Start_Facing_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini->Exists("General", "BuildingStartFacing") || ini->Exists("General", "BuildingStartFacing.Random")) {
		given = true;
	}
	facingGeneral = ini->ReadInteger("General", "BuildingStartFacing", facingGeneral) & 0xFF;
	randomGeneral = ini->ReadBool("General", "BuildingStartFacing.Random", randomGeneral);
}

void Read_Start_Facing_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	bool const facing = ini->Exists(section, "StartFacing");
	bool const random = ini->Exists(section, "StartFacing.Random");
	if (!facing && !random) {
		return;
	}
	given = true;
	Keys & keys = types[type];
	if (facing) {
		keys.Facing = ini->ReadInteger(section, "StartFacing", keys.Facing >= 0 ? keys.Facing : facingGeneral) & 0xFF;
	}
	if (random) {
		keys.Random = ini->ReadBool(section, "StartFacing.Random", keys.Random >= 0 ? keys.Random == 1 : randomGeneral) ? 1 : 0;
	}
}

DirType Building_Facing(TechnoClass const * techno, DirType facing)
{
	if (!given || !In_Series() || techno == nullptr || techno->WhatAmI() != AbstractType::Building) {
		return facing;
	}
	Keys const * keys = nullptr;
	if (!types.empty()) {
		auto const found = types.find(techno->GetTechnoType());
		if (found != types.end()) {
			keys = &found->second;
		}
	}
	bool const random = keys != nullptr && keys->Random >= 0 ? keys->Random == 1 : randomGeneral;
	if (random) {
		return static_cast<DirType>(Randomizer::Global.RandomRanged(0, 255));
	}
	return static_cast<DirType>(keys != nullptr && keys->Facing >= 0 ? keys->Facing : facingGeneral);
}

void Reset_Start_Facing()
{
	types.clear();
	facingGeneral = 0;
	randomGeneral = false;
	given = false;
}

} // namespace Delta6
} // namespace Library
