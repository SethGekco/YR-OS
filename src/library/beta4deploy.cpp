// Library Beta 4 and Beta 5: NPatch Extended's vehicle-to-vehicle deploy
// (1: TrueConversion=, UnloadingClass=, DeployFacing=) and
// AlternateOnWaterArt= (18); beta4.h.

#include "library/beta4.h"

#include "audio/vocclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/gamma11.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <unordered_map>

namespace Library {
namespace Beta4 {

namespace {

struct DeployKeys
{
	bool TrueConversion = false; // TrueConversion=: deployed, it becomes its UnloadingClass=
	int Facing = -1;             // DeployFacing= (the English text: DeployingFacing=)
	bool WaterArt = false;       // AlternateOnWaterArt=
};
std::unordered_map<TechnoTypeClass const *, DeployKeys> Deploys;

// The unit converted last and the frame (its old type's DeploySound= is
// played then; the new type's is not played that frame).
UnitClass const * Converted = nullptr;
int ConvertedFrame = -1;

DeployKeys const * Deploy_Of(UnitTypeClass const * type)
{
	if (Deploys.empty() || !In_Series() || type == nullptr) {
		return nullptr;
	}
	auto const found = Deploys.find(type);
	return found == Deploys.end() ? nullptr : &found->second;
}

} // namespace

void Read_Deploy_Techno(TechnoTypeClass const * type, INIClass * ini)
{
	if (ini == CCINIClass::INI_Rules) {
		Deploys.erase(type);
	}
	if (!In_Series() || type->WhatAmI() != AbstractType::UnitType) {
		return;
	}
	char const * const section = type->ID;
	static char const * const keys[] = {"TrueConversion", "DeployFacing", "DeployingFacing", "AlternateOnWaterArt"};
	bool any = false;
	for (char const * key : keys) {
		any = any || ini->Exists(section, key);
	}
	if (!any) {
		return;
	}
	DeployKeys & own = Deploys[type];
	own.TrueConversion = ini->ReadBool(section, "TrueConversion", own.TrueConversion);
	// Both spellings; the Chinese text's wins when both are given.
	own.Facing = ini->ReadInteger(section, "DeployingFacing", own.Facing);
	own.Facing = ini->ReadInteger(section, "DeployFacing", own.Facing);
	own.WaterArt = ini->ReadBool(section, "AlternateOnWaterArt", own.WaterArt);
}

bool Deploy_Converted(UnitClass * unit)
{
	if (unit == nullptr) {
		return false;
	}
	UnitTypeClass * const from = unit->Type;
	DeployKeys const * const keys = Deploy_Of(from);
	if (keys == nullptr || !keys->TrueConversion || !from->IsSimpleDeployer || from->UnloadingClass == nullptr) {
		return false; // NPExt: an internal error without UnloadingClass=; here it stays deployed
	}
	int const sound = from->DeploySound;
	if (!Gamma11::Change_Type(unit, from->UnloadingClass)) {
		return false;
	}
	// One way: the new type is undeployed, and deploys by its own keys.
	unit->Deployed = false;
	unit->Deploying = false;
	Converted = unit;
	ConvertedFrame = Unsorted::CurrentFrame;
	if (sound != -1) {
		CoordStruct const where = unit->Location;
		VocClass::PlayAt(sound, where, nullptr); // at the end of the change
	}
	return true;
}

bool Deploy_Sound(UnitClass const * unit)
{
	if (!In_Series() || unit == nullptr) {
		return true;
	}
	if (unit == Converted && ConvertedFrame == Unsorted::CurrentFrame) {
		return false;
	}
	DeployKeys const * const keys = Deploy_Of(unit->Type);
	return keys == nullptr || !keys->TrueConversion;
}

int Deploy_Facing(UnitClass const * unit)
{
	DeployKeys const * const keys = unit != nullptr ? Deploy_Of(unit->Type) : nullptr;
	return keys != nullptr ? keys->Facing : -1;
}

int Deploy_Turn(UnitClass * unit)
{
	int const dir = Deploy_Facing(unit);
	if (dir < 0) {
		return -1;
	}
	unsigned short const target = static_cast<unsigned short>(((dir & 7) * 32 & 0xFF) << 8);
	DirStruct const now = unit->PrimaryFacing.Current();
	if (now.Raw == target) {
		unit->Deploying = false;
		return 0;
	}
	if (!unit->PrimaryFacing.IsRotating()) {
		DirStruct facing = now;
		facing.Raw = target;
		unit->PrimaryFacing.SetDesired(facing);
	}
	// The deploy mission waits while it turns.
	unit->Deploying = true;
	return 1;
}

bool Jumpjet_Turns(UnitClass const * unit)
{
	return Deploy_Facing(unit) != -2;
}

int Jumpjet_Deploy_Dir(UnitClass const * unit, int stock)
{
	int const dir = Deploy_Facing(unit);
	return dir >= 0 ? (dir & 7) * 32 : stock;
}

UnitTypeClass * Water_Art(UnitClass const * unit)
{
	if (unit == nullptr || unit->OnBridge) {
		return nullptr;
	}
	DeployKeys const * const keys = Deploy_Of(unit->Type);
	if (keys == nullptr || !keys->WaterArt || unit->Type->UnloadingClass == nullptr) {
		return nullptr;
	}
	CellClass const * const cell = unit->GetCell();
	return cell != nullptr && cell->Land == LandType::Water ? unit->Type->UnloadingClass : nullptr;
}

void Reset_Deploy()
{
	Deploys.clear();
	Converted = nullptr;
	ConvertedFrame = -1;
}

} // namespace Beta4
} // namespace Library
