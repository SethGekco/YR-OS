// Library Delta 3: Phobos 0.3's TechnoType keys, batch d-3a
// (docs/LIBRARIES.md "Delta 3"): NoSecondaryWeaponFallback=,
// ForceWeapon.Naval.Decloaked=, InitialStrength=, [Building]
// InitialStrength.Cloning= and the art's per-shot firing offsets
// (<weapon>FLH.BurstN=). A type without them, or Delta_Series() under 3,
// is gamemd's.

#include "library/delta3.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantry/infantryclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta3 {

namespace {

// A weapon's per-shot offsets, the plain and the elite (an elite one not
// given is the plain one).
struct BurstFLHs
{
	std::vector<CoordStruct> Plain;
	std::vector<CoordStruct> Elite;
};

struct Keys
{
	bool NoFallback = false;        // NoSecondaryWeaponFallback=
	int NavalDecloaked = -1;        // ForceWeapon.Naval.Decloaked=
	int InitialStrength = 0;        // InitialStrength= (0: none)
	double CloneLow = -1.0;         // InitialStrength.Cloning= (a building's;
	double CloneHigh = -1.0;        //   negative: none)
	std::vector<BurstFLHs> Bursts;  // by weapon index (the art's)
	// An infantry's when prone (0) and deployed (1), for the primary and
	// the secondary: Prone/Deployed<weapon>FireFLH= and their bursts.
	bool HasStance[2][2] = {};
	CoordStruct Stance[2][2] = {};
	std::vector<BurstFLHs> StanceBursts[2];
};

std::unordered_map<TechnoTypeClass const *, Keys> types;

Keys const * Keys_Of(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr || types.empty()) {
		return nullptr;
	}
	auto const found = types.find(type);
	return found != types.end() ? &found->second : nullptr;
}

char * Trim(char * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	char * end = text + std::strlen(text);
	while (end > text && (end[-1] == ' ' || end[-1] == '\t')) {
		*--end = '\0';
	}
	return text;
}

// "0.5" or "50%": the share.
double Share(char * text)
{
	char * const value = Trim(text);
	std::size_t const length = std::strlen(value);
	if (length > 0 && value[length - 1] == '%') {
		return Delta_Number(value, nullptr) / 100.0;
	}
	return Delta_Number(value, nullptr);
}

// The art's <name>FLH.BurstN= from N = 0 on, until neither the plain nor
// the elite key is there.
BurstFLHs Read_Bursts(INIClass & art, char const * image, char const * plain, char const * elite,
	CoordStruct const & base)
{
	BurstFLHs bursts;
	for (int shot = 0;; ++shot) {
		char plainKey[64];
		char eliteKey[64];
		std::snprintf(plainKey, sizeof plainKey, "%sFLH.Burst%d", plain, shot);
		std::snprintf(eliteKey, sizeof eliteKey, "%sFLH.Burst%d", elite, shot);
		bool const hasPlain = art.Exists(image, plainKey);
		bool const hasElite = art.Exists(image, eliteKey);
		if (!hasPlain && !hasElite) {
			break;
		}
		CoordStruct read;
		CoordStruct fallback = base;
		CoordStruct const one = art.ReadPoint3D(read, image, plainKey, fallback);
		CoordStruct fallbackElite = one;
		CoordStruct const two = art.ReadPoint3D(read, image, eliteKey, fallbackElite);
		bursts.Plain.push_back(one);
		bursts.Elite.push_back(two);
	}
	return bursts;
}

std::vector<BurstFLHs> Read_Type_Bursts(TechnoTypeClass const * type)
{
	INIClass & art = CCINIClass::INI_Art;
	char const * const image = type->ImageFile;
	std::vector<BurstFLHs> bursts;
	if (type->HasMultipleTurrets()) {
		int const count = std::min(type->WeaponCount, static_cast<int>(std::size(type->Weapon)));
		for (int i = 1; i <= count; ++i) {
			char plain[32];
			char elite[32];
			std::snprintf(plain, sizeof plain, "Weapon%d", i);
			std::snprintf(elite, sizeof elite, "EliteWeapon%d", i);
			bursts.push_back(Read_Bursts(art, image, plain, elite, type->Weapon[i - 1].FLH));
		}
	} else {
		bursts.push_back(Read_Bursts(art, image, "PrimaryFire", "ElitePrimaryFire", type->Weapon[0].FLH));
		bursts.push_back(Read_Bursts(art, image, "SecondaryFire", "EliteSecondaryFire", type->Weapon[1].FLH));
	}
	while (!bursts.empty() && bursts.back().Plain.empty()) {
		bursts.pop_back();
	}
	return bursts;
}

// An infantry's Prone/Deployed keys (into `keys`); whether any is given.
bool Read_Stances(TechnoTypeClass const * type, Keys & keys)
{
	if (type->WhatAmI() != AbstractType::InfantryType) {
		return false;
	}
	INIClass & art = CCINIClass::INI_Art;
	char const * const image = type->ImageFile;
	static char const * const stances[2] = {"Prone", "Deployed"};
	static char const * const weapons[2] = {"PrimaryFire", "SecondaryFire"};
	bool any = false;
	for (int stance = 0; stance < 2; ++stance) {
		std::vector<BurstFLHs> & bursts = keys.StanceBursts[stance];
		bursts.clear();
		for (int weapon = 0; weapon < 2; ++weapon) {
			char plain[48];
			char elite[48];
			char key[64];
			std::snprintf(plain, sizeof plain, "%s%s", stances[stance], weapons[weapon]);
			std::snprintf(elite, sizeof elite, "Elite%s%s", stances[stance], weapons[weapon]);
			std::snprintf(key, sizeof key, "%sFLH", plain);
			CoordStruct base = type->Weapon[weapon].FLH;
			keys.HasStance[stance][weapon] = art.Exists(image, key);
			if (keys.HasStance[stance][weapon]) {
				CoordStruct read;
				CoordStruct fallback = base;
				base = art.ReadPoint3D(read, image, key, fallback);
				any = true;
			}
			keys.Stance[stance][weapon] = base;
			bursts.push_back(Read_Bursts(art, image, plain, elite, base));
		}
		while (!bursts.empty() && bursts.back().Plain.empty()) {
			bursts.pop_back();
		}
		any = any || !bursts.empty();
	}
	return any;
}

// 0 prone, 1 deployed, -1 neither (or not infantry).
int Stance_Of(TechnoClass const * techno)
{
	if (techno->WhatAmI() != AbstractType::Infantry) {
		return -1;
	}
	InfantryClass const * const infantry = static_cast<InfantryClass const *>(techno);
	return infantry->Crawling ? 0 : infantry->IsDeployed() ? 1 : -1;
}

} // namespace

void Read_Techno(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		types.erase(type);
	}
	char const * const section = type->ID;
	static char const * const names[] = {"NoSecondaryWeaponFallback", "ForceWeapon.Naval.Decloaked", "InitialStrength",
		"InitialStrength.Cloning"};
	std::vector<BurstFLHs> bursts = Read_Type_Bursts(type);
	Keys stances;
	bool const stanced = Read_Stances(type, stances);
	bool const keyed = std::any_of(std::begin(names), std::end(names), [&](char const * name) { return ini->Exists(section, name); });
	if (!keyed && bursts.empty() && !stanced && types.find(type) == types.end()) {
		return;
	}
	Keys & keys = types[type];
	keys.Bursts = std::move(bursts);
	std::copy(&stances.HasStance[0][0], &stances.HasStance[0][0] + 4, &keys.HasStance[0][0]);
	std::copy(&stances.Stance[0][0], &stances.Stance[0][0] + 4, &keys.Stance[0][0]);
	keys.StanceBursts[0] = std::move(stances.StanceBursts[0]);
	keys.StanceBursts[1] = std::move(stances.StanceBursts[1]);
	keys.NoFallback = ini->ReadBool(section, "NoSecondaryWeaponFallback", keys.NoFallback);
	keys.NavalDecloaked = ini->ReadInteger(section, "ForceWeapon.Naval.Decloaked", keys.NavalDecloaked);
	keys.InitialStrength = ini->ReadInteger(section, "InitialStrength", keys.InitialStrength);
	char value[128];
	if (ini->ReadString(section, "InitialStrength.Cloning", "", value, sizeof(value)) > 0) {
		char * const comma = std::strchr(value, ',');
		if (comma != nullptr) {
			*comma = '\0';
			keys.CloneLow = Share(value);
			keys.CloneHigh = Share(comma + 1);
		} else {
			keys.CloneLow = keys.CloneHigh = Share(value);
		}
		if (keys.CloneHigh < keys.CloneLow) {
			std::swap(keys.CloneLow, keys.CloneHigh);
		}
	}
}

bool No_Secondary_Fallback(TechnoClass const * techno)
{
	if (!In_Series() || types.empty()) {
		return false;
	}
	Keys const * const keys = techno != nullptr ? Keys_Of(techno->GetTechnoType()) : nullptr;
	return keys != nullptr && keys->NoFallback;
}

int Naval_Decloaked(TechnoClass const * techno, TechnoClass const * target)
{
	// Out of the series no type is asked for (gamemd's calls only).
	if (!In_Series() || types.empty()) {
		return -1;
	}
	Keys const * const keys = techno != nullptr ? Keys_Of(techno->GetTechnoType()) : nullptr;
	if (keys == nullptr || keys->NavalDecloaked < 0 || target == nullptr) {
		return -1;
	}
	if (!target->GetTechnoType()->Underwater || target->CloakState != 0) {
		return -1;
	}
	return keys->NavalDecloaked;
}

int Initial_Strength(TechnoTypeClass const * type)
{
	Keys const * const keys = Keys_Of(type);
	if (keys == nullptr || keys->InitialStrength <= 0) {
		return type->Strength;
	}
	return std::min(keys->InitialStrength, type->Strength);
}

void Cloned_Strength(BuildingClass const * vat, ObjectClass * copy)
{
	Keys const * const keys = vat != nullptr ? Keys_Of(vat->Type) : nullptr;
	if (keys == nullptr || keys->CloneLow < 0.0 || copy == nullptr) {
		return;
	}
	int const strength = copy->GetType()->Strength;
	int const low = static_cast<int>(std::lround(strength * keys->CloneLow));
	int const high = static_cast<int>(std::lround(strength * keys->CloneHigh));
	int health = low == high ? low : ScenarioClass::Instance->Random.RandomRanged(low, high);
	health = std::max(1, std::min(health, strength));
	copy->Health = health;
	copy->EstimatedHealth = health;
}

bool Burst_FLH(TechnoClass const * techno, int weaponIndex, CoordStruct * flh)
{
	if (!In_Series() || types.empty()) {
		return false;
	}
	Keys const * const keys = techno != nullptr ? Keys_Of(techno->GetTechnoType()) : nullptr;
	if (keys == nullptr || weaponIndex < 0) {
		return false;
	}
	std::size_t const index = static_cast<std::size_t>(weaponIndex);
	// A prone or deployed infantry's own bursts first (batch d-4).
	int const stance = Stance_Of(techno);
	std::vector<BurstFLHs> const * lists = &keys->Bursts;
	if (stance >= 0 && index < keys->StanceBursts[stance].size() && !keys->StanceBursts[stance][index].Plain.empty()) {
		lists = &keys->StanceBursts[stance];
	}
	if (index >= lists->size()) {
		return false;
	}
	BurstFLHs const & bursts = (*lists)[index];
	std::vector<CoordStruct> const & list = techno->Veterancy.IsElite() ? bursts.Elite : bursts.Plain;
	int const shot = techno->CurrentBurstIndex;
	if (shot < 0 || static_cast<std::size_t>(shot) >= list.size()) {
		return false;
	}
	if (flh != nullptr) {
		*flh = list[static_cast<std::size_t>(shot)];
	}
	return true;
}

bool Stance_FLH(TechnoClass const * techno, int weaponIndex, CoordStruct * flh)
{
	if (!In_Series() || types.empty()) {
		return false;
	}
	Keys const * const keys = techno != nullptr ? Keys_Of(techno->GetTechnoType()) : nullptr;
	if (keys == nullptr || weaponIndex < 0 || weaponIndex > 1) {
		return false;
	}
	int const stance = Stance_Of(techno);
	if (stance < 0 || !keys->HasStance[stance][weaponIndex]) {
		return false;
	}
	if (flh != nullptr) {
		*flh = keys->Stance[stance][weaponIndex];
	}
	return true;
}

void Reset_Technos()
{
	types.clear();
}

} // namespace Delta3
} // namespace Library
