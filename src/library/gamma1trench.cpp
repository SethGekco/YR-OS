#include "library/gamma1.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "game/fatal.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "ini/iniclass.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "text/stricmp.h"
#include "types/technotypeclass.h"

#include <string>
#include <unordered_map>
#include <unordered_set>

// Not game functions: library Gamma 1's urban combat pass-through
// ([BuildingType] UC.PassThrough=, UC.FatalRate=, UC.DamageMultiplier=,
// [Projectile] SubjectToTrenches=), raids (Bunker.Raidable=), rubble
// (Rubble.Destroyed=, Rubble.Intact=) and trench traversal (IsTrench=);
// gamma1.h.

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

struct RubbleKeys
{
	std::string Destroyed; // Rubble.Destroyed=
	std::string Intact;    // Rubble.Intact=
	// Gamma 6 (0.8): .Remove=, .Owner= (Delivery_Owner's kinds), .Strength=
	// (Rubble_Health's key; Destroyed full, Intact -1: 1%), .Anim=.
	bool DestroyedRemove = false;
	int DestroyedOwner = 0;
	int DestroyedStrength = 0;
	std::string DestroyedAnim;
	bool IntactRemove = false;
	int IntactOwner = 0;
	int IntactStrength = -1;
	std::string IntactAnim;
};
BuildingClass * Removing = nullptr; // Rubble.Intact.Remove=: the rubble that goes once the engineer is out
std::unordered_map<std::string, RubbleKeys> Rubbles;   // building type IDs, upper case
std::unordered_map<std::string, std::string> Trenches; // building type IDs -> IsTrench= name, both upper case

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
	int const share = chance >= 1.0 ? 10000 : static_cast<int>(chance * 10000.0 + 0.5);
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

BuildingTypeClass * Building_Type(std::string const & name)
{
	if (name.empty()) {
		return nullptr;
	}
	int const index = BuildingTypeClass::FindIndex(name.c_str());
	return index != -1 ? BuildingTypeClass::Array.Items[index] : nullptr;
}

// `type` for `owner` with its top left cell at `cell`, standing at once
// (no build-up); null when it does not fit there.
BuildingClass * Put(BuildingTypeClass * type, HouseClass * owner, CellStruct const & cell)
{
	ObjectClass * const made = type->CreateObject(owner);
	if (made == nullptr) {
		return nullptr;
	}
	CoordStruct const where{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
	if (!made->Unlimbo(where, DirType::North)) {
		delete made; // never placed: still in limbo
		return nullptr;
	}
	static_cast<TechnoClass *>(made)->EnterIdleMode(false, false);
	return static_cast<BuildingClass *>(made);
}

std::string const * Trench_Of(BuildingClass const * building)
{
	auto const found = Trenches.find(Upper(building->Type->ID));
	return found != Trenches.end() ? &found->second : nullptr;
}

// Whether a foundation cell of one touches one of the other (the eight
// cells around each).
bool Adjacent(BuildingClass const * one, BuildingClass const * other)
{
	CellStruct first;
	one->GetMapCoords(&first);
	CellStruct second;
	other->GetMapCoords(&second);
	for (CellStruct const * i = one->GetFoundationData(false); i->X != 0x7FFF || i->Y != 0x7FFF; ++i) {
		for (CellStruct const * j = other->GetFoundationData(false); j->X != 0x7FFF || j->Y != 0x7FFF; ++j) {
			int const dx = first.X + i->X - (second.X + j->X);
			int const dy = first.Y + i->Y - (second.Y + j->Y);
			if (dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1) {
				return true;
			}
		}
	}
	return false;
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

BulletClass const * Detonating_Bullet()
{
	return Detonating;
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
	if (Gamma7::Glancing(Detonating, building)) {
		return false; // Gamma 7 (Ares 0.9): direct hits only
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
	int hurt = static_cast<int>(static_cast<double>(*damage) * keys.Multiplier);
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

void Read_Rubble(TechnoTypeClass const * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	char const * const section = type->ID;
	RubbleKeys keys;
	auto const found = Rubbles.find(Upper(section));
	if (found != Rubbles.end()) {
		keys = found->second;
	}
	char value[0x40];
	if (ini->ReadString(section, "Rubble.Destroyed", "", value, sizeof value) > 0) {
		keys.Destroyed = Upper(value);
	}
	if (ini->ReadString(section, "Rubble.Intact", "", value, sizeof value) > 0) {
		keys.Intact = Upper(value);
	}
	bool more = false;
	if (Gamma_Series() >= 6) {
		// Gamma 6 (0.8): Advanced Rubble's own keys.
		auto const owner = [&](char const * key, int fallback) {
			if (ini->ReadString(section, key, "", value, sizeof value) <= 0) {
				return fallback;
			}
			more = true;
			return Game_stricmp(value, "neutral") == 0 ? 1
				: Game_stricmp(value, "special") == 0 ? 2
				: Game_stricmp(value, "civilian") == 0 ? 3
				: 0;
		};
		auto const anim = [&](char const * key, std::string & name) {
			if (ini->ReadString(section, key, "", value, sizeof value) > 0) {
				name = Game_stricmp(value, "none") == 0 ? std::string() : std::string(value);
				more = true;
			}
		};
		for (char const * key : {"Rubble.Destroyed.Remove", "Rubble.Destroyed.Strength", "Rubble.Intact.Remove",
				 "Rubble.Intact.Strength"}) {
			more = more || ini->Exists(section, key);
		}
		keys.DestroyedRemove = ini->ReadBool(section, "Rubble.Destroyed.Remove", keys.DestroyedRemove);
		keys.DestroyedOwner = owner("Rubble.Destroyed.Owner", keys.DestroyedOwner);
		keys.DestroyedStrength = ini->ReadInteger(section, "Rubble.Destroyed.Strength", keys.DestroyedStrength);
		anim("Rubble.Destroyed.Anim", keys.DestroyedAnim);
		keys.IntactRemove = ini->ReadBool(section, "Rubble.Intact.Remove", keys.IntactRemove);
		keys.IntactOwner = owner("Rubble.Intact.Owner", keys.IntactOwner);
		keys.IntactStrength = ini->ReadInteger(section, "Rubble.Intact.Strength", keys.IntactStrength);
		anim("Rubble.Intact.Anim", keys.IntactAnim);
	}
	if (!keys.Destroyed.empty() || !keys.Intact.empty() || more) {
		Rubbles[Upper(section)] = keys;
	}
}

int Rubble_Health(int key, int strength)
{
	if (key > 0 && key <= strength) {
		return key;
	}
	if (key < 0 && key >= -99) {
		int const health = static_cast<int>(static_cast<long long>(strength) * -key / 100);
		return health > 0 ? health : 1;
	}
	return strength;
}

int Rubble_Owner_Kind(BuildingTypeClass const * type, bool destroyed)
{
	if (Rubbles.empty() || type == nullptr || Gamma_Series() < 6) {
		return 0;
	}
	auto const found = Rubbles.find(Upper(type->ID));
	if (found == Rubbles.end()) {
		return 0;
	}
	return destroyed ? found->second.DestroyedOwner : found->second.IntactOwner;
}

// Gamma 6 (0.8): Rubble.*.Anim= at the building's centre.
static void Rubble_Anim(std::string const & name, BuildingClass const * building)
{
	if (name.empty() || building == nullptr) {
		return;
	}
	int const index = AnimTypeClass::FindIndex(name.c_str());
	if (index < 0) {
		return;
	}
	CoordStruct where;
	building->GetCoords(&where);
	new AnimClass(AnimTypeClass::Array.Items[index], where, 0, 1, 0x600, 0, false);
}

// Gamma 2 (0.2): a replacement of another foundation ends the game.
static void Need_Same_Foundation(BuildingTypeClass const * original, BuildingTypeClass const * replacement, char const * key)
{
	if (Gamma_Series() >= 2 && !Same_Foundation(original, replacement)) {
		Fatal("%s=%s has another foundation than %s.", key, replacement->ID, original->ID);
	}
}

bool Same_Foundation(BuildingTypeClass const * one, BuildingTypeClass const * other)
{
	if (one == nullptr || other == nullptr) {
		return false;
	}
	int const width = Custom_Width(one);
	int const otherWidth = Custom_Width(other);
	if (width == 0 && otherWidth == 0) {
		return one->Shape == other->Shape;
	}
	if (width != otherWidth || Custom_Height(one) != Custom_Height(other) || one->FoundationData == nullptr
		|| other->FoundationData == nullptr) {
		return false;
	}
	CellStruct const * a = one->FoundationData;
	CellStruct const * b = other->FoundationData;
	for (;; ++a, ++b) {
		if (a->X != b->X || a->Y != b->Y) {
			return false;
		}
		if (a->X == 0x7FFF && a->Y == 0x7FFF) {
			return true;
		}
	}
}

bool Rubble_Repairable(BuildingClass const * building)
{
	if (Rubbles.empty() || Gamma_Series() < 2 || building == nullptr || building->Type == nullptr) {
		return false;
	}
	auto const found = Rubbles.find(Upper(building->Type->ID));
	// Gamma 6 (0.8): Rubble.Intact.Remove=yes too.
	return found != Rubbles.end()
		&& (!found->second.Intact.empty() || (Gamma_Series() >= 6 && found->second.IntactRemove));
}

void Leave_Rubble(BuildingClass * building)
{
	if (Rubbles.empty() || !In_Series() || building == nullptr) {
		return;
	}
	auto const found = Rubbles.find(Upper(building->Type->ID));
	if (found == Rubbles.end()) {
		return;
	}
	RubbleKeys const & keys = found->second;
	bool const series6 = Gamma_Series() >= 6;
	if (series6 && keys.DestroyedRemove) {
		// Gamma 6 (0.8): Rubble.Destroyed.Remove=yes: gone, no rubble.
		Rubble_Anim(keys.DestroyedAnim, building);
		return;
	}
	BuildingTypeClass * const type = Building_Type(keys.Destroyed);
	if (type == nullptr) {
		return;
	}
	Need_Same_Foundation(building->Type, type, "Rubble.Destroyed");
	// Forced on what rubble becomes (Gamma 2: ClickRepairable kept;
	// Gamma 12, Ares 3.0: TogglePower= and Unsellable= the type's own).
	bool const series2 = Gamma_Series() >= 2;
	type->Capturable = false;
	if (Gamma_Series() < 12) {
		type->TogglePower = false;
		type->Unsellable = true;
	}
	if (!series2) {
		type->ClickRepairable = false;
	}
	type->CanBeOccupied = false;
	CellStruct origin;
	building->GetMapCoords(&origin);
	// Gamma 6 (0.8): Rubble.Destroyed.Owner=.
	HouseClass * const owner = series6 ? Delivery_Owner(keys.DestroyedOwner, building->Owner) : building->Owner;
	BuildingClass * const rubble = Put(type, owner, origin);
	if (rubble != nullptr && !series2) {
		// 99%: an engineer gets the repair cursor over it (Gamma 2: full,
		// Rubble_Repairable gives the cursor).
		int const health = type->Strength * 99 / 100;
		rubble->Health = health > 0 ? health : 1;
	}
	if (rubble != nullptr && series6) {
		// Rubble.Destroyed.Strength= (full by default) and .Anim=.
		rubble->Health = Rubble_Health(keys.DestroyedStrength, type->Strength);
		rubble->EstimatedHealth = rubble->Health;
		Rubble_Anim(keys.DestroyedAnim, rubble);
	}
}

BuildingClass * Rebuild_Rubble(BuildingClass * building)
{
	if (Rubbles.empty() || !In_Series() || building == nullptr) {
		return nullptr;
	}
	auto const found = Rubbles.find(Upper(building->Type->ID));
	if (found == Rubbles.end()) {
		return nullptr;
	}
	RubbleKeys const & keys = found->second;
	bool const series6 = Gamma_Series() >= 6;
	if (series6 && keys.IntactRemove) {
		// Gamma 6 (0.8): Rubble.Intact.Remove=yes: the rubble goes once the
		// engineer is out (Finish_Rubble).
		Rubble_Anim(keys.IntactAnim, building);
		Removing = building;
		return building;
	}
	BuildingTypeClass * const type = Building_Type(keys.Intact);
	if (type == nullptr) {
		return nullptr;
	}
	Need_Same_Foundation(building->Type, type, "Rubble.Intact");
	CellStruct origin;
	building->GetMapCoords(&origin);
	// Gamma 6 (0.8): Rubble.Intact.Owner=.
	HouseClass * const owner = series6 ? Delivery_Owner(keys.IntactOwner, building->Owner) : building->Owner;
	building->Limbo();
	BuildingClass * const intact = Put(type, owner, origin);
	if (intact == nullptr) {
		// It does not fit: the rubble stands again.
		CoordStruct const where{origin.X * 256 + 128, origin.Y * 256 + 128, 0};
		if (building->Unlimbo(where, DirType::North)) {
			building->EnterIdleMode(false, false);
		}
		return nullptr;
	}
	if (Gamma_Series() >= 2) {
		// Gamma 2 (0.2): with 1% of its Strength (Gamma 6, 0.8:
		// Rubble.Intact.Strength=, 1% by default).
		int const health = type->Strength / 100;
		intact->Health = series6 ? Rubble_Health(keys.IntactStrength, type->Strength) : (health > 0 ? health : 1);
		intact->EstimatedHealth = intact->Health;
	}
	if (series6) {
		Rubble_Anim(keys.IntactAnim, intact);
	}
	building->UnInit();
	return intact;
}

void Finish_Rubble(BuildingClass * building)
{
	if (building == nullptr || building != Removing) {
		return;
	}
	Removing = nullptr;
	building->Limbo();
	building->UnInit();
}

void Read_Trench(TechnoTypeClass const * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	char value[0x40];
	if (ini->ReadString(type->ID, "IsTrench", "", value, sizeof value) > 0) {
		Trenches[Upper(type->ID)] = Upper(value);
	}
}

bool Trench_Neighbour(BuildingClass const * building, ObjectClass const * object)
{
	if (Trenches.empty() || !In_Series() || building == nullptr || object == nullptr || object == building
		|| object->WhatAmI() != AbstractType::Building || building->Occupants.Count == 0) {
		return false;
	}
	BuildingClass const * const other = static_cast<BuildingClass const *>(object);
	std::string const * const mine = Trench_Of(building);
	std::string const * const theirs = Trench_Of(other);
	return mine != nullptr && theirs != nullptr && *mine == *theirs && Adjacent(building, other)
		&& other->CanBeOccupiedBy(building->Occupants.Items[0]);
}

bool Traverse_Trench(TechnoClass * techno, ObjectClass * object)
{
	if (techno == nullptr || techno->WhatAmI() != AbstractType::Building) {
		return false;
	}
	BuildingClass * const building = static_cast<BuildingClass *>(techno);
	if (!Trench_Neighbour(building, object)) {
		return false;
	}
	BuildingClass * const other = static_cast<BuildingClass *>(object);
	// Front to back, as many as the other segment takes.
	while (building->Occupants.Count > 0 && other->CanBeOccupiedBy(building->Occupants.Items[0])) {
		InfantryClass * const soldier = building->Occupants.Items[0];
		building->Occupants.RemoveItem(0);
		soldier->OccupyBuilding(other);
	}
	building->FiringOccupantIndex = 0;
	building->UpdateThreatInCell(building->GetCell());
	if (building->Occupants.Count == 0) {
		building->Mark(MarkType::Change);
	}
	return true;
}

void Reset_Trenches()
{
	Removing = nullptr;
	Passes.clear();
	Over_Trenches.clear();
	Detonating = nullptr;
	Raidable.clear();
	True_Owners.clear();
	Rubbles.clear();
	Trenches.clear();
}

} // namespace Gamma1
} // namespace Library
