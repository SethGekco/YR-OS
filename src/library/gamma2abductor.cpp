// Not game functions: library Gamma 2 (Ares 0.2), chrono prisons:
// [Weapon] Abductor=, Abductor.Anim=, Abductor.ChangeOwner=,
// Abductor.AbductBelowPercent=; [TechnoType] ImmuneToAbduction=
// (docs/LIBRARIES.md, "Gamma 2"; see gamma2.h).
#include "library/gamma2.h"

#include "aircraft/aircraftclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "bullet/bulletclass.h"
#include "capture/capturemanagerclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/iniclass.h"
#include "infantry/infantryclass.h"
#include "library/delta3.h"
#include "library/gamma10.h"
#include "library/gamma11.h"
#include "library/gamma12.h"
#include "library/gamma7.h"
#include "library/gamma9.h"
#include "parasite/parasiteclass.h"
#include "runtime/gamenew.h"
#include "spawn/slavemanagerclass.h"
#include "spawn/spawnmanagerclass.h"
#include "techno/technoclass.h"
#include "temporal/temporalclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>
#include <unordered_set>

namespace Library {
namespace Gamma2 {

namespace {

struct AbductorKeys
{
	bool Abductor = false;
	AnimTypeClass * Anim = nullptr;
	bool ChangeOwner = false;
	double Below = 1.0; // AbductBelowPercent=
	bool Temporal = false; // Abductor.Temporal= (Gamma 9)
	int MaxHealth = 0;     // Abductor.MaxHealth= (Gamma 11; 0 none)
};

std::unordered_map<WeaponTypeClass const *, AbductorKeys> Abductors;
std::unordered_map<TechnoTypeClass const *, bool> Immune; // ImmuneToAbduction=, when given

// The house "Special", if the game has one.
HouseClass * Special()
{
	int const index = HouseTypeClass::FindIndexOfName("Special");
	return index != -1 ? HouseClass::FindByCountryIndex(index) : nullptr;
}

// The victim's slaves and spawns are left to the house Special.
void Orphan(TechnoClass * victim)
{
	HouseClass * const special = Special();
	if (special == nullptr) {
		return;
	}
	if (SlaveManagerClass * const slaves = victim->SlaveManager) {
		for (int i = 0; i < slaves->SlaveNodes.Count; ++i) {
			SlaveControl * const node = slaves->SlaveNodes.Items[i];
			if (node != nullptr && node->Slave != nullptr && node->Slave->IsAlive) {
				node->Slave->SetOwningHouse(special, false);
			}
		}
	}
	if (SpawnManagerClass * const spawns = victim->SpawnManager) {
		for (int i = 0; i < spawns->SpawnedNodes.Count; ++i) {
			SpawnControl * const node = spawns->SpawnedNodes.Items[i];
			if (node != nullptr && node->Unit != nullptr && node->Unit->IsAlive) {
				node->Unit->SetOwningHouse(special, false);
			}
		}
	}
}

// Whether `firer` may take `target` in (Abduct's terms; the glancing test
// with a bullet only), and the taking in.
bool May_Take(TechnoClass * firer, AbstractClass * target, AbductorKeys const & keys, BulletClass const * bullet);
bool Take(TechnoClass * firer, AbstractClass * target, AbductorKeys const & keys, BulletClass const * bullet);

} // namespace

void Read_Abductor_Keys(WeaponTypeClass const * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = weapon->ID;
	if (!ini->Exists(section, "Abductor") && !ini->Exists(section, "Abductor.Anim")
		&& !ini->Exists(section, "Abductor.ChangeOwner") && !ini->Exists(section, "Abductor.AbductBelowPercent")
		&& !(Gamma9::In_Series() && ini->Exists(section, "Abductor.Temporal"))
		&& !(Gamma11::In_Series() && ini->Exists(section, "Abductor.MaxHealth"))) {
		return;
	}
	AbductorKeys & keys = Abductors[weapon];
	keys.Abductor = ini->ReadBool(section, "Abductor", keys.Abductor);
	char name[0x20];
	if (ini->ReadString(section, "Abductor.Anim", "", name, sizeof(name)) != 0) {
		int const index = AnimTypeClass::FindIndex(name);
		keys.Anim = index != -1 ? AnimTypeClass::Array.Items[index] : nullptr;
	}
	keys.ChangeOwner = ini->ReadBool(section, "Abductor.ChangeOwner", keys.ChangeOwner);
	keys.Below = ini->ReadDouble(section, "Abductor.AbductBelowPercent", keys.Below);
	if (Gamma9::In_Series()) {
		keys.Temporal = ini->ReadBool(section, "Abductor.Temporal", keys.Temporal);
	}
	if (Gamma11::In_Series()) {
		keys.MaxHealth = ini->ReadInteger(section, "Abductor.MaxHealth", keys.MaxHealth);
	}
}

void Read_Abduction_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "ImmuneToAbduction")) {
		return;
	}
	auto const found = Immune.find(type);
	Immune[type] = ini->ReadBool(type->ID, "ImmuneToAbduction", found != Immune.end() && found->second);
}

bool Abduct(BulletClass * bullet)
{
	if (!In_Series() || Abductors.empty() || bullet == nullptr || bullet->WeaponType == nullptr) {
		return false;
	}
	auto const found = Abductors.find(bullet->WeaponType);
	if (found == Abductors.end() || !found->second.Abductor) {
		return false;
	}
	AbductorKeys const & keys = found->second;
	if (keys.Temporal && Gamma9::In_Series()) {
		return false; // Gamma 9 (0.D): the temporal warhead first
	}
	return Take(bullet->Owner, bullet->Target, keys, bullet);
}

bool Temporal_Abduct(TemporalClass * temporal)
{
	if (!In_Series() || !Gamma9::In_Series() || Abductors.empty() || temporal == nullptr || temporal->Owner == nullptr
		|| temporal->Target == nullptr) {
		return false;
	}
	TechnoClass * const firer = temporal->Owner;
	WeaponStruct const * const weapon = firer->GetWeapon(firer->SelectWeapon(nullptr));
	auto const found = weapon != nullptr ? Abductors.find(weapon->WeaponType) : Abductors.end();
	if (found == Abductors.end() || !found->second.Abductor || !found->second.Temporal) {
		return false;
	}
	TechnoClass * const target = temporal->Target;
	if (!May_Take(firer, target, found->second, nullptr)) {
		return false;
	}
	temporal->JustLetGo();
	Take(firer, target, found->second, nullptr);
	firer->EnterIdleMode(false, true);
	return true;
}

namespace {

bool May_Take(TechnoClass * firer, AbstractClass * target, AbductorKeys const & keys, BulletClass const * bullet)
{
	if (firer == nullptr || !firer->IsAlive || firer->InLimbo || target == nullptr
		|| (target->AbstractFlags & static_cast<unsigned>(AbstractFlag::Foot)) == 0) {
		return false;
	}
	FootClass * const victim = static_cast<FootClass *>(target);
	TechnoTypeClass const * const victimType = victim->GetTechnoType();
	TechnoTypeClass const * const firerType = firer->GetTechnoType();
	if (victim == firer || !victim->IsAlive || victim->InLimbo || victim->Health <= 0 || victimType == nullptr
		|| firerType == nullptr) {
		return false;
	}
	if (bullet != nullptr && Gamma7::Glancing(bullet, victim)) {
		return false; // Gamma 7 (Ares 0.9): direct hits only
	}
	auto const immune = Immune.find(victimType);
	if (immune != Immune.end() && immune->second) {
		return false;
	}
	if (victim->GetHealthPercentage() > keys.Below) {
		return false;
	}
	// Gamma 11 (Ares 2.0): Abductor.MaxHealth= (hitpoints; 0 none).
	if (keys.MaxHealth > 0 && victim->Health > keys.MaxHealth) {
		return false;
	}
	// Room in the hold, as for a passenger boarding.
	int const size = static_cast<int>(victimType->Size);
	if (firerType->Passengers <= 0 || victimType->Size > firerType->SizeLimit
		|| firer->Passengers.GetTotalSize() + size > firerType->Passengers) {
		return false;
	}
	return true;
}

bool Take(TechnoClass * firer, AbstractClass * target, AbductorKeys const & keys, BulletClass const * bullet)
{
	if (!May_Take(firer, target, keys, bullet)) {
		return false;
	}
	FootClass * const victim = static_cast<FootClass *>(target);
	TechnoTypeClass const * const victimType = victim->GetTechnoType();
	HouseClass * const victimHouse = victim->Owner;
	CoordStruct where;
	victim->GetCoords(&where);
	if (keys.Anim != nullptr) {
		GameNew<AnimClass>(keys.Anim, where, 0, 1, 0x600u, 0, false);
	}
	if (victim->ParasiteEatingMe != nullptr && victim->ParasiteEatingMe->ParasiteImUsing != nullptr) {
		victim->ParasiteEatingMe->ParasiteImUsing->ExitUnit();
	}
	Orphan(victim);
	if (victim->CaptureManager != nullptr) {
		victim->CaptureManager->FreeAll();
	}
	if (victim->MindControlledBy != nullptr && victim->MindControlledBy->CaptureManager != nullptr) {
		victim->MindControlledBy->CaptureManager->FreeUnit(victim);
	}
	// As a vehicle taken in by a building (UnitClass::UpdatePosition).
	victim->SetArchiveTarget(nullptr);
	victim->SetTarget(nullptr);
	victim->SetDestination(nullptr, true);
	victim->OnBridge = false;
	victim->MissionAccumulateTime = 0;
	victim->SetGattlingValue(0);
	victim->SetCurrentWeaponStage(0);
	victim->Limbo();
	// Gamma 11 (Ares 2.0): PSIONICSIMMUNE spares it too.
	bool const immune = Gamma11::In_Series()
		? Gamma10::Immune(victim, Gamma10::PsionicsImmune, victimType->ImmuneToPsionics)
		: victimType->ImmuneToPsionics;
	if (keys.ChangeOwner && !immune && firer->Owner != nullptr && victim->Owner != firer->Owner) {
		victim->SetOwningHouse(firer->Owner, false);
	}
	firer->Passengers.AddPassenger(victim);
	victim->Transporter = firer;
	Delta3::Abducted(victim); // Delta 3: Passengers.SyncOwner= leaves it
	if (firer->WhatAmI() == AbstractType::Aircraft) {
		static_cast<AircraftClass *>(firer)->HasPassengers = true;
	}
	victim->Undiscover();
	// Gamma 12 (Ares 3.0): trigger events 72 and 71, 74 and 73.
	Gamma12::Raise_Abduction(firer, victim, victimHouse);
	return true;
}

} // namespace

void Reset_Abductors()
{
	Abductors.clear();
	Immune.clear();
}

} // namespace Gamma2
} // namespace Library
