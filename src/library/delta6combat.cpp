// Library Delta 6 (Phobos 0.5): small combat keys; delta6.h.
//
// - [General] AircraftFiringForceScatter= (yes) and an AircraftType's
//   FiringForceScatter= (the [General] one): no, an attacking aircraft does
//   not scatter what stands in its target's cell (AircraftClass's attack
//   mission).
// - [General] BerzerkTargeting= (all; Affected House names): a berserk
//   techno fires only at technos of these houses, seen from its own house
//   (TechnoClass::GetFireError, which its own target search asks too;
//   modelled: judged from the berserk techno's owner).
// - [Weapon] Bolt.Duration= (17): an electric bolt's frames
//   (TechnoClass::CreateEBolt: gamemd's bolt is drawn while its 0x10000
//   is halved, 17 frames); 1 to 31, outside that the nearest. Bolts made
//   elsewhere (an airburst's, a prism's) keep 17.
// - [BuildingType] and [InfantryType] EngineerRepairAmount= (0): how much
//   one engineer repairs (InfantryClass's entry into a building, then
//   TechnoClass::OnFinishRepair): 0 full health, below 0 that percentage
//   of the building's Strength=, above 0 that much; with both given the
//   smaller amount. [BuildingType] BuildingRepairedSound= ([AudioVisual]'s):
//   the sound played.

#include "library/delta6.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ebolt/ebolt.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta3.h"
#include "audio/vocclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

bool aircraftScatter = true;               // [General] AircraftFiringForceScatter=
int berzerkHouses = Delta3::HousesAll;     // [General] BerzerkTargeting=
std::unordered_map<TechnoTypeClass const *, bool> scatter;  // FiringForceScatter=
std::unordered_map<WeaponTypeClass const *, int> boltFrames; // Bolt.Duration=

struct RepairKeys
{
	int Amount = 0;  // EngineerRepairAmount=
	int Sound = -2;  // BuildingRepairedSound=; -2 not given
};

std::unordered_map<TechnoTypeClass const *, RepairKeys> repairs;

// The engineer's repair being made: the building and the health it gets.
BuildingClass const * repairing = nullptr;
int repairedHealth = 0;

// An EngineerRepairAmount= as health points of a building of `strength`;
// -1 for full health.
int Points_Of(int amount, int strength)
{
	if (amount == 0) {
		return -1;
	}
	if (amount < 0) {
		return static_cast<int>(static_cast<double>(strength) * -amount / 100.0);
	}
	return amount;
}

} // namespace

void Read_Combat_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	aircraftScatter = ini->ReadBool("General", "AircraftFiringForceScatter", aircraftScatter);
	char value[0x80];
	if (ini->ReadString("General", "BerzerkTargeting", "", value, sizeof(value)) > 0) {
		int const mask = Delta3::House_Mask(value);
		if (mask >= 0) {
			berzerkHouses = mask;
		}
	}
}

void Read_Combat_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (type->WhatAmI() == AbstractType::AircraftType && ini->Exists(section, "FiringForceScatter")) {
		auto const found = scatter.find(type);
		scatter[type] = ini->ReadBool(section, "FiringForceScatter", found != scatter.end() ? found->second : aircraftScatter);
	}
	bool const amount = ini->Exists(section, "EngineerRepairAmount");
	bool const sound = type->WhatAmI() == AbstractType::BuildingType && ini->Exists(section, "BuildingRepairedSound");
	if (!amount && !sound) {
		return;
	}
	RepairKeys & keys = repairs[type];
	keys.Amount = ini->ReadInteger(section, "EngineerRepairAmount", keys.Amount);
	if (sound) {
		char value[0x80];
		if (ini->ReadString(section, "BuildingRepairedSound", "", value, sizeof(value)) > 0) {
			keys.Sound = VocClass::FindIndex(value);
		}
	}
}

void Read_Combat_Weapon(WeaponTypeClass * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr || !ini->Exists(weapon->ID, "Bolt.Duration")) {
		return;
	}
	auto const found = boltFrames.find(weapon);
	boltFrames[weapon] = ini->ReadInteger(weapon->ID, "Bolt.Duration", found != boltFrames.end() ? found->second : 17);
}

bool Firing_Scatters(TechnoClass const * aircraft)
{
	if (!In_Series() || aircraft == nullptr) {
		return true;
	}
	auto const found = scatter.find(aircraft->GetTechnoType());
	return found != scatter.end() ? found->second : aircraftScatter;
}

bool Berzerk_Refuses(TechnoClass const * techno, TechnoClass const * target)
{
	if (!In_Series() || berzerkHouses == Delta3::HousesAll || techno == nullptr || target == nullptr
		|| !techno->Berzerk) {
		return false;
	}
	return !Delta3::House_Affected(berzerkHouses, techno->Owner, target->Owner);
}

void Bolt_Duration(EBolt * bolt, WeaponTypeClass const * weapon)
{
	if (!In_Series() || bolt == nullptr || weapon == nullptr || boltFrames.empty()) {
		return;
	}
	auto const found = boltFrames.find(weapon);
	if (found == boltFrames.end()) {
		return;
	}
	int frames = found->second;
	if (frames < 1) {
		frames = 1;
	} else if (frames > 31) {
		frames = 31;
	}
	// Drawn while the lifetime is not 0, then halved: 2^(frames - 1)
	// lasts `frames` frames.
	bolt->Lifetime = static_cast<int>(1u << (frames - 1));
}

void Engineer_Repair(BuildingClass const * building, TechnoClass const * engineer)
{
	repairing = nullptr;
	if (!In_Series() || repairs.empty() || building == nullptr || engineer == nullptr) {
		return;
	}
	int const strength = building->Type->Strength;
	int points = -1;
	auto const own = repairs.find(building->Type);
	if (own != repairs.end()) {
		points = Points_Of(own->second.Amount, strength);
	}
	auto const theirs = repairs.find(engineer->GetTechnoType());
	if (theirs != repairs.end()) {
		int const other = Points_Of(theirs->second.Amount, strength);
		if (other >= 0 && (points < 0 || other < points)) {
			points = other;
		}
	}
	if (points < 0) {
		return;
	}
	int health = building->Health + points;
	if (health > strength) {
		health = strength;
	}
	repairing = building;
	repairedHealth = health;
}

int Repaired_Health(TechnoClass const * techno, int strength)
{
	if (repairing == nullptr || techno != repairing) {
		return strength;
	}
	repairing = nullptr;
	return repairedHealth;
}

int Repaired_Sound(TechnoClass const * techno, int sound)
{
	if (!In_Series() || repairs.empty() || techno == nullptr) {
		return sound;
	}
	auto const found = repairs.find(techno->GetTechnoType());
	return found != repairs.end() && found->second.Sound != -2 ? found->second.Sound : sound;
}

void Reset_Combat()
{
	aircraftScatter = true;
	berzerkHouses = Delta3::HousesAll;
	scatter.clear();
	boltFrames.clear();
	repairs.clear();
	repairing = nullptr;
	repairedHealth = 0;
}

} // namespace Delta6
} // namespace Library
