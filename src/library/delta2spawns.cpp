// Library Delta 2 (Phobos 0.2 to 0.2.2.2): the controllers' and carriers'
// keys of [TechnoType] (MindControlRangeLimit=,
// MultiMindControl.ReleaseVictim=, Spawner.LimitRange=,
// Spawner.ExtraLimitRange=, Promote.IncludeSpawns=) and [BuildingType]
// Powered.KillSpawns=; delta2.h.

#include "library/delta2.h"

#include "aircraft/aircraftclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "spawn/spawnmanagerclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta2 {

namespace {

struct ControlKeys
{
	double RangeLimit = -1.0;
	bool ReleaseVictim = false;
	bool LimitRange = false;
	int ExtraLimitRange = 0;
	bool PromoteSpawns = false;
	bool KillSpawns = false;
};

std::unordered_map<TechnoTypeClass const *, ControlKeys> Controls;

ControlKeys const * Keys_Of(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || Controls.empty()) {
		return nullptr;
	}
	auto const found = Controls.find(techno->GetTechnoType());
	return found != Controls.end() ? &found->second : nullptr;
}

// A spawn out of its dock: taking off, on its way, attacking, coming back
// (and the unnamed state 5).
bool Flying(SpawnControl const & node)
{
	return node.Status != SpawnControl::Idle && node.Status != SpawnControl::Reloading
		&& node.Status != SpawnControl::Dead;
}

} // namespace

void Read_Control_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"MindControlRangeLimit", "MultiMindControl.ReleaseVictim", "Spawner.LimitRange",
		"Spawner.ExtraLimitRange", "Promote.IncludeSpawns", "Powered.KillSpawns"};
	bool any = false;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	ControlKeys & keys = Controls[type];
	keys.RangeLimit = ini->ReadDouble(section, "MindControlRangeLimit", keys.RangeLimit);
	keys.ReleaseVictim = ini->ReadBool(section, "MultiMindControl.ReleaseVictim", keys.ReleaseVictim);
	keys.LimitRange = ini->ReadBool(section, "Spawner.LimitRange", keys.LimitRange);
	keys.ExtraLimitRange = ini->ReadInteger(section, "Spawner.ExtraLimitRange", keys.ExtraLimitRange);
	keys.PromoteSpawns = ini->ReadBool(section, "Promote.IncludeSpawns", keys.PromoteSpawns);
	keys.KillSpawns = ini->ReadBool(section, "Powered.KillSpawns", keys.KillSpawns);
}

bool Release_Victim(TechnoClass const * controller)
{
	ControlKeys const * const keys = Keys_Of(controller);
	return keys != nullptr && keys->ReleaseVictim;
}

void Release_First(CaptureManagerClass * manager)
{
	if (manager == nullptr || manager->InfiniteMindControl || manager->MaxControlNodes <= 1
		|| !Release_Victim(manager->Owner)) {
		return;
	}
	if (manager->ControlNodes.Count >= manager->MaxControlNodes && manager->ControlNodes.Count > 0) {
		manager->FreeUnit(manager->ControlNodes.Items[0]->Unit);
	}
}

void Update_Controls(TechnoClass * techno)
{
	ControlKeys const * const keys = Keys_Of(techno);
	if (keys == nullptr) {
		return;
	}
	// MindControlRangeLimit=: a victim farther than so many cells goes free.
	if (keys->RangeLimit > 0.0 && techno->CaptureManager != nullptr) {
		CaptureManagerClass * const manager = techno->CaptureManager;
		int const reach = static_cast<int>(keys->RangeLimit * 256.0);
		for (int index = manager->ControlNodes.Count - 1; index >= 0; --index) {
			TechnoClass * const unit = manager->ControlNodes.Items[index]->Unit;
			if (unit != nullptr && techno->DistanceFrom3D(unit) > reach) {
				manager->FreeUnit(unit);
			}
		}
	}
	SpawnManagerClass * const spawns = techno->SpawnManager;
	if (spawns == nullptr) {
		return;
	}
	// Promote.IncludeSpawns=: the spawns as veteran as their carrier.
	if (keys->PromoteSpawns) {
		for (int index = 0; index < spawns->SpawnedNodes.Count; ++index) {
			AircraftClass * const unit = spawns->SpawnedNodes.Items[index]->Unit;
			if (unit != nullptr && unit->Veterancy.Veterancy < techno->Veterancy.Veterancy) {
				unit->Veterancy.Veterancy = techno->Veterancy.Veterancy;
			}
		}
	}
	// Spawner.LimitRange=: the pursuit ends past the carrier's primary
	// weapon's range and Spawner.ExtraLimitRange= cells more (modelled:
	// cells, as the weapon's Range=).
	if (keys->LimitRange && spawns->Target != nullptr) {
		WeaponStruct const * const weapon = techno->GetWeapon(0);
		int const range = (weapon != nullptr && weapon->WeaponType != nullptr ? weapon->WeaponType->Range : 0)
			+ keys->ExtraLimitRange * 256;
		if (techno->DistanceFrom3D(spawns->Target) > range) {
			spawns->ResetTarget();
		}
	}
	// Powered.KillSpawns=: a Powered= building without power stops its
	// spawns' attack, and those in the air destroy themselves.
	if (keys->KillSpawns && techno->WhatAmI() == AbstractType::Building
		&& static_cast<BuildingClass const *>(techno)->Type->Powered && !techno->IsPowerOnline()) {
		if (spawns->Target != nullptr || spawns->NewTarget != nullptr) {
			spawns->ResetTarget();
		}
		for (int index = 0; index < spawns->SpawnedNodes.Count; ++index) {
			SpawnControl const & node = *spawns->SpawnedNodes.Items[index];
			AircraftClass * const unit = node.Unit;
			if (unit != nullptr && Flying(node) && unit->IsAlive && unit->IsInAir()) {
				int damage = unit->Health;
				unit->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, true, false, nullptr);
			}
		}
	}
}

void Reset_Controls()
{
	Controls.clear();
}

} // namespace Delta2
} // namespace Library
