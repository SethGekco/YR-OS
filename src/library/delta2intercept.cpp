// Library Delta 2 (Phobos 0.2 to 0.2.2.2): projectile interception,
// [TechnoType] Interceptor=, Interceptor.GuardRange=,
// Interceptor.EliteGuardRange=, Interceptor.MinimumGuardRange=,
// Interceptor.EliteMinimumGuardRange= and [Projectile] Interceptable=;
// delta2.h. With Delta 3 (Phobos 0.3, by Delta_Series()): the weapon
// slot, the houses, veteran ranges, the overrides, deletion and keeping
// intact, the projectile's Strength= against its Armor=, AA=/AG= by its
// height (from Delta 5 AA= only, for one in the air), a busy interceptor holding off, and a dead firer's projectile
// judged by the firer's house.

#include "library/delta2.h"

#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/delta3.h"
#include "library/delta5.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "platform/stricmp.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <unordered_set>

namespace Library {
namespace Delta2 {

namespace {

struct Interceptor
{
	bool Enabled = false;
	double GuardRange = 0.0;
	double EliteGuardRange = 0.0;
	double MinimumGuardRange = 0.0;
	double EliteMinimumGuardRange = 0.0;
	// Phobos 0.3 (Delta_Series() 3 on).
	int Weapon = 0;                           // Interceptor.Weapon=
	int Houses = Delta3::HousesEnemies;       // Interceptor.CanTargetHouses=
	// Each rank's own (rookie, veteran, elite; [0] guard, [1] minimum),
	// when given: Interceptor.<Rank>(Minimum)GuardRange=.
	bool HasRanked[2][3] = {};
	double Ranked[2][3] = {};
	int DeleteOnIntercept = -1;               // -1: not given (the projectile's)
	WeaponTypeClass * WeaponOverride = nullptr;
	bool ReplaceProjectile = false;           // Interceptor.WeaponReplaceProjectile=
	bool CumulativeDamage = false;            // Interceptor.WeaponCumulativeDamage=
	bool KeepIntact = false;                  // Interceptor.KeepIntact=
};

// A projectile type's 0.3 keys.
struct Interceptable_Keys
{
	bool DeleteOnIntercept = false;           // Interceptable.DeleteOnIntercept=
	WeaponTypeClass * WeaponOverride = nullptr; // Interceptable.WeaponOverride=
	bool Armored = false;                     // Armor= given (the type's Armor, read by gamemd)
};

std::unordered_map<TechnoTypeClass const *, Interceptor> Interceptors;
std::unordered_set<BulletTypeClass const *> Interceptable;
std::unordered_map<BulletTypeClass const *, Interceptable_Keys> Projectiles;
std::unordered_set<BulletClass const *> Hit; // intercepted, to go off at their next update
BulletClass const * LastIntercepted = nullptr; // the one going off now
// 0.3: who intercepted each (for its overrides), what strength is left,
// the ones kept intact (not aimed at again).
std::unordered_map<BulletClass const *, TechnoTypeClass const *> By;
std::unordered_map<BulletClass const *, int> Strengths;
std::unordered_set<BulletClass const *> Spent;

bool Series3()
{
	return Delta_Series() >= 3;
}

Interceptor const * Interceptor_Of(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || Interceptors.empty()) {
		return nullptr;
	}
	auto const found = Interceptors.find(techno->GetTechnoType());
	return found != Interceptors.end() && found->second.Enabled ? &found->second : nullptr;
}

Interceptor const * Interceptor_Of(TechnoTypeClass const * type)
{
	auto const found = type != nullptr ? Interceptors.find(type) : Interceptors.end();
	return found != Interceptors.end() ? &found->second : nullptr;
}

Interceptable_Keys const * Keys_Of(BulletTypeClass const * type)
{
	auto const found = type != nullptr ? Projectiles.find(type) : Projectiles.end();
	return found != Projectiles.end() ? &found->second : nullptr;
}

bool Can_Be_Intercepted(BulletClass const * bullet)
{
	return bullet != nullptr && bullet->Type != nullptr && Interceptable.count(bullet->Type) != 0;
}

WeaponTypeClass * Weapon_Named(INIClass * ini, char const * section, char const * key, WeaponTypeClass * fallback)
{
	if (!ini->Exists(section, key)) {
		return fallback;
	}
	char name[128];
	ini->ReadString(section, key, "", name, sizeof(name));
	return name[0] == '\0' || Platform_Stricmp(name, "none") == 0 ? nullptr : WeaponTypeClass::FindOrAllocate(name);
}

// 0 rookie, 1 veteran, 2 elite.
int Rank(TechnoClass const * techno)
{
	return techno->Veterancy.IsElite() ? 2 : techno->Veterancy.IsVeteran() ? 1 : 0;
}

// 0.3's range for a rank (kind 0 guard, 1 minimum): its own key, else the
// plain one (an elite's falls back to the veteran's).
double Ranked_Range(Interceptor const & keys, int kind, int rank)
{
	double const plain = kind == 0 ? keys.GuardRange : keys.MinimumGuardRange;
	double const veteran = keys.HasRanked[kind][1] ? keys.Ranked[kind][1] : plain;
	if (keys.HasRanked[kind][rank]) {
		return keys.Ranked[kind][rank];
	}
	return rank == 2 ? veteran : plain;
}

// The strength a projectile has left (its type's Strength= until hit).
int & Strength_Of(BulletClass const * bullet)
{
	auto const found = Strengths.find(bullet);
	if (found != Strengths.end()) {
		return found->second;
	}
	return Strengths[bullet] = bullet->Type->Strength;
}

} // namespace

void Read_Interceptor_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"Interceptor", "Interceptor.GuardRange", "Interceptor.EliteGuardRange",
		"Interceptor.MinimumGuardRange", "Interceptor.EliteMinimumGuardRange"};
	static char const * const names3[] = {"Interceptor.Weapon", "Interceptor.CanTargetHouses",
		"Interceptor.RookieGuardRange", "Interceptor.VeteranGuardRange", "Interceptor.RookieMinimumGuardRange",
		"Interceptor.VeteranMinimumGuardRange", "Interceptor.DeleteOnIntercept", "Interceptor.WeaponOverride",
		"Interceptor.WeaponReplaceProjectile", "Interceptor.WeaponCumulativeDamage", "Interceptor.KeepIntact"};
	bool const series3 = Series3();
	bool any = false;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	for (char const * name : names3) {
		any = any || (series3 && ini->Exists(section, name));
	}
	if (!any) {
		return;
	}
	Interceptor & keys = Interceptors[type];
	keys.Enabled = ini->ReadBool(section, "Interceptor", keys.Enabled);
	keys.GuardRange = ini->ReadDouble(section, "Interceptor.GuardRange", keys.GuardRange);
	keys.EliteGuardRange = ini->ReadDouble(section, "Interceptor.EliteGuardRange", keys.EliteGuardRange);
	keys.MinimumGuardRange = ini->ReadDouble(section, "Interceptor.MinimumGuardRange", keys.MinimumGuardRange);
	keys.EliteMinimumGuardRange = ini->ReadDouble(section, "Interceptor.EliteMinimumGuardRange", keys.EliteMinimumGuardRange);
	if (!series3) {
		return;
	}
	keys.Weapon = ini->ReadInteger(section, "Interceptor.Weapon", keys.Weapon) == 1 ? 1 : 0;
	if (ini->Exists(section, "Interceptor.CanTargetHouses")) {
		char value[128];
		ini->ReadString(section, "Interceptor.CanTargetHouses", "", value, sizeof(value));
		int const mask = Delta3::House_Mask(value);
		if (mask >= 0) {
			keys.Houses = mask;
		}
	}
	// Each rank's own range when given (Ranked_Range resolves the rest).
	static char const * const ranks[3] = {"Rookie", "Veteran", "Elite"};
	static char const * const kinds[2] = {"", "Minimum"};
	for (int kind = 0; kind < 2; ++kind) {
		for (int rank = 0; rank < 3; ++rank) {
			char key[64];
			std::snprintf(key, sizeof key, "Interceptor.%s%sGuardRange", ranks[rank], kinds[kind]);
			if (ini->Exists(section, key)) {
				keys.HasRanked[kind][rank] = true;
				keys.Ranked[kind][rank] = ini->ReadDouble(section, key, keys.Ranked[kind][rank]);
			}
		}
	}
	if (ini->Exists(section, "Interceptor.DeleteOnIntercept")) {
		keys.DeleteOnIntercept = ini->ReadBool(section, "Interceptor.DeleteOnIntercept", false) ? 1 : 0;
	}
	keys.WeaponOverride = Weapon_Named(ini, section, "Interceptor.WeaponOverride", keys.WeaponOverride);
	keys.ReplaceProjectile = ini->ReadBool(section, "Interceptor.WeaponReplaceProjectile", keys.ReplaceProjectile);
	keys.CumulativeDamage = ini->ReadBool(section, "Interceptor.WeaponCumulativeDamage", keys.CumulativeDamage);
	keys.KeepIntact = ini->ReadBool(section, "Interceptor.KeepIntact", keys.KeepIntact);
}

void Read_Interceptable(BulletTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini->Exists(type->ID, "Interceptable")) {
		if (ini->ReadBool(type->ID, "Interceptable", Interceptable.count(type) != 0)) {
			Interceptable.insert(type);
		} else {
			Interceptable.erase(type);
		}
	}
	if (!Series3()) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"Interceptable.DeleteOnIntercept", "Interceptable.WeaponOverride", "Armor"};
	bool any = false;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	Interceptable_Keys & keys = Projectiles[type];
	keys.DeleteOnIntercept = ini->ReadBool(section, "Interceptable.DeleteOnIntercept", keys.DeleteOnIntercept);
	keys.WeaponOverride = Weapon_Named(ini, section, "Interceptable.WeaponOverride", keys.WeaponOverride);
	keys.Armored = keys.Armored || ini->Exists(section, "Armor");
}

BulletClass * Intercept_Target(TechnoClass * techno)
{
	Interceptor const * const keys = Interceptor_Of(techno);
	if (keys == nullptr || Interceptable.empty() || !techno->IsAlive || techno->InLimbo || !techno->IsOnMap
		|| techno->IsUnderEMP() || techno->Deactivated || techno->Owner == nullptr) {
		return nullptr;
	}
	bool const series3 = Series3();
	// 0.3: only one with no other target scans.
	if (series3 && techno->Target != nullptr) {
		return nullptr;
	}
	WeaponStruct const * const weapon = techno->GetWeapon(series3 ? keys->Weapon : 0);
	if (weapon == nullptr || weapon->WeaponType == nullptr) {
		return nullptr;
	}
	double guard;
	double minimum;
	if (series3) {
		int const rank = Rank(techno);
		guard = Ranked_Range(*keys, 0, rank);
		minimum = Ranked_Range(*keys, 1, rank);
	} else {
		// Modelled: an elite range of 0 or less is the normal one.
		bool const elite = techno->Veterancy.IsElite();
		guard = elite && keys->EliteGuardRange > 0.0 ? keys->EliteGuardRange : keys->GuardRange;
		minimum = elite && keys->EliteMinimumGuardRange > 0.0 ? keys->EliteMinimumGuardRange : keys->MinimumGuardRange;
	}
	int reach = static_cast<int>(guard * 256.0);
	if (weapon->WeaponType->Range < reach) {
		reach = weapon->WeaponType->Range;
	}
	int const least = static_cast<int>(minimum * 256.0);
	WarheadTypeClass const * const warhead = weapon->WeaponType->Warhead;
	BulletTypeClass const * const shot = weapon->WeaponType->Projectile;
	BulletClass * best = nullptr;
	int bestDistance = 0;
	for (int index = 0; index < BulletClass::Array.Count; ++index) {
		BulletClass * const bullet = BulletClass::Array.Items[index];
		if (!Can_Be_Intercepted(bullet) || !bullet->IsAlive || bullet->InLimbo || Hit.count(bullet) != 0) {
			continue;
		}
		if (series3) {
			if (Spent.count(bullet) != 0) {
				continue;
			}
			// The firer's house, a dead firer's too (0.3's fix); then the
			// houses the interceptor may aim at.
			HouseClass const * const house = Delta3::Bullet_House(bullet);
			if (!Delta3::House_Affected(keys->Houses, techno->Owner, house)) {
				continue;
			}
			// A warhead that does nothing to the projectile's armor, or a
			// shot that may not go at its height, is not tried.
			Interceptable_Keys const * const projectile = Keys_Of(bullet->Type);
			if (projectile != nullptr && projectile->Armored && warhead != nullptr
				&& MapClass::GetTotalDamage(100, warhead, bullet->Type->Armor, 0) <= 0) {
				continue;
			}
			// LIBRARY Delta5 (Phobos 0.4.0.2): AG= no longer asked; an AG=no
			// shot takes a projectile on or near the ground too (0.4.0.1's
			// docs asked AG= for low ones, 0.4.0.2's only AA= for high ones).
			bool const allowed = bullet->IsInAir() ? shot != nullptr && shot->AA
				: shot != nullptr && (shot->AG || Delta5::In_Series());
			if (shot != nullptr && !allowed) {
				continue;
			}
		} else {
			// Modelled: an enemy's projectile (its firer's house), not one
			// whose firer is gone.
			HouseClass const * const house = bullet->Owner != nullptr ? bullet->Owner->Owner : nullptr;
			if (house == nullptr || house == techno->Owner || techno->Owner->IsAlliedWith(house)) {
				continue;
			}
		}
		int const distance = techno->DistanceFrom3D(bullet);
		if (distance > reach || distance < least) {
			continue;
		}
		if (best == nullptr || distance < bestDistance) {
			best = bullet;
			bestDistance = distance;
		}
	}
	return best;
}

bool Update_Interceptor(TechnoClass * techno)
{
	if (Interceptors.empty() || techno == nullptr || techno->RearmTimer.GetTimeLeft() != 0) {
		return false;
	}
	BulletClass * const target = Intercept_Target(techno);
	if (target == nullptr) {
		return false;
	}
	Interceptor const * const keys = Interceptor_Of(techno);
	techno->Fire(target, Series3() ? keys->Weapon : 0);
	return true;
}

void Interceptor_Hit(TechnoClass const * firer, AbstractClass const * target, BulletClass const * shot)
{
	if (target == nullptr || Interceptable.empty() || Interceptor_Of(firer) == nullptr
		|| target->WhatAmI() != AbstractType::Bullet) {
		return;
	}
	BulletClass const * const bullet = static_cast<BulletClass const *>(target);
	if (!Can_Be_Intercepted(bullet) || !bullet->IsAlive) {
		return;
	}
	if (Series3()) {
		if (Spent.count(bullet) != 0) {
			return;
		}
		// An armored projectile loses the shot's damage against its armor;
		// it is intercepted once its strength is 0 or less (at once with
		// none).
		Interceptable_Keys const * const projectile = Keys_Of(bullet->Type);
		int & strength = Strength_Of(bullet);
		if (projectile != nullptr && projectile->Armored && shot != nullptr && shot->WH != nullptr) {
			strength -= MapClass::GetTotalDamage(shot->Health, shot->WH, bullet->Type->Armor, 0);
		}
		if (strength > 0) {
			return;
		}
		By[bullet] = firer->GetTechnoType();
	}
	Hit.insert(bullet);
}

bool Intercepted(BulletClass const * bullet)
{
	if (Hit.empty() || Hit.erase(bullet) == 0) {
		return false;
	}
	LastIntercepted = bullet;
	return true;
}

int Intercept_Fate(BulletClass * bullet)
{
	if (!Series3() || bullet == nullptr) {
		return Fate_Detonates;
	}
	TechnoTypeClass const * type = nullptr;
	auto const found = By.find(bullet);
	if (found != By.end()) {
		type = found->second;
		By.erase(found);
	}
	Interceptor const * const keys = Interceptor_Of(type);
	Interceptable_Keys const * const projectile = Keys_Of(bullet->Type);
	// The override weapon: the interceptor's, else the projectile's.
	WeaponTypeClass * const weapon = keys != nullptr && keys->WeaponOverride != nullptr ? keys->WeaponOverride
		: projectile != nullptr ? projectile->WeaponOverride : nullptr;
	if (weapon != nullptr) {
		bool const cumulative = keys != nullptr && keys->WeaponOverride != nullptr && keys->CumulativeDamage;
		bullet->Health = cumulative ? bullet->Health + weapon->Damage : weapon->Damage;
		bullet->WH = weapon->Warhead;
		if (keys != nullptr && keys->WeaponOverride != nullptr && keys->ReplaceProjectile && weapon->Projectile != nullptr) {
			bullet->Type = weapon->Projectile;
			bullet->Speed = weapon->Speed;
		}
	}
	if (keys != nullptr && keys->KeepIntact) {
		Spent.insert(bullet);
		if (LastIntercepted == bullet) {
			LastIntercepted = nullptr;
		}
		return Fate_Flies;
	}
	bool const deleted = keys != nullptr && keys->DeleteOnIntercept >= 0 ? keys->DeleteOnIntercept == 1
		: projectile != nullptr && projectile->DeleteOnIntercept;
	return deleted ? Fate_Deleted : Fate_Detonates;
}

bool Was_Intercepted(BulletClass const * bullet)
{
	return bullet != nullptr && bullet == LastIntercepted;
}

void Forget_Bullet(BulletClass const * bullet)
{
	if (LastIntercepted == bullet) {
		LastIntercepted = nullptr;
	}
	Forget_Crit(bullet);
	if (!Hit.empty()) {
		Hit.erase(bullet);
	}
	if (!By.empty()) {
		By.erase(bullet);
	}
	if (!Strengths.empty()) {
		Strengths.erase(bullet);
	}
	if (!Spent.empty()) {
		Spent.erase(bullet);
	}
}

void Reset_Interception()
{
	Interceptors.clear();
	Interceptable.clear();
	Projectiles.clear();
	Hit.clear();
	By.clear();
	Strengths.clear();
	Spent.clear();
	LastIntercepted = nullptr;
}

} // namespace Delta2
} // namespace Library
