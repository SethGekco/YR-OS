// Library Delta 3: Phobos 0.3's TechnoType keys, batch d-3c
// (docs/LIBRARIES.md "Delta 3"): the weapons a teleporting techno fires as
// it warps out and in (WarpOutWeapon=, WarpInWeapon=,
// WarpInMinRangeWeapon=, WarpInWeapon.UseDistanceAsDamage=) and a sale's
// EVA.Sold= and SellSound=, and EnemyUIName= for every TechnoType. A
// type without them, or Delta_Series() under 3, is gamemd's.

#include "library/delta3.h"

#include "audio/vocclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/gamma7.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "techno/technoclass.h"
#include "text/stringtable.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <string>
#include <unordered_map>

namespace Library {
namespace Delta3 {

namespace {

struct Keys
{
	WeaponTypeClass * WarpOut = nullptr;        // WarpOutWeapon=
	WeaponTypeClass * WarpIn = nullptr;         // WarpInWeapon=
	WeaponTypeClass * WarpInNear = nullptr;     // WarpInMinRangeWeapon= (null: WarpInWeapon=)
	bool DistanceAsDamage = false;              // WarpInWeapon.UseDistanceAsDamage=
	std::string SoldEva;                        // EVA.Sold= (empty: gamemd's)
	bool HasSellSound = false;                  // SellSound=
	int SellSound = -1;
	std::string EnemyName;                      // EnemyUIName= (a CSF label; empty: none)
};

std::unordered_map<TechnoTypeClass const *, Keys> types;
std::unordered_map<TechnoClass const *, int> warped; // the leptons of the jump under way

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

void Read_Weapon_Key(INIClass * ini, char const * section, char const * key, WeaponTypeClass *& weapon)
{
	char value[128];
	if (ini->ReadString(section, key, "", value, sizeof(value)) > 0) {
		char const * const name = Trim(value);
		weapon = *name == '\0' || Platform_Stricmp(name, "none") == 0 ? nullptr : WeaponTypeClass::FindOrAllocate(name);
	}
}

// The weapon's warhead goes off on the techno, it the firer.
void Fire_Here(FootClass * foot, WeaponTypeClass const * weapon, int damage)
{
	if (weapon != nullptr && weapon->Warhead != nullptr) {
		Detonate_On(weapon->Warhead, damage, foot, foot);
	}
}

} // namespace

void Read_Warp(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		types.erase(type);
	}
	char const * const section = type->ID;
	static char const * const names[] = {"WarpOutWeapon", "WarpInWeapon", "WarpInMinRangeWeapon",
		"WarpInWeapon.UseDistanceAsDamage", "EVA.Sold", "SellSound", "EnemyUIName"};
	bool const keyed = std::any_of(std::begin(names), std::end(names), [&](char const * name) { return ini->Exists(section, name); });
	if (!keyed) {
		return;
	}
	Keys & keys = types[type];
	Read_Weapon_Key(ini, section, "WarpOutWeapon", keys.WarpOut);
	Read_Weapon_Key(ini, section, "WarpInWeapon", keys.WarpIn);
	Read_Weapon_Key(ini, section, "WarpInMinRangeWeapon", keys.WarpInNear);
	keys.DistanceAsDamage = ini->ReadBool(section, "WarpInWeapon.UseDistanceAsDamage", keys.DistanceAsDamage);
	char value[128];
	if (ini->ReadString(section, "EVA.Sold", "", value, sizeof(value)) > 0) {
		keys.SoldEva = Trim(value);
	}
	if (ini->ReadString(section, "SellSound", "", value, sizeof(value)) > 0) {
		char const * const name = Trim(value);
		keys.HasSellSound = true;
		keys.SellSound = Platform_Stricmp(name, "none") == 0 ? -1 : VocClass::FindIndex(name);
	}
	if (ini->Exists(section, "EnemyUIName")) {
		ini->ReadString(section, "EnemyUIName", "", value, sizeof(value));
		keys.EnemyName = Trim(value);
	}
}

void Warp_Out(FootClass * foot, CoordStruct const & to)
{
	Break_Trails(foot); // batch d-5c
	Keys const * const keys = foot != nullptr ? Keys_Of(foot->GetTechnoType()) : nullptr;
	if (keys == nullptr) {
		return;
	}
	CoordStruct const from = foot->Location;
	double const dx = from.X - to.X;
	double const dy = from.Y - to.Y;
	double const dz = from.Z - to.Z;
	warped[foot] = static_cast<int>(std::sqrt(dx * dx + dy * dy + dz * dz));
	if (keys->WarpOut != nullptr) {
		Fire_Here(foot, keys->WarpOut, keys->WarpOut->Damage);
	}
}

void Warp_In(FootClass * foot, int rangeMinimum)
{
	Break_Trails(foot); // batch d-5c
	Keys const * const keys = foot != nullptr ? Keys_Of(foot->GetTechnoType()) : nullptr;
	if (keys == nullptr) {
		return;
	}
	int distance = 0;
	auto const found = warped.find(foot);
	if (found != warped.end()) {
		distance = found->second;
		warped.erase(found);
	}
	WeaponTypeClass const * weapon = keys->WarpIn;
	if (distance < rangeMinimum && keys->WarpInNear != nullptr) {
		weapon = keys->WarpInNear;
	}
	if (weapon != nullptr) {
		Fire_Here(foot, weapon, keys->DistanceAsDamage ? distance / 256 : weapon->Damage);
	}
}

char const * Sold_Eva(TechnoTypeClass const * type, char const * stock)
{
	Keys const * const keys = Keys_Of(type);
	return keys != nullptr && !keys->SoldEva.empty() ? keys->SoldEva.c_str() : stock;
}

int Sell_Sound(TechnoTypeClass const * type, int stock)
{
	Keys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->HasSellSound ? keys->SellSound : stock;
}

bool Sell_Sound_At(FootClass const * foot)
{
	if (!In_Series() || foot == nullptr) {
		return false;
	}
	VocClass::PlayAt(Sell_Sound(foot->GetTechnoType(), RulesClass::Instance->SellSound), foot->Location, nullptr);
	return true;
}

WideChar const * Enemy_Name(TechnoClass const * techno, WideChar const * name)
{
	Keys const * const keys = techno != nullptr ? Keys_Of(techno->GetTechnoType()) : nullptr;
	if (keys == nullptr || keys->EnemyName.empty()) {
		return name;
	}
	// With Gamma 7 (Ares 0.B) on, its answer for a building (infiltration
	// included) stands.
	if (techno->WhatAmI() == AbstractType::Building && Gamma7::In_Series()) {
		return name;
	}
	HouseClass const * const viewer = HouseClass::CurrentPlayer;
	if (viewer == nullptr || viewer == HouseClass::Observer || techno->Owner == nullptr || viewer->IsAlliedWith(techno->Owner)) {
		return name;
	}
	return StringTable::LoadString(keys->EnemyName.c_str(), nullptr, "delta3warp.cpp", 0);
}

void Forget_Warp(TechnoClass const * techno)
{
	if (!warped.empty()) {
		warped.erase(techno);
	}
}

void Reset_Warp()
{
	types.clear();
	warped.clear();
}

} // namespace Delta3
} // namespace Library
