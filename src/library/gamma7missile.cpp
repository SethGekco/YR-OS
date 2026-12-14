// Library Gamma 7 (Ares 0.A): custom missiles' weapons; gamma7.h.
// [AircraftType] Missile.Weapon=, Missile.EliteWeapon=
// (new/custommissiles).

#include "library/gamma7.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "ini/iniclass.h"
#include "text/stricmp.h"
#include "types/weapontypeclass.h"

#include <unordered_map>

namespace Library {
namespace Gamma7 {

namespace {

struct MissileKeys
{
	WeaponTypeClass * Weapon = nullptr; // Missile.Weapon=
	WeaponTypeClass * Elite = nullptr;  // Missile.EliteWeapon=
};

std::unordered_map<TechnoTypeClass const *, MissileKeys> Missiles;

// A weapon key's weapon (none for an empty value or "none").
bool Read_Weapon(INIClass * ini, char const * section, char const * key, WeaponTypeClass *& weapon)
{
	char value[0x40];
	if (ini->ReadString(section, key, "", value, sizeof value) == 0) {
		return false;
	}
	weapon = Game_stricmp(value, "none") == 0 ? nullptr : WeaponTypeClass::FindOrAllocate(value);
	return true;
}

} // namespace

void Read_Missile_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::AircraftType) {
		return;
	}
	MissileKeys keys;
	auto const found = Missiles.find(type);
	if (found != Missiles.end()) {
		keys = found->second;
	}
	bool const weapon = Read_Weapon(ini, type->ID, "Missile.Weapon", keys.Weapon);
	bool const elite = Read_Weapon(ini, type->ID, "Missile.EliteWeapon", keys.Elite);
	if (weapon || elite) {
		Missiles[type] = keys;
	}
}

WeaponTypeClass * Missile_Weapon(TechnoTypeClass const * type, bool elite)
{
	if (!In_Series() || type == nullptr || Missiles.empty()) {
		return nullptr;
	}
	auto const found = Missiles.find(type);
	if (found == Missiles.end()) {
		return nullptr;
	}
	// No fall back to Missile.Weapon= for an elite one.
	return elite ? found->second.Elite : found->second.Weapon;
}

bool Missile_Weapon_Explode(AircraftClass * missile, CoordStruct const & where, bool elite)
{
	if (missile == nullptr) {
		return false;
	}
	WeaponTypeClass * const weapon = Missile_Weapon(missile->Type, elite);
	if (weapon == nullptr || weapon->Projectile == nullptr) {
		return false;
	}
	// The weapon's projectile, damage, warhead and Bright, detonated at
	// the nose at once (as a death weapon is).
	BulletClass * const bullet = weapon->Projectile->CreateBullet(missile, missile, weapon->Damage, weapon->Warhead, 0,
		weapon->Bright);
	if (bullet != nullptr) {
		bullet->SetWeaponType(weapon);
		bullet->Limbo();
		bullet->Detonate(where);
		bullet->Release();
	}
	return true;
}

void Reset_Missiles()
{
	Missiles.clear();
}

} // namespace Gamma7
} // namespace Library
