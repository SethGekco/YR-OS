// Library Gamma 12 (Ares 3.0 and 3.0p1): the bug fixes (bugfixes/type1,
// type2; gamma12.h).

#include "library/gamma12.h"

#include "aircraft/aircraftclass.h"
#include "aircraft/aircrafttrackerclass.h"
#include "building/buildingclass.h"
#include "foot/footclass.h"
#include "graphics/voxlib.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/iniclass.h"
#include "library/gamma10.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "parasite/parasiteclass.h"
#include "platform/window.h"
#include "session/sessionclass.h"
#include "spawn/spawnmanagerclass.h"
#include "types/objecttypeclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace Library {
namespace Gamma12 {

namespace {

struct GapKeys
{
	int Radius = -1;      // GapRadiusInCells= as read (-1: none)
	int SuperRadius = -1; // SuperGapRadiusInCells=
};
std::unordered_map<TechnoTypeClass const *, GapKeys> Gaps;
std::unordered_set<std::string> LongIds; // the too-long IDs already shown
std::unordered_map<ObjectTypeClass const *, VoxelStruct> SpawnAlts; // a turreted NoSpawnAlt type's WO pair
std::unordered_map<TechnoClass const *, int> Warped; // a warped spawner's docked spawns when the warp began

void Untrack(DynamicVectorClass<TechnoClass *> & list, TechnoClass const * techno)
{
	for (int position = list.FindItemIndex(const_cast<TechnoClass *>(techno)); position != -1;
		 position = list.FindItemIndex(const_cast<TechnoClass *>(techno))) {
		list.RemoveItem(position);
	}
}

} // namespace

void Read_Fix_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	bool const gap = ini->Exists(section, "GapRadiusInCells");
	bool const super = ini->Exists(section, "SuperGapRadiusInCells");
	if (!gap && !super) {
		return;
	}
	GapKeys & keys = Gaps[type];
	if (gap) {
		keys.Radius = ini->ReadInteger(section, "GapRadiusInCells", 0);
	}
	if (super) {
		keys.SuperRadius = ini->ReadInteger(section, "SuperGapRadiusInCells", 0);
	}
}

int Gap_Radius(TechnoTypeClass const * type, int radius, bool super)
{
	if (!In_Series() || Gaps.empty() || type == nullptr) {
		return radius;
	}
	auto const found = Gaps.find(type);
	if (found == Gaps.end()) {
		return radius;
	}
	int const read = super ? found->second.SuperRadius : found->second.Radius;
	return read >= 0 ? read : radius;
}

bool Keeps_Burst()
{
	return In_Series();
}

bool Guard_Drops(FootClass const * foot, AbstractClass const * target)
{
	if (!In_Series() || foot == nullptr || target == nullptr || foot->CurrentMission != Mission::Guard
		|| target->WhatAmI() != AbstractType::Aircraft) {
		return false;
	}
	return static_cast<ObjectClass const *>(target)->IsInAir();
}

bool Passive_House(HouseClass const * house)
{
	return In_Series() && house != nullptr && house->Type != nullptr && house->Type->MultiplayPassive;
}

bool Ally_Kill(TechnoClass const * killer, TechnoClass const * victim)
{
	if (!In_Series() || killer == nullptr || victim == nullptr || killer->Owner == nullptr || victim->Owner == nullptr) {
		return false;
	}
	return killer->Owner == victim->Owner || killer->Owner->IsAlliedWith(victim->Owner);
}

bool Parasite_Ally_Kill(TechnoClass const * victim, TechnoClass const * destroyer)
{
	if (!In_Series() || victim == nullptr || destroyer == nullptr) {
		return false;
	}
	AbstractType const kind = destroyer->WhatAmI();
	if (kind != AbstractType::Unit && kind != AbstractType::Infantry && kind != AbstractType::Aircraft) {
		return false;
	}
	ParasiteClass const * const parasite = static_cast<FootClass const *>(destroyer)->ParasiteImUsing;
	if (parasite == nullptr || static_cast<TechnoClass const *>(parasite->Victim) != victim) {
		return false;
	}
	return Ally_Kill(destroyer, victim);
}

bool Campaign_Occupier(BuildingClass const * building, TechnoClass const * infantry)
{
	if (!In_Series() || building == nullptr || infantry == nullptr || SessionClass::Instance.GameMode != 0) {
		return false;
	}
	HouseClass const * const owner = building->Owner;
	HouseClass const * const entrant = infantry->Owner;
	return owner != nullptr && entrant != nullptr && owner != entrant && owner->IsControlledByHuman()
		&& entrant->IsControlledByHuman() && owner->IsAlliedWith(entrant);
}

void Warp_Begins(TechnoClass * target)
{
	if (!In_Series() || target == nullptr || target->SpawnManager == nullptr) {
		return;
	}
	// A second warper joining keeps the first count.
	if (target->TemporalTargetingMe != nullptr && Warped.find(target) != Warped.end()) {
		return;
	}
	Warped[target] = target->SpawnManager->CountDockedSpawns();
}

bool Frozen_Docked(TechnoClass const * spawner, bool docked)
{
	if (!In_Series() || Warped.empty() || spawner == nullptr) {
		return docked;
	}
	auto const found = Warped.find(spawner);
	if (found == Warped.end()) {
		return docked;
	}
	if (spawner->TemporalTargetingMe == nullptr) {
		Warped.erase(found);
		return docked;
	}
	return found->second != 0;
}

bool Free_Unit_Harvests(UnitClass const * unit)
{
	if (!In_Series() || unit == nullptr || unit->Type == nullptr) {
		return true;
	}
	return unit->Type->Harvester || unit->Type->Weeder;
}

void Dropped(AircraftClass * aircraft, FootClass * trooper)
{
	if (!In_Series() || aircraft == nullptr || trooper == nullptr) {
		return;
	}
	// As a ground unload leaves its passenger (UnitClass's unloading):
	// out of an open-topped transport, no transport.
	TechnoTypeClass const * const type = aircraft->GetTechnoType();
	if (type != nullptr && type->OpenTopped) {
		aircraft->ExitedOpenTopped(trooper);
	}
	trooper->Transporter = nullptr;
}

bool Wave_Walls(WarheadTypeClass const * warhead)
{
	return !In_Series() || warhead == nullptr || warhead->Wall;
}

void Long_Id(char const * id)
{
	if (!In_Series() || id == nullptr || std::strlen(id) <= 24) {
		return;
	}
	if (!LongIds.insert(id).second) {
		return;
	}
	char text[0x200];
	std::snprintf(text, sizeof text,
		"The ID \"%.300s\" is longer than 24 characters; the game keeps its first 24.\n\nThis always indicates a bug in "
		"the INI or the map.",
		id);
	Platform::Message_Box(nullptr, text, "Too long ID", 0x30); // MB_ICONWARNING
}

void Forget_Techno(TechnoClass * techno)
{
	if (!In_Series() || techno == nullptr) {
		return;
	}
	Warped.erase(techno);
	// Deliver.BaseNormal=no (gamma12superkinds.cpp).
	Forget_Delivered(techno);
	// KeepAlive= (gamma12events.cpp).
	Forget_Keeper(techno);
	// Team script 67 (gamma12actions.cpp).
	Forget_Taker(techno);
	// 3.0p1: the aircraft tracker keeps no destroyed unit.
	AircraftTrackerClass & tracker = AircraftTrackerClass::Instance;
	for (auto & row : tracker.TrackerVectors) {
		for (DynamicVectorClass<TechnoClass *> & list : row) {
			if (list.Count > 0) {
				Untrack(list, techno);
			}
		}
	}
	Untrack(tracker.CurrentVector, techno);
}

bool Load_Spawn_Alt(ObjectTypeClass const * type, char const * imageFile)
{
	if (!In_Series() || type == nullptr || imageFile == nullptr || type->WhatAmI() != AbstractType::UnitType
		|| !type->NoSpawnAlt || !static_cast<TechnoTypeClass const *>(type)->Turret) {
		return true;
	}
	char name[0x100];
	std::snprintf(name, sizeof name, "%sWO", imageFile);
	bool missing = false;
	VoxelStruct & part = SpawnAlts[type];
	if (Gamma10::Load_Voxel_Pair(part, name, missing)) {
		return true;
	}
	// A missing pair is no failure (as gamemd's own WO load).
	SpawnAlts.erase(type);
	return missing;
}

VoxelStruct const * Spawn_Alt_Voxel(TechnoTypeClass const * art, VoxelStruct const * given)
{
	if (!In_Series() || art == nullptr || !art->Turret) {
		return given;
	}
	auto const found = SpawnAlts.find(art);
	// Without a WO pair a turreted one keeps its body.
	return found != SpawnAlts.end() && found->second.VXL != nullptr ? &found->second : &art->MainVoxel;
}

void Reset_Fixes()
{
	for (auto & entry : SpawnAlts) {
		entry.second.Release();
	}
	SpawnAlts.clear();
	Warped.clear();
	Gaps.clear();
	LongIds.clear();
}

} // namespace Gamma12
} // namespace Library
