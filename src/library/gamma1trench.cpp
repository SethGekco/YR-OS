#include "library/gamma1.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "ini/iniclass.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <string>
#include <unordered_map>
#include <unordered_set>

// Not game functions: library Gamma 1's urban combat pass-through
// ([BuildingType] UC.PassThrough=, UC.FatalRate=, UC.DamageMultiplier=,
// [Projectile] SubjectToTrenches=) and raids (Bunker.Raidable=); gamma1.h.

namespace Library {
namespace Gamma1 {

namespace {

struct PassKeys
{
	double PassThrough = 0.0;   // UC.PassThrough=
	double FatalRate = 0.0;     // UC.FatalRate=
	double Multiplier = 1.0;    // UC.DamageMultiplier=
};
std::unordered_map<std::string, PassKeys> Passes;      // building type IDs, upper case
std::unordered_set<std::string> Over_Trenches;         // projectile IDs with SubjectToTrenches=no, upper case
BulletClass const * Detonating = nullptr;              // the projectile whose damage is dealt now
std::unordered_set<std::string> Raidable;              // building type IDs with Bunker.Raidable=yes, upper case
std::unordered_map<int, HouseClass *> True_Owners;      // raided buildings by UniqueID: the owner they go back to

std::string Upper(char const * text)
{
	std::string out = text != nullptr ? text : "";
	for (char & c : out) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return out;
}

// A draw against a chance (0 to 1), in ten-thousandths.
bool Draw(double chance)
{
	if (chance <= 0.0) {
		return false;
	}
	int const share = chance >= 1.0 ? 10000 : FPU::Ftol(FPU::Chop_Multiply(chance, 10000.0));
	return ScenarioClass::Instance->Random.RandomRanged(0, 9999) < share;
}

void Remove_Occupant(BuildingClass * building, InfantryClass * occupant)
{
	int const index = building->Occupants.FindItemIndex(occupant);
	if (index == -1) {
		return;
	}
	building->Occupants.RemoveItem(index);
	if (building->FiringOccupantIndex >= building->Occupants.Count) {
		building->FiringOccupantIndex = 0;
	}
	building->UpdateThreatInCell(building->GetCell());
}

} // namespace

void Read_Pass_Through(TechnoTypeClass const * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	char const * const section = type->ID;
	PassKeys keys;
	auto const found = Passes.find(Upper(section));
	if (found != Passes.end()) {
		keys = found->second;
	}
	keys.PassThrough = ini->ReadDouble(section, "UC.PassThrough", keys.PassThrough);
	keys.FatalRate = ini->ReadDouble(section, "UC.FatalRate", keys.FatalRate);
	keys.Multiplier = ini->ReadDouble(section, "UC.DamageMultiplier", keys.Multiplier);
	if (keys.PassThrough > 0.0) {
		Passes[Upper(section)] = keys;
	} else {
		Passes.erase(Upper(section));
	}
}

void Read_Trench_Bullet(BulletTypeClass const * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr) {
		return;
	}
	char value[0x10];
	if (ini->ReadString(type->ID, "SubjectToTrenches", "", value, sizeof value) > 0) {
		if (ini->ReadBool(type->ID, "SubjectToTrenches", true)) {
			Over_Trenches.erase(Upper(type->ID));
		} else {
			Over_Trenches.insert(Upper(type->ID));
		}
	}
}

void Note_Detonating(BulletClass const * bullet)
{
	Detonating = bullet;
}

bool Pass_Through(BuildingClass * building, int const * damage, WarheadTypeClass * warhead, ObjectClass * attacker,
	bool ignoreDefenses, HouseClass * attackingHouse)
{
	if (Passes.empty() || !In_Series() || building == nullptr || damage == nullptr || warhead == nullptr
		|| ignoreDefenses || *damage <= 0 || building->Occupants.Count == 0) {
		return false;
	}
	auto const found = Passes.find(Upper(building->Type->ID));
	if (found == Passes.end()) {
		return false;
	}
	PassKeys const & keys = found->second;
	double chance = keys.PassThrough;
	// "treated as if it had UC.PassThrough=100%" for SubjectToTrenches=no.
	if (Detonating != nullptr && Detonating->Type != nullptr
		&& Over_Trenches.find(Upper(Detonating->Type->ID)) != Over_Trenches.end()) {
		chance = 1.0;
	}
	if (!Draw(chance)) {
		return false;
	}
	Randomizer & random = ScenarioClass::Instance->Random;
	InfantryClass * const occupant = building->Occupants.Items[random.RandomRanged(0, building->Occupants.Count - 1)];
	TechnoClass * const killer = attacker != nullptr
			&& (attacker->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
		? static_cast<TechnoClass *>(attacker)
		: nullptr;
	if (Draw(keys.FatalRate)) {
		// Killed outright, whatever the weapon.
		Remove_Occupant(building, occupant);
		occupant->RegisterDestruction(killer);
		occupant->UnInit();
		return true;
	}
	int hurt = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(*damage), keys.Multiplier));
	DamageState const state = occupant->ReceiveDamage(&hurt, 0, warhead, attacker, false, false, attackingHouse);
	if (state == DamageState::NowDead || !occupant->IsAlive) {
		Remove_Occupant(building, occupant);
		// Out of sight inside, it plays no death: it goes now (once).
		if (occupant->IsAlive) {
			occupant->UnInit();
		}
	}
	return true;
}

void Read_Raidable(TechnoTypeClass const * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	if (ini->ReadBool(type->ID, "Bunker.Raidable", Raidable.count(Upper(type->ID)) != 0)) {
		Raidable.insert(Upper(type->ID));
	} else {
		Raidable.erase(Upper(type->ID));
	}
}

bool Raidable_By(BuildingClass const * building, InfantryClass const * infantry)
{
	return !Raidable.empty() && In_Series() && building != nullptr && infantry != nullptr
		&& building->Owner != infantry->Owner && building->GetOccupantCount() == 0
		&& Raidable.count(Upper(building->Type->ID)) != 0;
}

void Raid(BuildingClass * building, InfantryClass * infantry)
{
	if (Raidable.empty() || !In_Series() || building == nullptr || infantry == nullptr
		|| building->Owner == infantry->Owner || building->Owner->Type->MultiplayPassive
		|| Raidable.count(Upper(building->Type->ID)) == 0) {
		return;
	}
	True_Owners.try_emplace(building->UniqueID, building->Owner);
	building->SetOwningHouse(infantry->Owner, false);
}

void Return_Raided(BuildingClass * building)
{
	if (True_Owners.empty() || building == nullptr) {
		return;
	}
	auto const found = True_Owners.find(building->UniqueID);
	if (found == True_Owners.end()) {
		return;
	}
	if (building->Owner == found->second) {
		True_Owners.erase(found);
		return;
	}
	if (building->GetOccupantCount() == 0) {
		HouseClass * const owner = found->second;
		True_Owners.erase(found);
		building->SetOwningHouse(owner, false);
	}
}

bool Raided(BuildingClass const * building)
{
	if (True_Owners.empty() || building == nullptr) {
		return false;
	}
	auto const found = True_Owners.find(building->UniqueID);
	return found != True_Owners.end() && found->second != building->Owner;
}

void Reset_Trenches()
{
	Passes.clear();
	Over_Trenches.clear();
	Detonating = nullptr;
	Raidable.clear();
	True_Owners.clear();
}

} // namespace Gamma1
} // namespace Library
